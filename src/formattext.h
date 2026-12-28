#pragma once

#include <map>
#include <optional>
#include <regex>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "json11.hpp"

namespace poryscript {

// TextReplacement defines a single text substitution rule that is applied to
// all string literals during parsing.
struct TextReplacement {
    std::string Pattern;
    std::string Replacement;
    bool IsRegex = false;
};

// compiledTextReplacement holds the pre-processed form of a TextReplacement.
struct compiledTextReplacement {
    std::string literal;
    std::optional<std::regex> regex;
    std::string replacement;
};

struct Fonts {
    std::unordered_map<std::string, int> Widths;
    int CursorOverlapWidth = 0;
    int MaxLineLength = 0;
    int NumLines = 0;
};

// LineTooLongError describes a single line that exceeds the maximum pixel width.
struct LineTooLongError {
    int LineIndex = 0;
    std::string LineText;
    int PixelWidth = 0;
    int MaxWidth = 0;
    int CharOffset = 0;
    int Utf8CharOffset = 0;
    int CharLength = 0;
    int Utf8CharLength = 0;
    int OverflowCharOffset = 0;
    int OverflowUtf8CharOffset = 0;
};

// lineWidth is the pixel width of a line, and the byte and rune offset of the first
// character that pushed it past the maximum width (or the line's end offsets if none did).
struct lineWidth {
    int PixelWidth = 0;
    int OverflowCharOffset = 0;
    int OverflowUtf8CharOffset = 0;
};

// FontConfig holds the configuration for various supported fonts, as well as
// the default font.
struct FontConfig {
    std::string DefaultFontID;
    std::map<std::string, poryscript::Fonts> Fonts;
    std::vector<TextReplacement> TextReplacements;
    std::vector<compiledTextReplacement> compiled;

    // compileReplacements pre-compiles text replacement rules. Literal patterns
    // are stored as-is; regex patterns are compiled into *regexp.Regexp.
    void compileReplacements();

    // ApplyTextReplacements applies all configured text substitution rules to the
    // given string, in the order they are defined in the configuration.
    std::string ApplyTextReplacements(std::string text) const;

    // ApplyTextReplacementsWithOffsets is like ApplyTextReplacements, but also
    // returns a mapping from each byte offset in the result (plus the offset one
    // past its end) back to the corresponding byte offset in the original text.
    // Bytes produced by a replacement map to the start of the text they replaced.
    std::tuple<std::string, std::vector<int>> ApplyTextReplacementsWithOffsets(std::string text) const;

    // ValidateLineWidths checks each line of text against maxWidth and returns
    // a list of lines that exceed the limit. Logical lines are delimited by
    // real newline characters (inserted by the lexer for AUTOSTRINGs).
    // Within each logical line, manual line-break escape sequences (\n, \l,
    // \p) further subdivide the text; each sub-segment is validated
    // independently but reported under the parent logical line's index.
    //
    // When cursorOverlapWidth > 0, the effective maximum width is reduced
    // by cursorOverlapWidth for segments followed by \l or \p escapes,
    // since the game renders a cursor before those breaks.
    //
    // Unlike FormatText (which collapses spaces during word-wrapping), this
    // function counts every space character toward the pixel width, since the
    // text is rendered as-is in the game.
    std::vector<LineTooLongError> ValidateLineWidths(const std::string& text, const std::string& fontID, int maxWidth, int cursorOverlapWidth) const;

    // computeLinePixelWidth computes the pixel width of a single line of text,
    // counting every character (including spaces) individually.
    lineWidth computeLinePixelWidth(const std::string& line, const std::string& fontID, int maxWidth) const;

    // FormatText automatically inserts line breaks into text
    // according to in-game text box widths. Throws a std::runtime_error if
    // the font id is unknown.
    std::string FormatText(std::string text, int maxWidth, int cursorOverlapWidth, const std::string& fontID, int numLines) const;

    bool shouldUseLineFeed(int curLineNum, int numLines) const;

    // getNextWord returns the first word at or after start, and the offset of the
    // text that follows it.
    std::tuple<int, std::string> getNextWord(const std::string& text, int start = 0) const;

    bool isLineBreak(const std::string& word) const;
    bool isAutoLineBreak(const std::string& word) const;
    bool isParagraphBreak(const std::string& word) const;
    int getWordPixelWidth(const std::string& word, const std::string& fontID) const;
    std::tuple<std::string, int> processControlCodes(const std::string& word, const std::string& fontID) const;
    int getRunePixelWidth(char32_t r, const std::string& fontID) const;
    int getControlCodePixelWidth(const std::string& code, const std::string& fontID) const;
    bool isFontIDValid(const std::string& fontID) const;
    int getWidth(const std::string& value, const std::string& fontID) const;
};

// LoadFontConfig reads a font width config JSON file into config, which must be
// a new one. If it throws, config has the values that FontConfigFromJson could
// read. The caller has to call compileReplacements, whose error is about a
// single pattern in a file that is otherwise usable.
void LoadFontConfig(const std::string& filepath, FontConfig& config);

struct lineSegment {
    std::string text;
    int byteOffset = 0;
    int runeOffset = 0;
    int runeLength = 0;
    char32_t trailingEscape = 0;
};

// Internal to the parser package.
static const std::string testFontID = "TEST";

// FontConfigFromJson fills in config, a new one, from its JSON object. Like Go's
// json.Unmarshal, it fills in all of the valid fields before it throws a
// std::runtime_error for the first invalid one.
void FontConfigFromJson(const json11::Json& json, FontConfig& config);

}  // namespace poryscript
