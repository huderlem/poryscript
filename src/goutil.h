#pragma once

#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <regex>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

namespace poryscript {

// Matches Go's fmt.Sprintf for %d, %s and %%. A string passed as .c_str() is
// cut off at its first NUL byte, which Go would print.
__attribute__((format(printf, 1, 2))) std::string fmtSprintf(const char* format, ...);

// Matches Go's s[low:high]. Throws a std::out_of_range where Go panics.
std::string stringSlice(const std::string& s, int low, int high);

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

// Matches the text of the *os.PathError that Go gives for a failed op ("open",
// "read" or "write") on path, for the current value of errno. The text comes from
// the C library. On Linux, only a few rare errors differ from Go's. On Windows, Go
// prints the system's own message instead.
std::string osPathError(const std::string& op, const std::string& path);

// Matches Go's ioutil.ReadAll(f), for a file that Go knows as name. f must be in
// binary mode.
std::tuple<std::string, std::string> ioutilReadAll(std::FILE* f, const std::string& name);

// Matches Go's ioutil.ReadFile.
std::tuple<std::string, std::string> ioutilReadFile(const std::string& filename);

// Matches Go's flag.ErrHelp.
static const std::string flagErrHelp = "flag: help requested";

// Matches Go's flag.Flag.
struct flagFlag {
    std::string Usage;
    std::string typeName;  // empty for a boolean flag
    std::string DefValue;  // as the usage prints it, so empty for a zero value
    std::function<std::string(const std::string&)> Set;
};

// Matches Go's flag.FlagSet. Usage and Parse return the text that Go prints to
// stderr, and never exit. A back-quoted name or a newline in a flag's usage has no
// special meaning.
struct flagFlagSet {
    std::string name;
    std::map<std::string, flagFlag> formal;

    explicit flagFlagSet(const std::string& name);

    std::shared_ptr<bool> Bool(const std::string& name, bool value, const std::string& usage);

    // A value that doesn't fit in an int, but would in Go's, becomes the nearest int.
    std::shared_ptr<int> Int(const std::string& name, int value, const std::string& usage);

    std::shared_ptr<std::string> String(const std::string& name, const std::string& value, const std::string& usage);

    // fn returns an error, or an empty string.
    void Func(const std::string& name, const std::string& usage, const std::function<std::string(const std::string&)>& fn);

    std::string Usage() const;

    // Returns an error, without the usage that Go prints after it, or an empty
    // string. The error is flagErrHelp for -help. The error text prints a value like
    // strconvParseInt does.
    std::string Parse(const std::vector<std::string>& arguments);
};

// The regexp functions match Go's, given what std::regex matches: re is an
// ECMAScript pattern that is matched byte by byte, where Go's is RE2 syntax
// matched character by character. As in Go, ^ and \b take the text before the
// current search position into account.

// Matches Go's re.FindAllStringSubmatchIndex(s, -1).
std::vector<std::vector<int>> regexpFindAllStringSubmatchIndex(const std::regex& re, const std::string& s);

// Matches Go's string(re.ExpandString(nil, tmpl, src, match)), for an re
// without named groups, which ECMAScript doesn't have.
std::string regexpExpandString(const std::string& tmpl, const std::string& src, const std::vector<int>& match);

// Finds the value that Go's json.Unmarshal stores in the struct field tagged
// name: an exact match for the key, or else an ASCII case-insensitive one. A
// missing key, or a json that isn't an object, gives a null value. Go uses the
// last matching key in the file. json11 doesn't keep the order of the keys, so
// if several match, this uses the exact one, or else the first in byte order.
// Store the result in a local before looping over its object_items() or
// array_items(), which are references into it.
json11::Json jsonField(const json11::Json& json, const std::string& name);

// Records an error in err if Go's json.Unmarshal couldn't store json in a Go
// value of the given type. A null is always allowed. Like Go, it keeps the first
// error, so that the caller can go on to the other fields. name is only used in
// the error text, which differs from Go's.
void jsonCheckType(const json11::Json& json, json11::Json::Type type, const std::string& name, std::string& err);

// Returns json as an int. If it isn't an integer or doesn't fit in an int, this
// returns 0 and records an error in err, like jsonCheckType.
int jsonInt(const json11::Json& json, const std::string& name, std::string& err);

}  // namespace poryscript
