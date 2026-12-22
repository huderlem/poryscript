#include "goutil.h"

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>
#include <tuple>
#include <vector>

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

}  // namespace poryscript
