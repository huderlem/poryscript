#pragma once

#include <string>
#include <tuple>
#include <vector>

#include "token.h"

namespace poryscript {

// StringStyle represents one of the three source-level string formats in Poryscript.
enum StringStyle : int {
    // StyleAuto is a multi-line string where line-break commands (\n, \l, \p)
    // are automatically derived from newlines and blank lines in the source.
    StyleAuto,
    // StyleConcatenated is multiple adjacent quoted strings, each with explicit
    // break codes (e.g., "line1\n" "line2\l" "line3").
    StyleConcatenated,
    // StyleSingleLine is a single quoted string with explicit break codes inline.
    StyleSingleLine,
};

enum breakType {
    breakNewline,  // \n
    breakScroll,   // \l
    breakPage,     // \p
};

struct segment {
    std::string text;
    breakType brk = breakNewline;
};

// DetectStringStyle examines raw source text (from opening " to closing ")
// and returns which string style it uses.
StringStyle DetectStringStyle(const std::string& sourceText);

// ConvertString converts a Poryscript string from its current style to targetStyle.
// sourceText is the raw source text including quotes (e.g., `"line1\n" "line2"`).
// indent is the whitespace prefix for continuation lines in the output.
// Throws a std::runtime_error if sourceText has no quoted string to convert.
std::string ConvertString(const std::string& sourceText, StringStyle targetStyle, const std::string& indent);

// IsFormatStringToken reports whether the string token at index i in the
// token slice is inside a format() call.
bool IsFormatStringToken(const std::vector<Token>& tokens, int i);

// FindStringTokenAtPosition returns the first STRING or AUTOSTRING token
// whose range contains the given position, along with its index in the
// tokens slice. The line and character parameters use 0-based indices
// (matching LSP conventions). Character is measured in UTF-8 code points.
std::tuple<Token, int, bool> FindStringTokenAtPosition(const std::vector<Token>& tokens, int line, int character);

// ExtractTokenSourceText extracts the raw source text for a token from the
// document content. It uses the token's byte-based character indices
// (StartCharIndex / EndCharIndex) and 1-based line numbers.
std::string ExtractTokenSourceText(const std::string& content, const Token& tok);

// ComputeConversionIndent returns the whitespace prefix for continuation
// lines when converting a string token to targetStyle. For auto strings,
// content aligns one character past the opening quote. For concatenated
// strings, each line's opening quote aligns with the first line's quote.
// Single-line strings don't use indentation, so an empty string is returned.
std::string ComputeConversionIndent(const std::string& content, const Token& tok, StringStyle targetStyle);

// Internal to the refactor package.

// extractQuotedSegments returns the raw content of each "..." segment in the source,
// preserving everything between the quotes (including newlines for auto strings).
std::vector<std::string> extractQuotedSegments(const std::string& sourceText);

// splitOnBreakCodes splits text on \n, \l, \p escape sequences and returns segments.
std::vector<segment> splitOnBreakCodes(const std::string& text);

}  // namespace poryscript
