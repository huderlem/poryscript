#include "formattext.h"

#include <fstream>
#include <ios>
#include <map>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "goutil.h"

namespace poryscript {

static std::tuple<TextReplacement, std::string> TextReplacementFromJson(const json11::Json& json);
static std::tuple<Fonts, std::string> FontsFromJson(const json11::Json& json);
static std::vector<std::vector<int>> findAllLiteral(const std::string& text, const std::string& literal);
static std::string stripTrailingLineBreak(const std::string& line);
static std::vector<lineSegment> splitOnLineBreakEscapes(const std::string& text);

// TextReplacementFromJson builds a TextReplacement from its JSON object.
static std::tuple<TextReplacement, std::string> TextReplacementFromJson(const json11::Json& json)
{
    TextReplacement tr;
    std::string err;
    jsonCheckType(json, json11::Json::OBJECT, "textReplacements", err);
    json11::Json pattern = jsonField(json, "pattern");
    jsonCheckType(pattern, json11::Json::STRING, "pattern", err);
    tr.Pattern = pattern.string_value();
    json11::Json replacement = jsonField(json, "replacement");
    jsonCheckType(replacement, json11::Json::STRING, "replacement", err);
    tr.Replacement = replacement.string_value();
    json11::Json regex = jsonField(json, "regex");
    jsonCheckType(regex, json11::Json::BOOL, "regex", err);
    tr.IsRegex = regex.bool_value();
    return {tr, err};
}

std::tuple<FontConfig, std::string> FontConfigFromJson(const json11::Json& json)
{
    FontConfig config;
    std::string err;
    jsonCheckType(json, json11::Json::OBJECT, "font config", err);
    json11::Json defaultFontID = jsonField(json, "defaultFontId");
    jsonCheckType(defaultFontID, json11::Json::STRING, "defaultFontId", err);
    config.DefaultFontID = defaultFontID.string_value();
    json11::Json fonts = jsonField(json, "fonts");
    jsonCheckType(fonts, json11::Json::OBJECT, "fonts", err);
    for (const auto& [fontID, value] : fonts.object_items()) {
        auto [font, fontErr] = FontsFromJson(value);
        config.Fonts[fontID] = font;
        if (err.empty()) {
            err = fontErr;
        }
    }
    json11::Json textReplacements = jsonField(json, "textReplacements");
    jsonCheckType(textReplacements, json11::Json::ARRAY, "textReplacements", err);
    for (const json11::Json& value : textReplacements.array_items()) {
        auto [tr, trErr] = TextReplacementFromJson(value);
        config.TextReplacements.push_back(tr);
        if (err.empty()) {
            err = trErr;
        }
    }
    return {config, err};
}

// FontsFromJson builds a Fonts from its JSON object.
static std::tuple<Fonts, std::string> FontsFromJson(const json11::Json& json)
{
    Fonts font;
    std::string err;
    jsonCheckType(json, json11::Json::OBJECT, "fonts", err);
    json11::Json widths = jsonField(json, "widths");
    jsonCheckType(widths, json11::Json::OBJECT, "widths", err);
    for (const auto& [key, value] : widths.object_items()) {
        font.Widths[key] = jsonInt(value, "widths", err);
    }
    font.CursorOverlapWidth = jsonInt(jsonField(json, "cursorOverlapWidth"), "cursorOverlapWidth", err);
    font.MaxLineLength = jsonInt(jsonField(json, "maxLineLength"), "maxLineLength", err);
    font.NumLines = jsonInt(jsonField(json, "numLines"), "numLines", err);
    return {font, err};
}

std::tuple<FontConfig, std::string> LoadFontConfig(const std::string& filepath)
{
    FontConfig config;
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) {
        return {config, fmtSprintf("open %s: unable to open file", filepath.c_str())};
    }
    std::ostringstream bytes;
    bytes << file.rdbuf();

    std::string err;
    json11::Json json = json11::Json::parse(bytes.str(), err);
    if (!err.empty()) {
        return {config, err};
    }
    std::tie(config, err) = FontConfigFromJson(json);
    if (!err.empty()) {
        return {config, err};
    }

    config.compileReplacements();

    return {config, err};
}

void FontConfig::compileReplacements()
{
    compiled = std::vector<compiledTextReplacement>(TextReplacements.size());
    for (int i = 0; i < int(TextReplacements.size()); i++) {
        const TextReplacement& tr = TextReplacements[i];
        compiled[i].replacement = tr.Replacement;
        if (tr.IsRegex) {
            try {
                compiled[i].regex = std::regex(tr.Pattern);
            } catch (const std::regex_error& e) {
                throw std::runtime_error(fmtSprintf("invalid regex pattern in font config's textReplacements[%d]: %s", i, e.what()));
            }
        } else {
            compiled[i].literal = tr.Pattern;
        }
    }
}

std::string FontConfig::ApplyTextReplacements(std::string text) const
{
    std::tie(text, std::ignore) = ApplyTextReplacementsWithOffsets(text);
    return text;
}

std::tuple<std::string, std::vector<int>> FontConfig::ApplyTextReplacementsWithOffsets(std::string text) const
{
    std::vector<int> offsets(text.size() + 1);
    for (int i = 0; i < int(offsets.size()); i++) {
        offsets[i] = i;
    }
    for (const compiledTextReplacement& cr : compiled) {
        std::vector<std::vector<int>> matches;
        if (cr.regex.has_value()) {
            matches = regexpFindAllStringSubmatchIndex(*cr.regex, text);
        } else {
            matches = findAllLiteral(text, cr.literal);
        }
        if (matches.empty()) {
            continue;
        }
        std::string sb;
        std::vector<int> newOffsets;
        int prev = 0;
        for (const std::vector<int>& m : matches) {
            sb += text.substr(prev, m[0] - prev);
            newOffsets.insert(newOffsets.end(), offsets.begin() + prev, offsets.begin() + m[0]);
            std::string replacement = cr.replacement;
            if (cr.regex.has_value()) {
                replacement = regexpExpandString(cr.replacement, text, m);
            }
            sb += replacement;
            for (int i = 0; i < int(replacement.size()); i++) {
                newOffsets.push_back(offsets[m[0]]);
            }
            prev = m[1];
        }
        sb += text.substr(prev);
        newOffsets.insert(newOffsets.end(), offsets.begin() + prev, offsets.end());
        text = sb;
        offsets = newOffsets;
    }
    return {text, offsets};
}

// findAllLiteral returns the start and end byte offsets of each non-overlapping
// occurrence of a literal in text.
static std::vector<std::vector<int>> findAllLiteral(const std::string& text, const std::string& literal)
{
    std::vector<std::vector<int>> matches;
    if (literal.empty()) {
        int size = 0;
        for (int i = 0; i < int(text.size()); i += size) {
            std::tie(std::ignore, size) = utf8DecodeRuneInString(text, i);
            matches.push_back({i, i});
        }
        matches.push_back({int(text.size()), int(text.size())});
        return matches;
    }
    int start = 0;
    while (true) {
        int i = stringsIndex(text.substr(start), literal);
        if (i < 0) {
            return matches;
        }
        start += i;
        matches.push_back({start, start + int(literal.size())});
        start += int(literal.size());
    }
}

std::vector<LineTooLongError> FontConfig::ValidateLineWidths(const std::string& text, const std::string& fontID, int maxWidth, int cursorOverlapWidth) const
{
    if (maxWidth <= 0) {
        return {};
    }

    int maxWidthWithCursor = maxWidth - cursorOverlapWidth;

    // Split on real newlines to get logical lines. For AUTOSTRINGs the
    // lexer inserts a real newline after each escape sequence, e.g.
    // "Line one\n\nLine two\l\n" splits into ["Line one\n", "Line two\l", ""].
    std::vector<std::string> lines = stringsSplit(text, "\n");

    std::vector<LineTooLongError> errors;
    for (int i = 0; i < int(lines.size()); i++) {
        const std::string& line = lines[i];
        // Split on any remaining manual line-break escapes and validate
        // each sub-segment independently.
        std::vector<lineSegment> segments = splitOnLineBreakEscapes(line);
        for (const lineSegment& seg : segments) {
            int effectiveMaxWidth = maxWidth;
            if (seg.trailingEscape == 'l' || seg.trailingEscape == 'p') {
                effectiveMaxWidth = maxWidthWithCursor;
            }
            auto [width, overflowCharOffset, overflowUtf8CharOffset] = computeLinePixelWidth(seg.text, fontID, effectiveMaxWidth);
            if (width > effectiveMaxWidth && !seg.text.empty()) {
                LineTooLongError newLineTooLongError;
                newLineTooLongError.LineIndex = i;
                newLineTooLongError.LineText = seg.text;
                newLineTooLongError.PixelWidth = width;
                newLineTooLongError.MaxWidth = effectiveMaxWidth;
                newLineTooLongError.CharOffset = seg.byteOffset;
                newLineTooLongError.Utf8CharOffset = seg.runeOffset;
                newLineTooLongError.CharLength = int(seg.text.size());
                newLineTooLongError.Utf8CharLength = seg.runeLength;
                newLineTooLongError.OverflowCharOffset = seg.byteOffset + overflowCharOffset;
                newLineTooLongError.OverflowUtf8CharOffset = seg.runeOffset + overflowUtf8CharOffset;
                errors.push_back(newLineTooLongError);
            }
        }
    }

    return errors;
}

static std::string stripTrailingLineBreak(const std::string& line)
{
    if (line.size() >= 2) {
        std::string tail = line.substr(line.size() - 2);
        if (tail == R"(\n)" || tail == R"(\l)" || tail == R"(\p)") {
            return line.substr(0, line.size() - 2);
        }
    }
    return line;
}

// splitOnLineBreakEscapes splits text on manual line-break escape sequences
// (\n, \l, \p) that appear outside of control codes ({...}).
// Returns the sub-segments between the breaks with their offsets.
static std::vector<lineSegment> splitOnLineBreakEscapes(const std::string& text)
{
    std::vector<lineSegment> segments;
    int controlCodeLevel = 0;
    bool escape = false;
    int segStartByte = 0;
    int segStartRune = 0;
    int runeIndex = 0;
    int size = 0;
    for (int i = 0; i < int(text.size()); i += size) {
        char32_t ch = 0;
        std::tie(ch, size) = utf8DecodeRuneInString(text, i);
        if (escape) {
            if (controlCodeLevel == 0 && (ch == 'n' || ch == 'l' || ch == 'p')) {
                // The escape started at i - 1 (the backslash byte).
                std::string seg = text.substr(segStartByte, i - 1 - segStartByte);
                lineSegment newLineSegment;
                newLineSegment.text = stripTrailingLineBreak(seg);
                newLineSegment.byteOffset = segStartByte;
                newLineSegment.runeOffset = segStartRune;
                newLineSegment.runeLength = runeIndex - 1 - segStartRune;  // exclude backslash
                newLineSegment.trailingEscape = ch;
                segments.push_back(newLineSegment);
                segStartByte = i + 1;
                segStartRune = runeIndex + 1;
            }
            escape = false;
            runeIndex++;
            continue;
        }
        if (ch == '\\' && controlCodeLevel == 0) {
            escape = true;
            runeIndex++;
            continue;
        }
        if (ch == '{') {
            controlCodeLevel++;
        } else if (ch == '}' && controlCodeLevel > 0) {
            controlCodeLevel--;
        }
        runeIndex++;
    }
    // Append the final segment.
    std::string seg = text.substr(segStartByte);
    lineSegment newLineSegment;
    newLineSegment.text = seg;
    newLineSegment.byteOffset = segStartByte;
    newLineSegment.runeOffset = segStartRune;
    newLineSegment.runeLength = runeIndex - segStartRune;
    segments.push_back(newLineSegment);
    return segments;
}

std::tuple<int, int, int> FontConfig::computeLinePixelWidth(const std::string& line, const std::string& fontID, int maxWidth) const
{
    int width = 0;
    int overflowByteOffset = 0;
    int overflowRuneOffset = 0;
    int controlCodeLevel = 0;
    std::string controlCodeSb;
    int controlCodeByteOffset = 0;
    int controlCodeRuneOffset = 0;
    bool escape = false;
    int escapeByteOffset = 0;
    int escapeRuneOffset = 0;
    int runeOffset = 0;
    bool overflowFound = false;

    auto checkOverflow = [&](int byteOffset, int ro) {
        if (!overflowFound && width > maxWidth) {
            overflowFound = true;
            overflowByteOffset = byteOffset;
            overflowRuneOffset = ro;
        }
    };

    int size = 0;
    for (int byteOffset = 0; byteOffset < int(line.size()); byteOffset += size) {
        char32_t ch = 0;
        std::tie(ch, size) = utf8DecodeRuneInString(line, byteOffset);
        if (escape) {
            // Non-line-break escape (line breaks already stripped/skipped).
            width += getRunePixelWidth('\\', fontID);
            width += getRunePixelWidth(ch, fontID);
            checkOverflow(escapeByteOffset, escapeRuneOffset);
            escape = false;
            runeOffset++;
            continue;
        }

        if (ch == '\\' && controlCodeLevel == 0) {
            escape = true;
            escapeByteOffset = byteOffset;
            escapeRuneOffset = runeOffset;
            runeOffset++;
            continue;
        }

        if (ch == '{') {
            if (controlCodeLevel == 0) {
                controlCodeByteOffset = byteOffset;
                controlCodeRuneOffset = runeOffset;
            }
            controlCodeLevel++;
            utf8AppendRune(controlCodeSb, ch);
            runeOffset++;
            continue;
        }
        if (ch == '}' && controlCodeLevel > 0) {
            utf8AppendRune(controlCodeSb, ch);
            controlCodeLevel--;
            if (controlCodeLevel == 0) {
                width += getControlCodePixelWidth(controlCodeSb, fontID);
                checkOverflow(controlCodeByteOffset, controlCodeRuneOffset);
                controlCodeSb.clear();
            }
            runeOffset++;
            continue;
        }
        if (controlCodeLevel > 0) {
            utf8AppendRune(controlCodeSb, ch);
            runeOffset++;
            continue;
        }

        width += getRunePixelWidth(ch, fontID);
        checkOverflow(byteOffset, runeOffset);
        runeOffset++;
    }

    if (!overflowFound) {
        overflowByteOffset = int(line.size());
        overflowRuneOffset = runeOffset;
    }

    return {width, overflowByteOffset, overflowRuneOffset};
}

std::tuple<std::string, std::string> FontConfig::FormatText(std::string text, int maxWidth, int cursorOverlapWidth, const std::string& fontID, int numLines) const
{
    if (!isFontIDValid(fontID) && !fontID.empty() && fontID != testFontID) {
        std::vector<std::string> validFontIDs;
        for (const auto& [k, font] : Fonts) {
            validFontIDs.push_back(k);
        }
        return {"", fmtSprintf("unknown fontID '%s' used in format(). List of valid fontIDs are '[%s]'", fontID.c_str(), stringsJoin(validFontIDs, " ").c_str())};
    }

    text = stringsReplaceAll(text, "\n", " ");

    std::string formattedSb;
    std::string curLineSb;
    int curWidth = 0;
    int curLineNum = 0;
    bool isFirstWord = true;
    int spaceCharWidth = getRunePixelWidth(' ', fontID);
    auto [pos, word] = getNextWord(text);
    if (word.empty()) {
        return {formattedSb, ""};
    }

    while (!word.empty()) {
        auto [endPos, nextWord] = getNextWord(text.substr(pos));
        pos += endPos;
        if (isLineBreak(word)) {
            curWidth = 0;
            formattedSb += curLineSb;
            if (isAutoLineBreak(word)) {
                if (curLineNum < numLines - 1) {
                    formattedSb += R"(\n)";
                } else {
                    formattedSb += R"(\l)";
                }
            } else {
                formattedSb += word;
            }
            formattedSb += '\n';
            if (isParagraphBreak(word)) {
                curLineNum = 0;
            } else {
                curLineNum++;
            }
            isFirstWord = true;
            curLineSb.clear();
        } else {
            int wordWidth = getWordPixelWidth(word, fontID);
            int nextWordWidth = wordWidth;
            if (!isFirstWord) {
                nextWordWidth += spaceCharWidth;
            }
            int nextWidth = curWidth + nextWordWidth;
            // Technically, this isn't quite correct--especially if the cursorOverlapWidth is large, such that
            // it could span multiple words. The true solution would require optimistically trying to fit all
            // remaining words onto the same line, rather than only looking at the current word + cursor. However,
            // this is "good enough" and likely works for almost all actual use cases in practice.
            if (!nextWord.empty() && (curLineNum >= numLines - 1 || isParagraphBreak(nextWord))) {
                nextWidth += cursorOverlapWidth;
            }
            if (nextWidth > maxWidth && !curLineSb.empty()) {
                formattedSb += curLineSb;
                if (shouldUseLineFeed(curLineNum, numLines)) {
                    formattedSb += R"(\l)";
                } else {
                    formattedSb += R"(\n)";
                }

                curLineNum++;
                formattedSb += '\n';
                isFirstWord = false;
                curLineSb.clear();
                curLineSb += word;
                curWidth = wordWidth;
            } else {
                curWidth += nextWordWidth;
                if (!isFirstWord) {
                    curLineSb += ' ';
                }
                curLineSb += word;
                isFirstWord = false;
            }
        }
        word = nextWord;
    }

    if (!curLineSb.empty()) {
        formattedSb += curLineSb;
    }

    return {formattedSb, ""};
}

bool FontConfig::shouldUseLineFeed(int curLineNum, int numLines) const
{
    return curLineNum >= numLines - 1;
}

std::tuple<int, std::string> FontConfig::getNextWord(const std::string& text) const
{
    bool escape = false;
    int endPos = 0;
    int startPos = 0;
    bool foundNonSpace = false;
    bool foundRegularRune = false;
    bool endOnNext = false;
    int controlCodeLevel = 0;
    int size = 0;
    for (int pos = 0; pos < int(text.size()); pos += size) {
        char32_t ch = 0;
        std::tie(ch, size) = utf8DecodeRuneInString(text, pos);
        if (endOnNext) {
            return {pos, text.substr(startPos, pos - startPos)};
        }
        if (escape && (ch == 'l' || ch == 'n' || ch == 'p' || ch == 'N')) {
            if (foundRegularRune) {
                return {endPos, text.substr(startPos, endPos - startPos)};
            }
            endOnNext = true;
        } else if (ch == '\\' && controlCodeLevel == 0) {
            escape = true;
            if (!foundRegularRune) {
                startPos = pos;
            }
            foundNonSpace = true;
            endPos = pos;
        } else {
            if (ch == ' ') {
                if (foundNonSpace && controlCodeLevel == 0) {
                    return {pos, text.substr(startPos, pos - startPos)};
                }
            } else {
                if (!foundNonSpace) {
                    startPos = pos;
                }
                foundRegularRune = true;
                foundNonSpace = true;
                if (ch == '{') {
                    controlCodeLevel++;
                } else if (ch == '}') {
                    if (controlCodeLevel > 0) {
                        controlCodeLevel--;
                    }
                }
            }
            escape = false;
        }
    }
    if (!foundNonSpace) {
        return {int(text.size()), ""};
    }
    return {int(text.size()), text.substr(startPos)};
}

bool FontConfig::isLineBreak(const std::string& word) const
{
    return word == R"(\n)" || word == R"(\l)" || word == R"(\p)" || word == R"(\N)";
}

bool FontConfig::isAutoLineBreak(const std::string& word) const
{
    return word == R"(\N)";
}

bool FontConfig::isParagraphBreak(const std::string& word) const
{
    return word == R"(\p)";
}

int FontConfig::getWordPixelWidth(std::string word, const std::string& fontID) const
{
    int wordWidth = 0;
    std::tie(word, wordWidth) = processControlCodes(word, fontID);
    int size = 0;
    for (int i = 0; i < int(word.size()); i += size) {
        char32_t r = 0;
        std::tie(r, size) = utf8DecodeRuneInString(word, i);
        wordWidth += getRunePixelWidth(r, fontID);
    }
    return wordWidth;
}

std::tuple<std::string, int> FontConfig::processControlCodes(const std::string& word, const std::string& fontID) const
{
    int width = 0;
    // Go matches {[^}]*} here, but libstdc++'s std::regex overflows the stack on long text.
    std::vector<std::vector<int>> positions;
    std::string::size_type start = word.find('{');
    std::string::size_type end = word.find('}', start);
    while (start != std::string::npos && end != std::string::npos) {
        positions.push_back({int(start), int(end) + 1});
        start = word.find('{', end);
        end = word.find('}', start);
    }
    for (const std::vector<int>& pos : positions) {
        std::string code = word.substr(pos[0], pos[1] - pos[0]);
        width += getControlCodePixelWidth(code, fontID);
    }
    std::string strippedWord;
    int prev = 0;
    for (const std::vector<int>& pos : positions) {
        strippedWord += word.substr(prev, pos[0] - prev);
        prev = pos[1];
    }
    strippedWord += word.substr(prev);
    return {strippedWord, width};
}

int FontConfig::getRunePixelWidth(char32_t r, const std::string& fontID) const
{
    if (fontID == testFontID) {
        return 10;
    }
    return getWidth(stringFromRune(r), fontID);
}

int FontConfig::getControlCodePixelWidth(const std::string& code, const std::string& fontID) const
{
    if (fontID == testFontID) {
        return 100;
    }
    return getWidth(code, fontID);
}

bool FontConfig::isFontIDValid(const std::string& fontID) const
{
    return Fonts.count(fontID) > 0;
}

constexpr int fallbackWidth = 0;

int FontConfig::getWidth(const std::string& value, const std::string& fontID) const
{
    auto font = Fonts.find(fontID);
    if (font == Fonts.end()) {
        return fallbackWidth;
    }
    const std::map<std::string, int>& widths = font->second.Widths;
    auto width = widths.find(value);
    if (width == widths.end()) {
        auto defaultWidth = widths.find("default");
        if (defaultWidth == widths.end()) {
            return fallbackWidth;
        }
        return defaultWidth->second;
    }
    return width->second;
}

}  // namespace poryscript
