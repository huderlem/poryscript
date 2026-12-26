#include "goutil.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <regex>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "unicode_tables.h"

namespace poryscript {

static int indexFrom(const std::string& s, const std::string& substr, int start);
static bool containsRune(const std::string& s, char32_t r);
static std::tuple<char32_t, int> decodeLastRune(const std::string& s, int end);
static bool isInTable(const unicodeRange* table, int tableLen, char32_t r);
static std::tuple<uint64_t, std::string> parseUint(const std::string& s);
static int lower(int c);
static bool underscoreOK(const std::string& s);
static std::string parseIntError(const std::string& s, const std::string& err);
static std::string quote(const std::string& s);
static int unhex(char c);
static std::string setBool(bool& b, const std::string& s);
static std::string setInt(int& i, const std::string& s);
static std::tuple<int, int, bool> extract(const std::string& str, int start);
static std::string jsonFieldKey(const json11::Json& json, const std::string& name);
static bool equalFoldASCII(const std::string& s, const std::string& t);
static int lowerASCII(int c);
static int getu4(const std::string& s, int offset);
static std::string jsonNumberError(const json11::Json& json, const std::string& type);

static const std::string errRange = "value out of range";
static const std::string errSyntax = "invalid syntax";

std::string fmtSprintf(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    va_list argsCopy;
    va_copy(argsCopy, args);
    int length = std::vsnprintf(nullptr, 0, format, argsCopy);
    va_end(argsCopy);
    std::string result(length, '\0');
    std::vsnprintf(result.data(), result.size() + 1, format, args);
    va_end(args);
    return result;
}

std::string stringSlice(const std::string& s, int low, int high)
{
    if (low < 0 || high < low || high > int(s.size())) {
        throw std::out_of_range(fmtSprintf("slice bounds out of range [%d:%d] with length %d", low, high, int(s.size())));
    }
    return s.substr(low, high - low);
}

std::vector<std::string> stringsSplit(const std::string& s, const std::string& sep)
{
    return stringsSplitN(s, sep, -1);
}

std::vector<std::string> stringsSplitN(const std::string& s, const std::string& sep, int n)
{
    std::vector<std::string> result;
    if (n == 0 || (s.empty() && sep.empty())) {
        return result;
    }
    int start = 0;
    while (n < 0 || int(result.size()) < n - 1) {
        if (sep.empty()) {
            char32_t ch = 0;
            int size = 0;
            std::tie(ch, size) = utf8DecodeRuneInString(s, start);
            if (start + size == int(s.size())) {
                break;
            }
            result.push_back(stringFromRune(ch));
            start += size;
        } else {
            int end = indexFrom(s, sep, start);
            if (end < 0) {
                break;
            }
            result.push_back(s.substr(start, end - start));
            start = end + int(sep.size());
        }
    }
    result.push_back(s.substr(start));
    return result;
}

std::string stringsJoin(const std::vector<std::string>& elems, const std::string& sep)
{
    std::string sb;
    for (int i = 0; i < int(elems.size()); i++) {
        if (i > 0) {
            sb += sep;
        }
        sb += elems[i];
    }
    return sb;
}

int stringsIndex(const std::string& s, const std::string& substr)
{
    return indexFrom(s, substr, 0);
}

static int indexFrom(const std::string& s, const std::string& substr, int start)
{
    std::string::size_type i = s.find(substr, start);
    if (i == std::string::npos) {
        return -1;
    }
    return int(i);
}

std::string stringsReplaceAll(const std::string& s, const std::string& old, const std::string& replacement)
{
    std::string sb;
    int start = 0;
    if (old.empty()) {
        sb += replacement;
        while (start < int(s.size())) {
            int size = 0;
            std::tie(std::ignore, size) = utf8DecodeRuneInString(s, start);
            sb += s.substr(start, size);
            sb += replacement;
            start += size;
        }
        return sb;
    }
    int end = indexFrom(s, old, start);
    while (end >= 0) {
        sb += s.substr(start, end - start);
        sb += replacement;
        start = end + int(old.size());
        end = indexFrom(s, old, start);
    }
    sb += s.substr(start);
    return sb;
}

bool stringsHasSuffix(const std::string& s, const std::string& suffix)
{
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool stringsContainsAny(const std::string& s, const std::string& chars)
{
    char32_t ch = 0;
    int size = 0;
    for (int i = 0; i < int(s.size()); i += size) {
        std::tie(ch, size) = utf8DecodeRuneInString(s, i);
        if (containsRune(chars, ch)) {
            return true;
        }
    }
    return false;
}

static bool containsRune(const std::string& s, char32_t r)
{
    char32_t ch = 0;
    int size = 0;
    for (int i = 0; i < int(s.size()); i += size) {
        std::tie(ch, size) = utf8DecodeRuneInString(s, i);
        if (ch == r) {
            return true;
        }
    }
    return false;
}

std::string stringsTrimLeft(const std::string& s, const std::string& cutset)
{
    char32_t ch = 0;
    int size = 0;
    int start = 0;
    for (; start < int(s.size()); start += size) {
        std::tie(ch, size) = utf8DecodeRuneInString(s, start);
        if (!containsRune(cutset, ch)) {
            break;
        }
    }
    return s.substr(start);
}

std::string stringsTrimRight(const std::string& s, const std::string& cutset)
{
    return stringsTrimRightFunc(s, [&](char32_t r) { return containsRune(cutset, r); });
}

std::string stringsTrimRightFunc(const std::string& s, const std::function<bool(char32_t)>& f)
{
    char32_t ch = 0;
    int size = 0;
    int end = int(s.size());
    for (; end > 0; end -= size) {
        std::tie(ch, size) = decodeLastRune(s, end);
        if (!f(ch)) {
            break;
        }
    }
    return s.substr(0, end);
}

std::string stringsTrimSpace(const std::string& s)
{
    std::string trimmed = stringsTrimRightFunc(s, unicodeIsSpace);
    char32_t ch = 0;
    int size = 0;
    int start = 0;
    for (; start < int(trimmed.size()); start += size) {
        std::tie(ch, size) = utf8DecodeRuneInString(trimmed, start);
        if (!unicodeIsSpace(ch)) {
            break;
        }
    }
    return trimmed.substr(start);
}

std::tuple<char32_t, int> utf8DecodeRuneInString(const std::string& s, int offset)
{
    int n = int(s.size()) - offset;
    if (n < 1) {
        return {utf8RuneError, 0};
    }
    unsigned char s0 = s[offset];
    if (s0 < 0x80) {
        return {s0, 1};
    }
    int size = 0;
    char32_t r = 0;
    unsigned char lo = 0x80;
    unsigned char hi = 0xBF;
    if (0xC2 <= s0 && s0 <= 0xDF) {
        size = 2;
        r = s0 & 0x1F;
    } else if (0xE0 <= s0 && s0 <= 0xEF) {
        size = 3;
        r = s0 & 0x0F;
        if (s0 == 0xE0) {
            lo = 0xA0;
        } else if (s0 == 0xED) {
            hi = 0x9F;
        }
    } else if (0xF0 <= s0 && s0 <= 0xF4) {
        size = 4;
        r = s0 & 0x07;
        if (s0 == 0xF0) {
            lo = 0x90;
        } else if (s0 == 0xF4) {
            hi = 0x8F;
        }
    } else {
        return {utf8RuneError, 1};
    }
    if (n < size) {
        return {utf8RuneError, 1};
    }
    for (int i = 1; i < size; i++) {
        unsigned char c = s[offset + i];
        if (c < lo || hi < c) {
            return {utf8RuneError, 1};
        }
        r = (r << 6) | (c & 0x3F);
        lo = 0x80;
        hi = 0xBF;
    }
    return {r, size};
}

// Matches Go's utf8.DecodeLastRuneInString(s[:end]), for an end above 0.
static std::tuple<char32_t, int> decodeLastRune(const std::string& s, int end)
{
    for (int start = std::max(end - 4, 0); start < end; start++) {
        char32_t ch = 0;
        int size = 0;
        std::tie(ch, size) = utf8DecodeRuneInString(s, start);
        if (start + size == end) {
            return {ch, size};
        }
    }
    return {utf8RuneError, 1};
}

int utf8RuneCountInString(const std::string& s)
{
    int n = 0;
    int size = 0;
    for (int i = 0; i < int(s.size()); i += size) {
        std::tie(std::ignore, size) = utf8DecodeRuneInString(s, i);
        n++;
    }
    return n;
}

void utf8AppendRune(std::string& sb, char32_t r)
{
    if (r > 0x10FFFF || (0xD800 <= r && r <= 0xDFFF)) {
        r = utf8RuneError;
    }
    if (r <= 0x7F) {
        sb += char(r);
    } else if (r <= 0x7FF) {
        sb += char(0xC0 | (r >> 6));
        sb += char(0x80 | (r & 0x3F));
    } else if (r <= 0xFFFF) {
        sb += char(0xE0 | (r >> 12));
        sb += char(0x80 | ((r >> 6) & 0x3F));
        sb += char(0x80 | (r & 0x3F));
    } else {
        sb += char(0xF0 | (r >> 18));
        sb += char(0x80 | ((r >> 12) & 0x3F));
        sb += char(0x80 | ((r >> 6) & 0x3F));
        sb += char(0x80 | (r & 0x3F));
    }
}

std::string stringFromRune(char32_t r)
{
    std::string sb;
    utf8AppendRune(sb, r);
    return sb;
}

static bool isInTable(const unicodeRange* table, int tableLen, char32_t r)
{
    int lo = 0;
    int hi = tableLen;
    while (lo < hi) {
        int m = lo + (hi - lo) / 2;
        const unicodeRange& range = table[m];
        if (range.Lo <= r && r <= range.Hi) {
            return (r - range.Lo) % range.Stride == 0;
        }
        if (r < range.Lo) {
            hi = m;
        } else {
            lo = m + 1;
        }
    }
    return false;
}

bool unicodeIsLetter(char32_t r)
{
    return isInTable(unicodeLetter, unicodeLetterLen, r);
}

bool unicodeIsDigit(char32_t r)
{
    return isInTable(unicodeDigit, unicodeDigitLen, r);
}

bool unicodeIsSpace(char32_t r)
{
    return isInTable(unicodeWhiteSpace, unicodeWhiteSpaceLen, r);
}

std::tuple<int64_t, std::string> strconvParseInt(const std::string& s)
{
    bool neg = !s.empty() && s[0] == '-';
    bool hasSign = neg || (!s.empty() && s[0] == '+');
    uint64_t un = 0;
    std::string err;
    std::tie(un, err) = parseUint(hasSign ? s.substr(1) : s);
    if (err == errSyntax) {
        return {0, parseIntError(s, errSyntax)};
    }

    constexpr int64_t maxInt64 = std::numeric_limits<int64_t>::max();
    constexpr int64_t minInt64 = std::numeric_limits<int64_t>::min();
    constexpr uint64_t cutoff = uint64_t(1) << 63;
    if (!neg && un >= cutoff) {
        return {maxInt64, parseIntError(s, errRange)};
    }
    if (neg && un > cutoff) {
        return {minInt64, parseIntError(s, errRange)};
    }
    if (neg && un == cutoff) {
        return {minInt64, ""};
    }
    int64_t n = int64_t(un);
    if (neg) {
        n = -n;
    }
    return {n, ""};
}

// Matches Go's strconv.ParseUint(s, 0, 64), except that the error is only
// errSyntax or errRange.
static std::tuple<uint64_t, std::string> parseUint(const std::string& s)
{
    if (s.empty()) {
        return {0, errSyntax};
    }

    int base = 10;
    int start = 0;
    if (s[0] == '0') {
        base = 8;
        start = 1;
        if (s.size() >= 3) {
            int prefix = lower(s[1]);
            if (prefix == 'b') {
                base = 2;
                start = 2;
            } else if (prefix == 'o') {
                start = 2;
            } else if (prefix == 'x') {
                base = 16;
                start = 2;
            }
        }
    }

    constexpr uint64_t maxVal = std::numeric_limits<uint64_t>::max();
    bool underscores = false;
    uint64_t n = 0;
    for (int i = start; i < int(s.size()); i++) {
        int c = s[i];
        int d = 0;
        if (c == '_') {
            underscores = true;
            continue;
        } else if ('0' <= c && c <= '9') {
            d = c - '0';
        } else if ('a' <= lower(c) && lower(c) <= 'z') {
            d = lower(c) - 'a' + 10;
        } else {
            return {0, errSyntax};
        }

        if (d >= base) {
            return {0, errSyntax};
        }

        if (n > (maxVal - d) / base) {
            return {maxVal, errRange};
        }
        n = n * base + d;
    }

    if (underscores && !underscoreOK(s)) {
        return {0, errSyntax};
    }

    return {n, ""};
}

static int lower(int c)
{
    return c | ('x' - 'X');
}

// Matches Go's strconv.underscoreOK, for a string without a sign.
static bool underscoreOK(const std::string& s)
{
    // saw tracks the last character (class) we saw:
    // ^ for beginning of number,
    // 0 for a digit or base prefix,
    // _ for an underscore,
    // ! for none of the above.
    char saw = '^';
    int i = 0;

    // Optional base prefix.
    bool hex = false;
    if (s.size() >= 2 && s[0] == '0' && (lower(s[1]) == 'b' || lower(s[1]) == 'o' || lower(s[1]) == 'x')) {
        i = 2;
        saw = '0';  // base prefix counts as a digit for "underscore as digit separator"
        hex = lower(s[1]) == 'x';
    }

    // Number proper.
    for (; i < int(s.size()); i++) {
        // Digits are always okay.
        if (('0' <= s[i] && s[i] <= '9') || (hex && 'a' <= lower(s[i]) && lower(s[i]) <= 'f')) {
            saw = '0';
            continue;
        }
        // Underscore must follow digit.
        if (s[i] == '_') {
            if (saw != '0') {
                return false;
            }
            saw = '_';
            continue;
        }
        // Underscore must also be followed by digit.
        if (saw == '_') {
            return false;
        }
        // Saw non-digit, non-underscore.
        saw = '!';
    }
    return saw != '_';
}

static std::string parseIntError(const std::string& s, const std::string& err)
{
    return "strconv.ParseInt: parsing " + quote(s) + ": " + err;
}

// Matches Go's strconv.Quote, except that it never escapes a valid non-ASCII
// character. Go escapes the unprintable ones, which needs its IsPrint tables.
static std::string quote(const std::string& s)
{
    std::string sb = "\"";
    char32_t ch = 0;
    int size = 0;
    for (int i = 0; i < int(s.size()); i += size) {
        std::tie(ch, size) = utf8DecodeRuneInString(s, i);
        if (ch == utf8RuneError && size == 1) {
            sb += fmtSprintf("\\x%02x", int(static_cast<unsigned char>(s[i])));
            continue;
        }
        switch (ch) {
        case '"':
            sb += "\\\"";
            break;
        case '\\':
            sb += "\\\\";
            break;
        case '\a':
            sb += "\\a";
            break;
        case '\b':
            sb += "\\b";
            break;
        case '\f':
            sb += "\\f";
            break;
        case '\n':
            sb += "\\n";
            break;
        case '\r':
            sb += "\\r";
            break;
        case '\t':
            sb += "\\t";
            break;
        case '\v':
            sb += "\\v";
            break;
        default:
            if (ch < ' ' || ch == 0x7F) {
                sb += fmtSprintf("\\x%02x", int(ch));
            } else {
                utf8AppendRune(sb, ch);
            }
            break;
        }
    }
    sb += "\"";
    return sb;
}

std::string osPathError(const std::string& op, const std::string& path)
{
    std::string err = std::strerror(errno);
    // Go's own list of these messages is made from strerror's, with this change.
    if (err.size() > 1 && 'A' <= err[0] && err[0] <= 'Z' && 'a' <= err[1] && err[1] <= 'z') {
        err[0] = char(lowerASCII(err[0]));
    }
    return op + " " + path + ": " + err;
}

std::tuple<std::string, std::string> ioutilReadAll(std::FILE* f, const std::string& name)
{
    std::string sb;
    char buf[4096];
    while (true) {
        int n = int(std::fread(buf, 1, sizeof(buf), f));
        if (n == 0) {
            break;
        }
        sb.append(buf, n);
    }
    if (std::ferror(f) != 0) {
        return {sb, osPathError("read", name)};
    }
    return {sb, ""};
}

std::tuple<std::string, std::string> ioutilReadFile(const std::string& filename)
{
    std::FILE* f = std::fopen(filename.c_str(), "rb");
    if (f == nullptr) {
        return {"", osPathError("open", filename)};
    }
    auto [bytes, err] = ioutilReadAll(f, filename);
    std::fclose(f);
    return {bytes, err};
}

std::vector<std::string> bufioScanLines(const std::string& s)
{
    constexpr std::string::size_type maxScanTokenSize = 64 * 1024;
    std::vector<std::string> lines;
    std::string::size_type start = 0;
    while (start < s.size()) {
        std::string::size_type end = s.find('\n', start);
        if (end == std::string::npos) {
            end = s.size();
        }
        if (end - start >= maxScanTokenSize) {
            break;
        }
        std::string line = s.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(line);
        start = end + 1;
    }
    return lines;
}

std::string urlQueryUnescape(const std::string& s)
{
    std::string t;
    for (int i = 0; i < int(s.size()); i++) {
        if (s[i] == '%') {
            if (i + 2 >= int(s.size()) || unhex(s[i + 1]) == -1 || unhex(s[i + 2]) == -1) {
                return "";
            }
            t += char(unhex(s[i + 1]) * 16 + unhex(s[i + 2]));
            i += 2;
        } else if (s[i] == '+') {
            t += ' ';
        } else {
            t += s[i];
        }
    }
    return t;
}

// Returns -1 for a character that isn't a hexadecimal digit.
static int unhex(char c)
{
    if ('0' <= c && c <= '9') {
        return c - '0';
    } else if ('a' <= c && c <= 'f') {
        return c - 'a' + 10;
    } else if ('A' <= c && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

flagFlagSet::flagFlagSet(const std::string& name)
    : name(name)
{
}

std::shared_ptr<bool> flagFlagSet::Bool(const std::string& name, bool value, const std::string& usage)
{
    auto p = std::make_shared<bool>(value);
    flagFlag& flag = formal[name];
    flag.Usage = usage;
    flag.DefValue = value ? "true" : "";
    flag.Set = [p](const std::string& s) { return setBool(*p, s); };
    return p;
}

static std::string setBool(bool& b, const std::string& s)
{
    if (s == "1" || s == "t" || s == "T" || s == "true" || s == "TRUE" || s == "True") {
        b = true;
    } else if (s == "0" || s == "f" || s == "F" || s == "false" || s == "FALSE" || s == "False") {
        b = false;
    } else {
        b = false;
        return "parse error";
    }
    return "";
}

std::shared_ptr<int> flagFlagSet::Int(const std::string& name, int value, const std::string& usage)
{
    auto p = std::make_shared<int>(value);
    flagFlag& flag = formal[name];
    flag.Usage = usage;
    flag.typeName = "int";
    flag.DefValue = value != 0 ? fmtSprintf("%d", value) : "";
    flag.Set = [p](const std::string& s) { return setInt(*p, s); };
    return p;
}

static std::string setInt(int& i, const std::string& s)
{
    auto [v, err] = strconvParseInt(s);
    i = int(std::clamp<int64_t>(v, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
    if (!err.empty()) {
        return stringsHasSuffix(err, errRange) ? errRange : "parse error";
    }
    return "";
}

std::shared_ptr<std::string> flagFlagSet::String(const std::string& name, const std::string& value, const std::string& usage)
{
    auto p = std::make_shared<std::string>(value);
    flagFlag& flag = formal[name];
    flag.Usage = usage;
    flag.typeName = "string";
    flag.DefValue = !value.empty() ? quote(value) : "";
    flag.Set = [p](const std::string& s) {
        *p = s;
        return "";
    };
    return p;
}

void flagFlagSet::Func(const std::string& name, const std::string& usage, const std::function<std::string(const std::string&)>& fn)
{
    flagFlag& flag = formal[name];
    flag.Usage = usage;
    flag.typeName = "value";
    flag.Set = fn;
}

std::string flagFlagSet::Usage() const
{
    std::string sb = "Usage of " + name + ":\n";
    for (const auto& [flagName, flag] : formal) {
        std::string b = "  -" + flagName;
        if (!flag.typeName.empty()) {
            b += " " + flag.typeName;
        }
        // Boolean flags of one ASCII letter are so common we
        // treat them specially, putting their usage on the same line.
        if (b.size() <= 4) {
            b += "\t";
        } else {
            // Four spaces before the tab triggers good alignment
            // for both 4- and 8-space tab stops.
            b += "\n    \t";
        }
        b += flag.Usage;
        if (!flag.DefValue.empty()) {
            b += " (default " + flag.DefValue + ")";
        }
        sb += b + "\n";
    }
    return sb;
}

std::string flagFlagSet::Parse(const std::vector<std::string>& arguments)
{
    int i = 0;
    while (i < int(arguments.size())) {
        std::string s = arguments[i];
        if (s.size() < 2 || s[0] != '-' || s == "--") {
            break;
        }
        std::string name = s.substr(s[1] == '-' ? 2 : 1);
        if (name[0] == '-' || name[0] == '=') {
            return "bad flag syntax: " + s;
        }

        // it's a flag. does it have an argument?
        i++;
        std::string value;
        int equals = stringsIndex(name, "=");
        bool hasValue = equals != -1;
        if (hasValue) {
            value = name.substr(equals + 1);
            name = name.substr(0, equals);
        }
        auto it = formal.find(name);
        if (it == formal.end()) {
            if (name == "help" || name == "h") {  // special case for nice help message.
                return flagErrHelp;
            }
            return "flag provided but not defined: -" + name;
        }
        const flagFlag& flag = it->second;

        if (flag.typeName.empty()) {  // special case: doesn't need an arg
            std::string err = flag.Set(hasValue ? value : "true");
            if (!err.empty()) {
                return "invalid boolean value " + quote(value) + " for -" + name + ": " + err;
            }
        } else {
            // It must have a value, which might be the next argument.
            if (!hasValue && i < int(arguments.size())) {
                // value is the next arg
                hasValue = true;
                value = arguments[i];
                i++;
            }
            if (!hasValue) {
                return "flag needs an argument: -" + name;
            }
            std::string err = flag.Set(value);
            if (!err.empty()) {
                return "invalid value " + quote(value) + " for flag -" + name + ": " + err;
            }
        }
    }
    return "";
}

std::vector<std::vector<int>> regexpFindAllStringSubmatchIndex(const std::regex& re, const std::string& s)
{
    std::vector<std::vector<int>> result;
    int end = int(s.size());
    int pos = 0;
    int prevMatchEnd = -1;
    while (pos <= end) {
        std::regex_constants::match_flag_type flags = std::regex_constants::match_default;
        if (pos > 0) {
            flags = std::regex_constants::match_prev_avail;
        }
        std::smatch match;
        if (!std::regex_search(s.begin() + pos, s.end(), match, re, flags)) {
            break;
        }
        std::vector<int> matches;
        for (const std::ssub_match& group : match) {
            matches.push_back(group.matched ? int(group.first - s.begin()) : -1);
            matches.push_back(group.matched ? int(group.second - s.begin()) : -1);
        }

        bool accept = true;
        if (matches[1] == pos) {
            // We've found an empty match.
            if (matches[0] == prevMatchEnd) {
                // We don't allow an empty match right
                // after a previous match, so ignore it.
                accept = false;
            }
            int width = 0;
            std::tie(std::ignore, width) = utf8DecodeRuneInString(s, pos);
            if (width > 0) {
                pos += width;
            } else {
                pos = end + 1;
            }
        } else {
            pos = matches[1];
        }
        prevMatchEnd = matches[1];

        if (accept) {
            result.push_back(matches);
        }
    }
    return result;
}

std::string regexpExpandString(const std::string& tmpl, const std::string& src, const std::vector<int>& match)
{
    std::string sb;
    int start = 0;
    while (start < int(tmpl.size())) {
        int dollar = indexFrom(tmpl, "$", start);
        if (dollar < 0) {
            break;
        }
        sb += tmpl.substr(start, dollar - start);
        start = dollar + 1;
        if (start < int(tmpl.size()) && tmpl[start] == '$') {
            // Treat $$ as $.
            sb += '$';
            start++;
            continue;
        }
        auto [num, rest, ok] = extract(tmpl, start);
        if (!ok) {
            // Malformed; treat $ as raw text.
            sb += '$';
            continue;
        }
        start = rest;
        if (num >= 0 && 2 * num + 1 < int(match.size()) && match[2 * num] >= 0) {
            sb += src.substr(match[2 * num], match[2 * num + 1] - match[2 * num]);
        }
    }
    sb += tmpl.substr(start);
    return sb;
}

// Matches Go's regexp.extract(str[start:]), which reads a leading "name" or
// "{name}". Returns the group number, or -1 if the name isn't a number, and the
// offset in str of the text after it.
static std::tuple<int, int, bool> extract(const std::string& str, int start)
{
    bool brace = false;
    if (start < int(str.size()) && str[start] == '{') {
        brace = true;
        start++;
    }
    char32_t ch = 0;
    int size = 0;
    int i = start;
    for (; i < int(str.size()); i += size) {
        std::tie(ch, size) = utf8DecodeRuneInString(str, i);
        if (!unicodeIsLetter(ch) && !unicodeIsDigit(ch) && ch != '_') {
            break;
        }
    }
    if (i == start) {
        // empty name is not okay
        return {0, 0, false};
    }
    std::string name = str.substr(start, i - start);
    if (brace) {
        if (i >= int(str.size()) || str[i] != '}') {
            // missing closing brace
            return {0, 0, false};
        }
        i++;
    }

    // Parse number.
    int num = 0;
    for (char c : name) {
        if (c < '0' || '9' < c || num >= 100000000) {
            num = -1;
            break;
        }
        num = num * 10 + (c - '0');
    }
    // Disallow leading zeros.
    if (name[0] == '0' && name.size() > 1) {
        num = -1;
    }
    return {num, i, true};
}

bool regexpIsWord(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || c == '_' || (c >= 'a' && c <= 'z');
}

void regexpSkipWord(const std::string& s, int& index)
{
    while (index < int(s.size()) && regexpIsWord(s[index])) {
        index++;
    }
}

void regexpSkipSpace(const std::string& s, int& index)
{
    while (index < int(s.size()) && (s[index] == ' ' || s[index] == '\t' || s[index] == '\n' || s[index] == '\f' || s[index] == '\r')) {
        index++;
    }
}

json11::Json jsonField(const json11::Json& json, const std::string& name)
{
    return json[jsonFieldKey(json, name)];
}

// jsonFieldKey returns the key that jsonField reads, which is name itself if there
// is none.
static std::string jsonFieldKey(const json11::Json& json, const std::string& name)
{
    if (json.object_items().count(name) == 0) {
        for (const auto& [key, value] : json.object_items()) {
            if (equalFoldASCII(key, name)) {
                return key;
            }
        }
    }
    return name;
}

static bool equalFoldASCII(const std::string& s, const std::string& t)
{
    if (s.size() != t.size()) {
        return false;
    }
    for (int i = 0; i < int(s.size()); i++) {
        if (lowerASCII(s[i]) != lowerASCII(t[i])) {
            return false;
        }
    }
    return true;
}

static int lowerASCII(int c)
{
    if ('A' <= c && c <= 'Z') {
        return c + ('a' - 'A');
    }
    return c;
}

void jsonCheckType(const json11::Json& json, json11::Json::Type type, const std::string& name, std::string& err)
{
    if (json.is_null() || json.type() == type || !err.empty()) {
        return;
    }
    std::string typeName;
    switch (type) {
    case json11::Json::NUL:
        typeName = "null";
        break;
    case json11::Json::NUMBER:
        typeName = "a number";
        break;
    case json11::Json::BOOL:
        typeName = "a boolean";
        break;
    case json11::Json::STRING:
        typeName = "a string";
        break;
    case json11::Json::ARRAY:
        typeName = "an array";
        break;
    case json11::Json::OBJECT:
        typeName = "an object";
        break;
    }
    err = fmtSprintf("invalid JSON value for '%s': expected %s", name.c_str(), typeName.c_str());
}

int jsonInt(const json11::Json& json, const std::string& name, std::string& err)
{
    jsonCheckType(json, json11::Json::NUMBER, name, err);
    double number = json.number_value();
    if (number < std::numeric_limits<int>::min() || std::numeric_limits<int>::max() < number || number != std::floor(number)) {
        if (err.empty()) {
            err = fmtSprintf("invalid JSON value for '%s': expected an integer", name.c_str());
        }
        return 0;
    }
    return json.int_value();
}

std::tuple<json11::Json, std::string> jsonParse(const std::string& data)
{
    std::string sb;
    int size = 0;
    for (int i = 0; i < int(data.size()); i += size) {
        if (data[i] != '\\') {
            char32_t ch = 0;
            std::tie(ch, size) = utf8DecodeRuneInString(data, i);
            utf8AppendRune(sb, ch);
            continue;
        }
        int r = getu4(data, i);
        int r2 = getu4(data, i + 6);
        if (0xD800 <= r && r <= 0xDBFF && 0xDC00 <= r2 && r2 <= 0xDFFF) {
            size = 12;
            sb += data.substr(i, size);
        } else if (0xD800 <= r && r <= 0xDFFF) {
            size = 6;
            utf8AppendRune(sb, utf8RuneError);
        } else {
            size = 2;
            sb += data.substr(i, size);
        }
    }
    std::string err;
    json11::Json json = json11::Json::parse(sb, err);
    return {json, err};
}

// getu4 matches encoding/json's: it returns the code of the \uXXXX escape at an
// offset of s, or -1 if there is none.
static int getu4(const std::string& s, int offset)
{
    if (int(s.size()) < offset + 6 || s[offset] != '\\' || s[offset + 1] != 'u') {
        return -1;
    }
    int r = 0;
    for (int i = offset + 2; i < offset + 6; i++) {
        int c = unhex(s[i]);
        if (c == -1) {
            return -1;
        }
        r = r * 16 + c;
    }
    return r;
}

std::string jsonMarshal(const json11::Json& json)
{
    std::string data = json.dump();
    std::string sb;
    int size = 0;
    for (int i = 0; i < int(data.size()); i += size) {
        char32_t ch = 0;
        std::tie(ch, size) = utf8DecodeRuneInString(data, i);
        utf8AppendRune(sb, ch);
    }
    return sb;
}

void jsonSetOmitEmpty(json11::Json::object& object, const std::string& key, const json11::Json& value)
{
    bool empty = false;
    switch (value.type()) {
    case json11::Json::NUL:
        empty = true;
        break;
    case json11::Json::NUMBER:
        empty = value.number_value() == 0;
        break;
    case json11::Json::BOOL:
        empty = !value.bool_value();
        break;
    case json11::Json::STRING:
        empty = value.string_value().empty();
        break;
    case json11::Json::ARRAY:
        empty = value.array_items().empty();
        break;
    case json11::Json::OBJECT:
        empty = value.object_items().empty();
        break;
    }
    if (!empty) {
        object[key] = value;
    }
}

std::string jsonUnmarshalTypeError(const json11::Json& json, const std::string& type)
{
    std::string value;
    switch (json.type()) {
    case json11::Json::NUL:
        value = "null";
        break;
    case json11::Json::NUMBER:
        value = "number";
        break;
    case json11::Json::BOOL:
        value = "bool";
        break;
    case json11::Json::STRING:
        value = "string";
        break;
    case json11::Json::ARRAY:
        value = "array";
        break;
    case json11::Json::OBJECT:
        value = "object";
        break;
    }
    return fmtSprintf("json: cannot unmarshal %s into Go value of type %s", value.c_str(), type.c_str());
}

std::tuple<std::string, std::string> jsonUnmarshalString(const json11::Json& json, const std::string& type)
{
    std::string err;
    if (!json.is_null() && !json.is_string()) {
        err = jsonUnmarshalTypeError(json, type);
    }
    return {json.string_value(), err};
}

std::tuple<int, std::string> jsonUnmarshalInt(const json11::Json& json, const std::string& type)
{
    if (!json.is_null() && !json.is_number()) {
        return {0, jsonUnmarshalTypeError(json, type)};
    }
    double number = json.number_value();
    // As doubles, the largest int64_t and the number after it are the same.
    if (number != std::floor(number) || std::abs(number) > std::ldexp(1.0, 63)) {
        return {0, jsonNumberError(json, type)};
    }
    number = std::max<double>(number, std::numeric_limits<int>::min());
    number = std::min<double>(number, std::numeric_limits<int>::max());
    return {int(number), ""};
}

std::tuple<uint64_t, std::string> jsonUnmarshalUint(const json11::Json& json, const std::string& type)
{
    if (!json.is_null() && !json.is_number()) {
        return {0, jsonUnmarshalTypeError(json, type)};
    }
    double number = json.number_value();
    // As doubles, the largest uint64_t and the number after it are the same.
    if (number != std::floor(number) || number < 0 || number > std::ldexp(1.0, 64)) {
        return {0, jsonNumberError(json, type)};
    }
    if (number == std::ldexp(1.0, 64)) {
        return {std::numeric_limits<uint64_t>::max(), ""};
    }
    return {uint64_t(number), ""};
}

std::tuple<std::vector<std::string>, std::string> jsonUnmarshalStringSlice(const json11::Json& json, const std::string& type)
{
    std::vector<std::string> values;
    std::string err;
    if (!json.is_null() && !json.is_array()) {
        err = jsonUnmarshalTypeError(json, type);
    }
    for (const json11::Json& item : json.array_items()) {
        auto [value, itemErr] = jsonUnmarshalString(item, type.substr(2));
        if (err.empty()) {
            err = itemErr;
        }
        values.push_back(value);
    }
    return {values, err};
}

// jsonNumberError is jsonUnmarshalTypeError for a number that a Go integer can't
// hold. Go writes the number as the input does.
static std::string jsonNumberError(const json11::Json& json, const std::string& type)
{
    return fmtSprintf("json: cannot unmarshal number %s into Go value of type %s", json.dump().c_str(), type.c_str());
}

jsonStructDecoder::jsonStructDecoder(const json11::Json& json, const std::string& type, std::string& err)
    : json(json), structName(type.substr(stringsIndex(type, ".") + 1)), err(err)
{
    if (!json.is_null() && !json.is_object() && err.empty()) {
        err = jsonUnmarshalTypeError(json, type);
    }
}

std::string jsonStructDecoder::String(const std::string& name, const std::string& type)
{
    auto [value, fieldErr] = jsonUnmarshalString(jsonField(json, name), type);
    addError(name, fieldErr);
    return value;
}

bool jsonStructDecoder::Bool(const std::string& name)
{
    json11::Json value = jsonField(json, name);
    if (!value.is_null() && !value.is_bool()) {
        addError(name, jsonUnmarshalTypeError(value, "bool"));
    }
    return value.bool_value();
}

int jsonStructDecoder::Int(const std::string& name, const std::string& type)
{
    auto [value, fieldErr] = jsonUnmarshalInt(jsonField(json, name), type);
    addError(name, fieldErr);
    return value;
}

uint64_t jsonStructDecoder::Uint(const std::string& name, const std::string& type)
{
    auto [value, fieldErr] = jsonUnmarshalUint(jsonField(json, name), type);
    addError(name, fieldErr);
    return value;
}

json11::Json jsonStructDecoder::Interface(const std::string& name)
{
    return jsonField(json, name);
}

std::optional<json11::Json> jsonStructDecoder::RawMessage(const std::string& name)
{
    std::string key = jsonFieldKey(json, name);
    if (json.object_items().count(key) == 0) {
        return std::nullopt;
    }
    return json[key];
}

std::vector<json11::Json> jsonStructDecoder::Array(const std::string& name, const std::string& type)
{
    json11::Json value = jsonField(json, name);
    if (!value.is_null() && !value.is_array()) {
        addError(name, jsonUnmarshalTypeError(value, type));
    }
    return value.array_items();
}

std::vector<std::string> jsonStructDecoder::StringSlice(const std::string& name, const std::string& type)
{
    auto [values, fieldErr] = jsonUnmarshalStringSlice(jsonField(json, name), type);
    addError(name, fieldErr);
    return values;
}

std::vector<int> jsonStructDecoder::IntSlice(const std::string& name, const std::string& type)
{
    std::vector<int> values;
    for (const json11::Json& item : Array(name, type)) {
        auto [value, fieldErr] = jsonUnmarshalInt(item, type.substr(2));
        addError(name, fieldErr);
        values.push_back(value);
    }
    return values;
}

jsonStructDecoder jsonStructDecoder::Anonymous(const std::string& name)
{
    json11::Json value = jsonField(json, name);
    if (!value.is_null() && !value.is_object()) {
        addError(name, jsonUnmarshalTypeError(value, "struct { ... }"));
    }
    jsonStructDecoder decoder(value, "", err);
    decoder.path = path + name + ".";
    return decoder;
}

void jsonStructDecoder::addError(const std::string& name, std::string fieldErr)
{
    if (fieldErr.empty() || !err.empty()) {
        return;
    }
    // The error is about the value itself, or about a field of a struct inside it.
    const std::string valuePrefix = " into Go value of type ";
    const std::string fieldPrefix = " into Go struct field ";
    if (int i = stringsIndex(fieldErr, valuePrefix); i != -1) {
        fieldErr.replace(i, valuePrefix.size(), fieldPrefix + structName + "." + path + name + " of type ");
    } else if (int j = stringsIndex(fieldErr, fieldPrefix); j != -1) {
        fieldErr.insert(fieldErr.find('.', j) + 1, path + name + ".");
    }
    err = fieldErr;
}

}  // namespace poryscript
