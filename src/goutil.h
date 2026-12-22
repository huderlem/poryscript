#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <tuple>
#include <vector>

namespace poryscript {

// Matches Go's fmt.Sprintf for %d, %s and %%. A string passed as .c_str() is
// cut off at its first NUL byte, which Go would print.
__attribute__((format(printf, 1, 2))) std::string fmtSprintf(const char* format, ...);

// Matches Go's strings.Split.
std::vector<std::string> stringsSplit(const std::string& s, const std::string& sep);

// Matches Go's strings.SplitN. As in Go, an empty sep splits s into characters,
// and invalid bytes become U+FFFD except in the last element.
std::vector<std::string> stringsSplitN(const std::string& s, const std::string& sep, int n);

// Matches Go's strings.Join.
std::string stringsJoin(const std::vector<std::string>& elems, const std::string& sep);

// Matches Go's strings.Index.
int stringsIndex(const std::string& s, const std::string& substr);

// Matches Go's strings.ReplaceAll.
std::string stringsReplaceAll(const std::string& s, const std::string& old, const std::string& replacement);

// Matches Go's strings.HasSuffix.
bool stringsHasSuffix(const std::string& s, const std::string& suffix);

// Matches Go's strings.ContainsAny.
bool stringsContainsAny(const std::string& s, const std::string& chars);

// Matches Go's strings.TrimLeft.
std::string stringsTrimLeft(const std::string& s, const std::string& cutset);

// Matches Go's strings.TrimRight.
std::string stringsTrimRight(const std::string& s, const std::string& cutset);

// Matches Go's strings.TrimRightFunc.
std::string stringsTrimRightFunc(const std::string& s, const std::function<bool(char32_t)>& f);

// Matches Go's utf8.RuneError.
constexpr char32_t utf8RuneError = 0xFFFD;

// Matches Go's utf8.DecodeRuneInString(s[offset:]). An offset at or past the
// end of s gives (utf8RuneError, 0).
std::tuple<char32_t, int> utf8DecodeRuneInString(const std::string& s, int offset);

// Matches Go's utf8.RuneCountInString.
int utf8RuneCountInString(const std::string& s);

// Matches Go's sb.WriteRune(r).
void utf8AppendRune(std::string& sb, char32_t r);

// Matches Go's string(r).
std::string stringFromRune(char32_t r);

// Matches Go's unicode.IsLetter.
bool unicodeIsLetter(char32_t r);

// Matches Go's unicode.IsDigit.
bool unicodeIsDigit(char32_t r);

// Matches Go's unicode.IsSpace.
bool unicodeIsSpace(char32_t r);

// Matches Go's strconv.ParseInt(s, 0, 64), returning err.Error() as the error.
// The error text prints a non-ASCII character in s as it is, where Go escapes
// the unprintable ones (U+00A0 as \u00a0).
std::tuple<int64_t, std::string> strconvParseInt(const std::string& s);

}  // namespace poryscript
