#include "refactor.h"

#include <string>
#include <tuple>
#include <vector>

#include "goutil.h"
#include "token.h"

namespace poryscript {

static std::string breakCode(breakType b);
static std::tuple<std::vector<segment>, std::string> parseToSegments(const std::string& sourceText, StringStyle style);
static std::tuple<std::vector<segment>, std::string> parseAutoString(const std::string& sourceText);
static std::tuple<std::vector<segment>, std::string> parseManualString(const std::string& sourceText);
static std::string emitFromSegments(const std::vector<segment>& segments, StringStyle style, const std::string& indent);
static std::string emitAutoString(const std::vector<segment>& segments, const std::string& indent);
static std::string emitConcatenatedString(const std::vector<segment>& segments, const std::string& indent);
static std::string emitSingleLineString(const std::vector<segment>& segments);

static const struct {
    std::string code;
    breakType brk;
} breakEscapes[] = {
    {R"(\p)", breakPage},
    {R"(\n)", breakNewline},
    {R"(\l)", breakScroll},
};

static std::string breakCode(breakType b)
{
    switch (b) {
    case breakNewline:
        return R"(\n)";
    case breakScroll:
        return R"(\l)";
    case breakPage:
        return R"(\p)";
    }
    return "";
}

StringStyle DetectStringStyle(const std::string& sourceText)
{
    std::vector<std::string> segments = extractQuotedSegments(sourceText);
    if (segments.size() > 1) {
        return StyleConcatenated;
    }
    if (segments.size() == 1 && stringsContainsAny(segments[0], "\r\n")) {
        return StyleAuto;
    }
    return StyleSingleLine;
}

std::tuple<std::string, std::string> ConvertString(const std::string& sourceText, StringStyle targetStyle, const std::string& indent)
{
    StringStyle currentStyle = DetectStringStyle(sourceText);
    if (currentStyle == targetStyle) {
        return {sourceText, ""};
    }

    auto [segments, err] = parseToSegments(sourceText, currentStyle);
    if (!err.empty()) {
        return {"", err};
    }

    return {emitFromSegments(segments, targetStyle, indent), ""};
}

std::vector<std::string> extractQuotedSegments(const std::string& sourceText)
{
    std::vector<std::string> segments;
    int i = 0;
    while (i < int(sourceText.size())) {
        if (sourceText[i] == '"') {
            i++;  // skip opening quote
            int start = i;
            while (i < int(sourceText.size()) && sourceText[i] != '"') {
                if (sourceText[i] == '\\' && i + 1 < int(sourceText.size())) {
                    i++;  // skip escaped character
                }
                i++;
            }
            segments.push_back(sourceText.substr(start, i - start));
            if (i < int(sourceText.size())) {
                i++;  // skip closing quote
            }
        } else {
            i++;
        }
    }
    return segments;
}

// parseToSegments converts source text into the intermediate segment representation.
static std::tuple<std::vector<segment>, std::string> parseToSegments(const std::string& sourceText, StringStyle style)
{
    switch (style) {
    case StyleAuto:
        return parseAutoString(sourceText);
    case StyleConcatenated:
    case StyleSingleLine:
        return parseManualString(sourceText);
    default:
        return {std::vector<segment>(), fmtSprintf("unknown string style: %d", style)};
    }
}

// parseAutoString parses a multi-line auto-formatted string into segments.
// It applies the same break-code derivation rules as the lexer.
static std::tuple<std::vector<segment>, std::string> parseAutoString(const std::string& sourceText)
{
    std::vector<std::string> raw = extractQuotedSegments(sourceText);
    if (raw.empty()) {
        return {std::vector<segment>(), "no quoted string found in source text"};
    }

    // Split the single segment's content by actual newlines.
    std::vector<std::string> lines = stringsSplit(raw[0], "\n");
    // Normalize \r\n
    for (int i = 0; i < int(lines.size()); i++) {
        lines[i] = stringsTrimRight(lines[i], "\r");
    }

    // Strip leading whitespace from continuation lines and collect non-empty lines
    // with blank-line markers for paragraph detection.
    struct lineInfo {
        std::string text;
        bool isBlank = false;
    };
    std::vector<lineInfo> lineInfos;
    for (int i = 0; i < int(lines.size()); i++) {
        const std::string& line = lines[i];
        std::string trimmed = stringsTrimLeft(line, " \t");
        lineInfo newLineInfo;
        if (i == 0) {
            // First line: preserve as-is (no indentation stripping).
            newLineInfo.text = line;
            newLineInfo.isBlank = false;
            lineInfos.push_back(newLineInfo);
        } else if (trimmed.empty()) {
            newLineInfo.text = "";
            newLineInfo.isBlank = true;
            lineInfos.push_back(newLineInfo);
        } else {
            newLineInfo.text = trimmed;
            newLineInfo.isBlank = false;
            lineInfos.push_back(newLineInfo);
        }
    }

    // Remove trailing blank lines (from closing " on its own line).
    while (lineInfos.size() > 1 && lineInfos[lineInfos.size() - 1].isBlank) {
        lineInfos.pop_back();
    }

    // Build segments using the lexer's break-code rules.
    std::vector<segment> segments;
    bool newParagraph = true;

    for (int i = 0; i < int(lineInfos.size()); i++) {
        const lineInfo& li = lineInfos[i];
        if (li.isBlank) {
            continue;
        }

        segment seg;
        seg.text = li.text;

        if (i > 0 && !segments.empty()) {
            // Determine what break code the previous segment should have.
            // Look back for blank lines between prev non-blank and this one.
            bool hasBlankBetween = false;
            for (int j = i - 1; j >= 0; j--) {
                if (lineInfos[j].isBlank) {
                    hasBlankBetween = true;
                    break;
                }
                if (!lineInfos[j].isBlank) {
                    break;
                }
            }

            int prevIdx = int(segments.size()) - 1;
            if (hasBlankBetween) {
                segments[prevIdx].brk = breakPage;
                newParagraph = true;
            } else if (newParagraph) {
                segments[prevIdx].brk = breakNewline;
                newParagraph = false;
            } else {
                segments[prevIdx].brk = breakScroll;
            }
        }

        segments.push_back(seg);
    }

    if (segments.empty()) {
        segments = {segment()};
    }

    return {segments, ""};
}

// parseManualString parses concatenated or single-line strings into segments
// by splitting on \n, \l, \p escape codes.
static std::tuple<std::vector<segment>, std::string> parseManualString(const std::string& sourceText)
{
    std::vector<std::string> raw = extractQuotedSegments(sourceText);
    if (raw.empty()) {
        return {std::vector<segment>(), "no quoted string found in source text"};
    }

    // Join all quoted segments into one text body.
    std::string fullText = stringsJoin(raw, "");

    return {splitOnBreakCodes(fullText), ""};
}

std::vector<segment> splitOnBreakCodes(const std::string& text)
{
    std::vector<segment> segments;
    std::string current;

    int i = 0;
    while (i < int(text.size())) {
        if (text[i] == '\\' && i + 1 < int(text.size())) {
            char ch = text[i + 1];
            breakType brk = breakNewline;
            bool isBreak = false;
            switch (ch) {
            case 'n':
                brk = breakNewline;
                isBreak = true;
                break;
            case 'l':
                brk = breakScroll;
                isBreak = true;
                break;
            case 'p':
                brk = breakPage;
                isBreak = true;
                break;
            }
            if (isBreak) {
                segment newSegment;
                newSegment.text = current;
                newSegment.brk = brk;
                segments.push_back(newSegment);
                current.clear();
                i += 2;
                continue;
            }
            // Not a break code — preserve the escape sequence as-is.
            current += text[i];
            current += text[i + 1];
            i += 2;
            continue;
        }
        current += text[i];
        i++;
    }

    // Last segment (after the final break code, or the only segment if no breaks).
    segment newSegment;
    newSegment.text = current;
    segments.push_back(newSegment);

    return segments;
}

// emitFromSegments produces source text in the target style from segments.
static std::string emitFromSegments(const std::vector<segment>& segments, StringStyle style, const std::string& indent)
{
    switch (style) {
    case StyleAuto:
        return emitAutoString(segments, indent);
    case StyleConcatenated:
        return emitConcatenatedString(segments, indent);
    case StyleSingleLine:
        return emitSingleLineString(segments);
    }
    return "";
}

// emitAutoString produces a multi-line auto-formatted string.
static std::string emitAutoString(const std::vector<segment>& segments, const std::string& indent)
{
    if (segments.empty()) {
        return R"("")";
    }

    std::string sb;
    sb += '"';
    for (int i = 0; i < int(segments.size()); i++) {
        const segment& seg = segments[i];
        if (i > 0) {
            sb += '\n';
            // For page breaks, insert a blank line.
            if (segments[i - 1].brk == breakPage) {
                sb += indent;
                sb += '\n';
            }
            sb += indent;
        }
        sb += seg.text;
    }
    sb += '"';
    return sb;
}

// emitConcatenatedString produces multiple adjacent quoted strings with explicit break codes.
static std::string emitConcatenatedString(const std::vector<segment>& segments, const std::string& indent)
{
    if (segments.empty()) {
        return R"("")";
    }

    std::string sb;
    for (int i = 0; i < int(segments.size()); i++) {
        const segment& seg = segments[i];
        if (i > 0) {
            sb += '\n';
            sb += indent;
        }
        sb += '"';
        sb += seg.text;
        if (i < int(segments.size()) - 1) {
            sb += breakCode(seg.brk);
        }
        sb += '"';
    }
    return sb;
}

// emitSingleLineString produces one quoted string with all break codes inline.
static std::string emitSingleLineString(const std::vector<segment>& segments)
{
    std::string sb;
    sb += '"';
    for (int i = 0; i < int(segments.size()); i++) {
        const segment& seg = segments[i];
        sb += seg.text;
        if (i < int(segments.size()) - 1) {
            sb += breakCode(seg.brk);
        }
    }
    sb += '"';
    return sb;
}

bool IsFormatStringToken(const std::vector<Token>& tokens, int i)
{
    if (i < 2) {
        return false;
    }
    int prev = i - 1;
    if (tokens.at(prev).Type == STRINGTYPE) {
        prev--;
    }
    if (prev < 1) {
        return false;
    }
    return tokens[prev].Type == LPAREN && tokens[prev - 1].Type == FORMAT;
}

std::tuple<Token, int, bool> FindStringTokenAtPosition(const std::vector<Token>& tokens, int line, int character)
{
    for (int i = 0; i < int(tokens.size()); i++) {
        const Token& tok = tokens[i];
        if (!IsStringLikeToken(tok.Type)) {
            continue;
        }
        int startLine = tok.LineNumber - 1;
        int endLine = tok.EndLineNumber - 1;

        if (line < startLine || line > endLine) {
            continue;
        }
        // Single-line token.
        if (startLine == endLine) {
            if (character >= tok.StartUtf8CharIndex && character <= tok.EndUtf8CharIndex) {
                return {tok, i, true};
            }
            continue;
        }
        // Multi-line token.
        if (line == startLine) {
            if (character >= tok.StartUtf8CharIndex) {
                return {tok, i, true};
            }
            continue;
        }
        if (line == endLine) {
            if (character <= tok.EndUtf8CharIndex) {
                return {tok, i, true};
            }
            continue;
        }
        // Middle line — always inside.
        return {tok, i, true};
    }
    return {Token(), -1, false};
}

std::string ExtractTokenSourceText(const std::string& content, const Token& tok)
{
    std::vector<std::string> lines = stringsSplit(content, "\n");
    int startLine = tok.LineNumber - 1;
    int endLine = tok.EndLineNumber - 1;

    if (startLine < 0 || startLine >= int(lines.size()) || endLine < 0 || endLine >= int(lines.size())) {
        return "";
    }

    if (startLine == endLine) {
        const std::string& line = lines[startLine];
        int start = tok.StartCharIndex;
        int end = tok.EndCharIndex;
        if (start > int(line.size())) {
            start = int(line.size());
        }
        if (end > int(line.size())) {
            end = int(line.size());
        }
        return stringSlice(line, start, end);
    }

    // Multi-line: first line from StartCharIndex to end, middle lines fully,
    // last line to EndCharIndex.
    std::string sb;
    const std::string& firstLine = lines[startLine];
    int start = tok.StartCharIndex;
    if (start > int(firstLine.size())) {
        start = int(firstLine.size());
    }
    sb += stringSlice(firstLine, start, int(firstLine.size()));
    for (int i = startLine + 1; i < endLine; i++) {
        sb += '\n';
        sb += lines[i];
    }
    sb += '\n';
    const std::string& lastLine = lines[endLine];
    int end = tok.EndCharIndex;
    if (end > int(lastLine.size())) {
        end = int(lastLine.size());
    }
    sb += stringSlice(lastLine, 0, end);
    return sb;
}

std::string ComputeConversionIndent(const std::string& content, const Token& tok, StringStyle targetStyle)
{
    if (targetStyle == StyleSingleLine) {
        return "";
    }
    std::vector<std::string> lines = stringsSplit(content, "\n");
    if (tok.LineNumber - 1 >= int(lines.size())) {
        return "";
    }
    const std::string& line = lines.at(tok.LineNumber - 1);
    int quoteCol = tok.StartCharIndex;
    if (quoteCol >= int(line.size())) {
        return "";
    }
    if (targetStyle == StyleConcatenated) {
        return std::string(quoteCol, ' ');
    }
    return std::string(quoteCol + 1, ' ');
}

}  // namespace poryscript
