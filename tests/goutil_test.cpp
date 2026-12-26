#include <cerrno>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <regex>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "goutil.h"

namespace poryscript {

// The expected values come from running the real functions with Go 1.19.13, except
// for jsonField, jsonCheckType and jsonInt, which have no Go namesake.

TEST_CASE("fmtSprintf")
{
    CHECK(fmtSprintf("%s", "") == "");
    CHECK(fmtSprintf("no verbs") == "no verbs");
    CHECK(fmtSprintf("line %d: %s", 12, "missing name for script") == "line 12: missing name for script");
    CHECK(fmtSprintf("%d %d", std::numeric_limits<int>::min(), std::numeric_limits<int>::max()) == "-2147483648 2147483647");
    CHECK(fmtSprintf("100%%") == "100%");
    CHECK(fmtSprintf("'%s'", "giveitém") == "'giveitém'");

    std::string text(5000, 'a');
    CHECK(fmtSprintf("<%s|%d|%s>", text.c_str(), 7, text.c_str()) == "<" + text + "|7|" + text + ">");
}

TEST_CASE("stringSlice")
{
    struct test {
        int low = 0;
        int high = 0;
        std::string want;
    };
    std::vector<test> tests = {
        {0, 4, "abcd"},
        {1, 3, "bc"},
        {0, 0, ""},
        {4, 4, ""},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.low);
        CAPTURE(tt.high);
        CHECK(stringSlice("abcd", tt.low, tt.high) == tt.want);
    }
    CHECK(stringSlice("", 0, 0) == "");

    // Go panics for each of these.
    CHECK_THROWS_AS(stringSlice("abcd", -1, 2), std::out_of_range);
    CHECK_THROWS_AS(stringSlice("abcd", 0, -1), std::out_of_range);
    CHECK_THROWS_AS(stringSlice("abcd", -2, -1), std::out_of_range);
    CHECK_THROWS_AS(stringSlice("abcd", 3, 2), std::out_of_range);
    CHECK_THROWS_AS(stringSlice("abcd", 0, 5), std::out_of_range);
    CHECK_THROWS_AS(stringSlice("abcd", 5, 5), std::out_of_range);
}

TEST_CASE("stringsSplit")
{
    struct test {
        std::string s;
        std::string sep;
        std::vector<std::string> want;
    };
    std::vector<test> tests = {
        {"a,b,c", ",", {"a", "b", "c"}},
        {"abc", ",", {"abc"}},
        {"", ",", {""}},
        {"", "", {}},
        {",a,", ",", {"", "a", ""}},
        {",", ",", {"", ""}},
        {"a,,b", ",", {"a", "", "b"}},
        {"aaaaa", "aa", {"", "", "a"}},
        {"a::b::c", "::", {"a", "b", "c"}},
        {"a", "abc", {"a"}},
        {"abc", "abc", {"", ""}},
        {"aé日😀", "", {"a", "é", "日", "😀"}},
        {"éaé", "é", {"", "a", ""}},
        {"\xff" "a\xe6\x97", "", {"\xef\xbf\xbd", "a", "\xef\xbf\xbd", "\x97"}},
        {"a\xff" "b", "\xff", {"a", "b"}},
        {"line1\r\nline2\n", "\n", {"line1\r", "line2", ""}},
        {std::string("a\x00" "b,c\x00", 6), ",", {std::string("a\x00" "b", 3), std::string("c\x00", 2)}},
        {std::string("a\x00" "b\x00", 4), std::string("\x00", 1), {"a", "b", ""}},
        {std::string("a\x00" "b", 3), "", {"a", std::string("\x00", 1), "b"}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CAPTURE(tt.sep);
        CHECK(stringsSplit(tt.s, tt.sep) == tt.want);
    }
}

TEST_CASE("stringsSplitN")
{
    struct test {
        std::string s;
        std::string sep;
        int n = 0;
        std::vector<std::string> want;
    };
    std::vector<test> tests = {
        {"a=b=c", "=", 2, {"a", "b=c"}},
        {"a=b=c", "=", 0, {}},
        {"a=b=c", "=", 1, {"a=b=c"}},
        {"a=b=c", "=", 3, {"a", "b", "c"}},
        {"a=b=c", "=", 100, {"a", "b", "c"}},
        {"a=b=c", "=", -1, {"a", "b", "c"}},
        {"a=b=c", "=", -5, {"a", "b", "c"}},
        {"KEY", "=", 2, {"KEY"}},
        {"=", "=", 2, {"", ""}},
        {"KEY=", "=", 2, {"KEY", ""}},
        {"", "=", 2, {""}},
        {"", "=", 0, {}},
        {"", "", 2, {}},
        {"aéb", "", 0, {}},
        {"aéb", "", 1, {"aéb"}},
        {"aéb", "", 2, {"a", "éb"}},
        {"aéb", "", 3, {"a", "é", "b"}},
        {"aéb", "", 100, {"a", "é", "b"}},
        {"aéb", "", -1, {"a", "é", "b"}},
        {"\xff\xfe\xfd", "", 2, {"\xef\xbf\xbd", "\xfe\xfd"}},
        {"\xff\xfe\xfd", "", -1, {"\xef\xbf\xbd", "\xef\xbf\xbd", "\xfd"}},
        {std::string("a\x00=b\x00=c\x00", 8), "=", 2, {std::string("a\x00", 2), std::string("b\x00=c\x00", 5)}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CAPTURE(tt.sep);
        CAPTURE(tt.n);
        CHECK(stringsSplitN(tt.s, tt.sep, tt.n) == tt.want);
    }
}

TEST_CASE("stringsJoin")
{
    struct test {
        std::vector<std::string> elems;
        std::string sep;
        std::string want;
    };
    std::vector<test> tests = {
        {{}, ", ", ""},
        {{"a"}, ", ", "a"},
        {{"a", "b", "c"}, ", ", "a, b, c"},
        {{"a", "b"}, "", "ab"},
        {{"", "", ""}, ",", ",,"},
        {{""}, ",", ""},
        {{std::string("a\x00" "b", 3), "c"}, std::string("\x00,", 2), std::string("a\x00" "b\x00,c", 6)},
    };
    for (const test& tt : tests) {
        CHECK(stringsJoin(tt.elems, tt.sep) == tt.want);
    }
}

TEST_CASE("stringsIndex")
{
    struct test {
        std::string s;
        std::string substr;
        int want = 0;
    };
    std::vector<test> tests = {
        {"", "", 0},
        {"abc", "", 0},
        {"", "a", -1},
        {"abc", "a", 0},
        {"abc", "c", 2},
        {"abc", "bc", 1},
        {"abc", "abc", 0},
        {"abc", "abcd", -1},
        {"abc", "x", -1},
        {"abcabc", "ca", 2},
        {"aab", "ab", 1},
        {"日本é", "é", 6},
        {"a\xff" "b", "\xff", 1},
        {std::string("a\x00" "b", 3), "b", 2},
        {std::string("a\x00" "b", 3), std::string("\x00", 1), 1},
        {"ab", std::string("\x00", 1), -1},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CAPTURE(tt.substr);
        CHECK(stringsIndex(tt.s, tt.substr) == tt.want);
    }
}

TEST_CASE("stringsReplaceAll")
{
    struct test {
        std::string s;
        std::string old;
        std::string replacement;
        std::string want;
    };
    std::vector<test> tests = {
        {"a-b-c", "-", "+", "a+b+c"},
        {"abc", "x", "y", "abc"},
        {"", "x", "y", ""},
        {"", "", "x", "x"},
        {"", "", "", ""},
        {"abc", "", "-", "-a-b-c-"},
        {"abc", "", "", "abc"},
        {"é日😀", "", "-", "-é-日-😀-"},
        {"a\xff\xe6\x97", "", "-", "-a-\xff-\xe6-\x97-"},
        {"aaaaa", "aa", "b", "bba"},
        {"aaa", "a", "aa", "aaaaaa"},
        {"abab", "ab", "", ""},
        {"abc", "abc", "x", "x"},
        {"abc", "b", "b", "abc"},
        {"a\\nb", "\\n", "\n", "a\nb"},
        {"éaé", "é", "e", "eae"},
        {std::string("a\x00" "b-c", 5), "-", "+", std::string("a\x00" "b+c", 5)},
        {std::string("a\x00" "b", 3), std::string("\x00", 1), "-", "a-b"},
        {"a-b", "-", std::string("\x00", 1), std::string("a\x00" "b", 3)},
        {std::string("a\x00" "b", 3), "", "-", std::string("-a-\x00-b-", 7)},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CAPTURE(tt.old);
        CHECK(stringsReplaceAll(tt.s, tt.old, tt.replacement) == tt.want);
    }
}

TEST_CASE("stringsHasSuffix")
{
    struct test {
        std::string s;
        std::string suffix;
        bool want = false;
    };
    std::vector<test> tests = {
        {"", "", true},
        {"abc", "", true},
        {"abc", "c", true},
        {"abc", "bc", true},
        {"abc", "abc", true},
        {"abc", "ab", false},
        {"abc", "xabc", false},
        {"", "a", false},
        {"giveitém", "ém", true},
        {std::string("a\x00" "b", 3), std::string("\x00" "b", 2), true},
        {std::string("a\x00" "b", 3), "a", false},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CAPTURE(tt.suffix);
        CHECK(stringsHasSuffix(tt.s, tt.suffix) == tt.want);
    }
}

TEST_CASE("stringsContainsAny")
{
    struct test {
        std::string s;
        std::string chars;
        bool want = false;
    };
    std::vector<test> tests = {
        {"", "", false},
        {"abc", "", false},
        {"", "abc", false},
        {"abc", "xyz", false},
        {"abc", "xc", true},
        {"line\r", "\r\n", true},
        {"a longer line", "\r\n", false},
        {"a longer line\n", "\r\n", true},
        {"é", "è", false},
        {"é", "aé", true},
        {"日本", "x本", true},
        {"a\xff", "\xfe", true},
        {"a\xff", "\xef\xbf\xbd", true},
        {"a\xef\xbf\xbd", "\xff", true},
        {"é", "\xc3", false},
        {"é", "\xff", false},
        {std::string("a\x00" "b", 3), "b", true},
        {std::string("a\x00", 2), std::string("x\x00", 2), true},
        {"a", std::string("x\x00", 2), false},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CAPTURE(tt.chars);
        CHECK(stringsContainsAny(tt.s, tt.chars) == tt.want);
    }
}

TEST_CASE("stringsTrimLeft and stringsTrimRight")
{
    struct test {
        std::string s;
        std::string cutset;
        std::string wantLeft;
        std::string wantRight;
    };
    std::vector<test> tests = {
        {"", "", "", ""},
        {"", "a", "", ""},
        {"  a  ", "", "  a  ", "  a  "},
        {"  a  ", " ", "a  ", "  a"},
        {" \t a \t ", " \t", "a \t ", " \t a"},
        {"aaa", "a", "", ""},
        {"abc", "x", "abc", "abc"},
        {"line\r\r", "\r", "line\r\r", "line"},
        {"ééaéé", "é", "aéé", "ééa"},
        {"éa日bé日", "日é", "a日bé日", "éa日b"},
        {"èaè", "é", "èaè", "èaè"},
        {"\xff" "a\xff", "\xfe", "a\xff", "\xff" "a"},
        {"\xef\xbf\xbd" "a\xef\xbf\xbd", "\xff", "a\xef\xbf\xbd", "\xef\xbf\xbd" "a"},
        {"\xff" "a\xff", "\xef\xbf\xbd", "a\xff", "\xff" "a"},
        {"\xff" "a\xff", "a", "\xff" "a\xff", "\xff" "a\xff"},
        {"\xa9" "a\xc3", "é", "\xa9" "a\xc3", "\xa9" "a\xc3"},
        {"éa\xe6\x97", "\xef\xbf\xbd", "éa\xe6\x97", "éa"},
        {"éaé\xa9", "\xef\xbf\xbd", "éaé\xa9", "éaé"},
        {"\x80\x80\x80\x80\x80" "a\x80\x80\x80\x80\x80", "\xef\xbf\xbd", "a\x80\x80\x80\x80\x80", "\x80\x80\x80\x80\x80" "a"},
        {"😀a😀", "😀", "a😀", "😀a"},
        {std::string(" a\x00" "b ", 5), " ", std::string("a\x00" "b ", 4), std::string(" a\x00" "b", 4)},
        {std::string("\x00" "a\x00", 3), std::string("\x00", 1), std::string("a\x00", 2), std::string("\x00" "a", 2)},
        {std::string("\x00" "a\x00", 3), std::string(" \x00", 2), std::string("a\x00", 2), std::string("\x00" "a", 2)},
        {std::string("\x00" "a\x00", 3), " ", std::string("\x00" "a\x00", 3), std::string("\x00" "a\x00", 3)},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CAPTURE(tt.cutset);
        CHECK(stringsTrimLeft(tt.s, tt.cutset) == tt.wantLeft);
        CHECK(stringsTrimRight(tt.s, tt.cutset) == tt.wantRight);
    }
}

TEST_CASE("stringsTrimRightFunc")
{
    struct test {
        std::string s;
        std::string want;
    };
    std::vector<test> tests = {
        {"", ""},
        {"abc", "abc"},
        {"abc \t\r\n", "abc"},
        {" abc", " abc"},
        {" \n ", ""},
        {"a b ", "a b"},
        {"é ", "é"},
        {"a\xc2\xa0\xc2\x85", "a"},
        {"a\xe3\x80\x80\xe2\x80\x83", "a"},
        {"a\xff ", "a\xff"},
        {"a \xff", "a \xff"},
        {"a\xa0", "a\xa0"},
        {"a\x85", "a\x85"},
        {"日", "日"},
        {"a\xe2\x80\x8b", "a\xe2\x80\x8b"},
        {std::string("a\x00" "b ", 4), std::string("a\x00" "b", 3)},
        {std::string("a\x00 ", 3), std::string("a\x00", 2)},
        {std::string("a \x00", 3), std::string("a \x00", 3)},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CHECK(stringsTrimRightFunc(tt.s, unicodeIsSpace) == tt.want);
    }
}

TEST_CASE("stringsTrimSpace")
{
    struct test {
        std::string s;
        std::string want;
    };
    std::vector<test> tests = {
        {"", ""},
        {"abc", "abc"},
        {" \t\n\v\f\r", ""},
        {" \t\n\v\f\rabc \t\n\v\f\r", "abc"},
        {" a b ", "a b"},
        {" é ", "é"},
        {"\xc2\xa0\xc2\x85" "a\xc2\xa0\xc2\x85", "a"},
        {" \xe3\x80\x80 a \xe2\x80\x83 ", "a"},
        {"\xe2\x80\x8b", "\xe2\x80\x8b"},
        {" \xff ", "\xff"},
        {"\xa0" "a\x85", "\xa0" "a\x85"},
        {"\x80 \x80", "\x80 \x80"},
        {std::string("\x00 ", 2), std::string("\x00", 1)},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CHECK(stringsTrimSpace(tt.s) == tt.want);
    }
}

TEST_CASE("utf8DecodeRuneInString")
{
    struct test {
        std::string s;
        char32_t wantRune = 0;
        int wantSize = 0;
    };
    std::vector<test> tests = {
        {"", 0xFFFD, 0},
        {"a", 0x0061, 1},
        {"ab", 0x0061, 1},
        {"\x7f", 0x007F, 1},
        {"\xc2\x80", 0x0080, 2},
        {"é", 0x00E9, 2},
        {"\xdf\xbf", 0x07FF, 2},
        {"\xe0\xa0\x80", 0x0800, 3},
        {"日", 0x65E5, 3},
        {"\xed\x9f\xbf", 0xD7FF, 3},
        {"\xee\x80\x80", 0xE000, 3},
        {"\xef\xbf\xbf", 0xFFFF, 3},
        {"\xf0\x90\x80\x80", 0x10000, 4},
        {"😀", 0x1F600, 4},
        {"\xf4\x8f\xbf\xbf", 0x10FFFF, 4},
        {"\xef\xbf\xbd", 0xFFFD, 3},
        {"\x80", 0xFFFD, 1},
        {"\xbf", 0xFFFD, 1},
        {"\x80\x80", 0xFFFD, 1},
        {"\xc3", 0xFFFD, 1},
        {"\xc3" "a", 0xFFFD, 1},
        {"\xc3\xc3", 0xFFFD, 1},
        {"\xe6\x97", 0xFFFD, 1},
        {"\xe6\x97" "a", 0xFFFD, 1},
        {"\xe6" "a\xa5", 0xFFFD, 1},
        {"\xf0\x9f\x98", 0xFFFD, 1},
        {"\xf0\x9f\x98" "a", 0xFFFD, 1},
        {"\xf0\x9f" "a\x80", 0xFFFD, 1},
        {"\xf0" "a\x98\x80", 0xFFFD, 1},
        {"\xc0\x80", 0xFFFD, 1},
        {"\xc1\xbf", 0xFFFD, 1},
        {"\xe0\x80\x80", 0xFFFD, 1},
        {"\xe0\x9f\xbf", 0xFFFD, 1},
        {"\xf0\x80\x80\x80", 0xFFFD, 1},
        {"\xf0\x8f\xbf\xbf", 0xFFFD, 1},
        {"\xed\xa0\x80", 0xFFFD, 1},
        {"\xed\xbf\xbf", 0xFFFD, 1},
        {"\xf4\x90\x80\x80", 0xFFFD, 1},
        {"\xf5\x80\x80\x80", 0xFFFD, 1},
        {"\xf8\x88\x80\x80\x80", 0xFFFD, 1},
        {"\xfe", 0xFFFD, 1},
        {"\xff", 0xFFFD, 1},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        auto [ch, size] = utf8DecodeRuneInString(tt.s, 0);
        CHECK(uint32_t(ch) == uint32_t(tt.wantRune));
        CHECK(size == tt.wantSize);
    }
}

TEST_CASE("utf8DecodeRuneInString offset")
{
    struct test {
        int offset = 0;
        char32_t wantRune = 0;
        int wantSize = 0;
    };
    std::string s = "é日a";
    std::vector<test> tests = {
        {0, 0x00E9, 2},
        {1, 0xFFFD, 1},
        {2, 0x65E5, 3},
        {3, 0xFFFD, 1},
        {5, 0x0061, 1},
        {6, 0xFFFD, 0},
        {7, 0xFFFD, 0},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.offset);
        auto [ch, size] = utf8DecodeRuneInString(s, tt.offset);
        CHECK(uint32_t(ch) == uint32_t(tt.wantRune));
        CHECK(size == tt.wantSize);
    }
}

TEST_CASE("utf8RuneCountInString")
{
    struct test {
        std::string s;
        int want = 0;
    };
    std::vector<test> tests = {
        {"", 0},
        {"abc", 3},
        {"giveitém_std", 12},
        {"日本語", 3},
        {"😀", 1},
        {"\xef\xbf\xbd", 1},
        {"\xff\xfe", 2},
        {"\xe6\x97", 2},
        {"\xe6\x97" "a", 3},
        {"\xed\xa0\x80", 3},
        {"a\xc3", 2},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CHECK(utf8RuneCountInString(tt.s) == tt.want);
    }
}

TEST_CASE("utf8AppendRune and stringFromRune")
{
    struct test {
        char32_t r = 0;
        std::string want;
    };
    std::vector<test> tests = {
        {0x0041, "\x41"},
        {0x007F, "\x7f"},
        {0x0080, "\xc2\x80"},
        {0x00E9, "\xc3\xa9"},
        {0x07FF, "\xdf\xbf"},
        {0x0800, "\xe0\xa0\x80"},
        {0xD7FF, "\xed\x9f\xbf"},
        {0xD800, "\xef\xbf\xbd"},
        {0xDFFF, "\xef\xbf\xbd"},
        {0xE000, "\xee\x80\x80"},
        {0xFFFD, "\xef\xbf\xbd"},
        {0xFFFF, "\xef\xbf\xbf"},
        {0x10000, "\xf0\x90\x80\x80"},
        {0x1F600, "\xf0\x9f\x98\x80"},
        {0x10FFFF, "\xf4\x8f\xbf\xbf"},
        {0x110000, "\xef\xbf\xbd"},
        {0x7FFFFFFF, "\xef\xbf\xbd"},
        {0xFFFFFFFF, "\xef\xbf\xbd"},
    };
    for (const test& tt : tests) {
        CAPTURE(uint32_t(tt.r));
        CHECK(stringFromRune(tt.r) == tt.want);
        std::string sb = "abc";
        utf8AppendRune(sb, tt.r);
        CHECK(sb == "abc" + tt.want);
    }
}

TEST_CASE("unicodeIsLetter, unicodeIsDigit and unicodeIsSpace")
{
    struct test {
        char32_t r = 0;
        bool wantLetter = false;
        bool wantDigit = false;
        bool wantSpace = false;
    };
    std::vector<test> tests = {
        {0x0000, false, false, false},
        {0x0009, false, false, true},
        {0x000A, false, false, true},
        {0x000B, false, false, true},
        {0x000C, false, false, true},
        {0x000D, false, false, true},
        {0x000E, false, false, false},
        {0x001F, false, false, false},
        {0x0020, false, false, true},
        {0x0030, false, true, false},
        {0x0039, false, true, false},
        {0x002F, false, false, false},
        {0x003A, false, false, false},
        {0x0040, false, false, false},
        {0x0041, true, false, false},
        {0x005A, true, false, false},
        {0x005B, false, false, false},
        {0x005F, false, false, false},
        {0x0060, false, false, false},
        {0x0061, true, false, false},
        {0x007A, true, false, false},
        {0x007B, false, false, false},
        {0x007F, false, false, false},
        {0x0085, false, false, true},
        {0x00A0, false, false, true},
        {0x00AA, true, false, false},
        {0x00B2, false, false, false},
        {0x00B5, true, false, false},
        {0x00BA, true, false, false},
        {0x00D7, false, false, false},
        {0x00E9, true, false, false},
        {0x00F7, false, false, false},
        {0x00FF, true, false, false},
        {0x0100, true, false, false},
        {0x02C5, false, false, false},
        {0x02C6, true, false, false},
        {0x02BC, true, false, false},
        {0x0300, false, false, false},
        {0x0660, false, true, false},
        {0x0669, false, true, false},
        {0x066A, false, false, false},
        {0x0967, false, true, false},
        {0x1680, false, false, true},
        {0x180E, false, false, false},
        {0x2000, false, false, true},
        {0x200A, false, false, true},
        {0x200B, false, false, false},
        {0x2028, false, false, true},
        {0x2029, false, false, true},
        {0x202F, false, false, true},
        {0x205F, false, false, true},
        {0x2060, false, false, false},
        {0x2160, false, false, false},
        {0x3000, false, false, true},
        {0x3042, true, false, false},
        {0x4E00, true, false, false},
        {0x9FFC, true, false, false},
        {0x9FFD, false, false, false},
        {0xD7A3, true, false, false},
        {0xD800, false, false, false},
        {0xDFFF, false, false, false},
        {0xFEFF, false, false, false},
        {0xFF10, false, true, false},
        {0xFF21, true, false, false},
        {0xFFFD, false, false, false},
        {0xFFFF, false, false, false},
        {0x10000, true, false, false},
        {0x104A0, false, true, false},
        {0x1D7FF, false, true, false},
        {0x1F600, false, false, false},
        {0x1FBF9, false, true, false},
        {0x2A6DD, true, false, false},
        {0x3134A, true, false, false},
        {0x10FFFF, false, false, false},
        {0x110000, false, false, false},
        {0x7FFFFFFF, false, false, false},
        {0xFFFFFFFF, false, false, false},
    };
    for (const test& tt : tests) {
        CAPTURE(uint32_t(tt.r));
        CHECK(unicodeIsLetter(tt.r) == tt.wantLetter);
        CHECK(unicodeIsDigit(tt.r) == tt.wantDigit);
        CHECK(unicodeIsSpace(tt.r) == tt.wantSpace);
    }
}

// These fail if unicode_tables.cpp is generated from a newer Unicode version.
TEST_CASE("unicode tables are Unicode 13")
{
    CHECK(!unicodeIsLetter(0x0870));   // A letter since Unicode 14
    CHECK(!unicodeIsLetter(0x31350));  // A letter since Unicode 15
    CHECK(!unicodeIsDigit(0x16AC0));   // A digit since Unicode 14
    CHECK(!unicodeIsDigit(0x11F50));   // A digit since Unicode 15
}

TEST_CASE("strconvParseInt")
{
    constexpr int64_t minInt64 = std::numeric_limits<int64_t>::min();
    constexpr int64_t maxInt64 = std::numeric_limits<int64_t>::max();
    struct test {
        std::string s;
        int64_t want = 0;
        std::string wantErr;
    };
    std::vector<test> tests = {
        {"0", 0, ""},
        {"00", 0, ""},
        {"5", 5, ""},
        {"-5", -5, ""},
        {"+5", 5, ""},
        {"-0", 0, ""},
        {"123", 123, ""},
        {"0435", 285, ""},
        {"-0435", -285, ""},
        {"09", 0, "strconv.ParseInt: parsing \"09\": invalid syntax"},
        {"08", 0, "strconv.ParseInt: parsing \"08\": invalid syntax"},
        {"0x1F", 31, ""},
        {"0X1f", 31, ""},
        {"-0xff", -255, ""},
        {"0b101", 5, ""},
        {"0B11", 3, ""},
        {"0b2", 0, "strconv.ParseInt: parsing \"0b2\": invalid syntax"},
        {"0o17", 15, ""},
        {"0O17", 15, ""},
        {"0o8", 0, "strconv.ParseInt: parsing \"0o8\": invalid syntax"},
        {"", 0, "strconv.ParseInt: parsing \"\": invalid syntax"},
        {"+", 0, "strconv.ParseInt: parsing \"+\": invalid syntax"},
        {"-", 0, "strconv.ParseInt: parsing \"-\": invalid syntax"},
        {"--1", 0, "strconv.ParseInt: parsing \"--1\": invalid syntax"},
        {"+-1", 0, "strconv.ParseInt: parsing \"+-1\": invalid syntax"},
        {"0x", 0, "strconv.ParseInt: parsing \"0x\": invalid syntax"},
        {"0X", 0, "strconv.ParseInt: parsing \"0X\": invalid syntax"},
        {"0b", 0, "strconv.ParseInt: parsing \"0b\": invalid syntax"},
        {"0o", 0, "strconv.ParseInt: parsing \"0o\": invalid syntax"},
        {"-0x", 0, "strconv.ParseInt: parsing \"-0x\": invalid syntax"},
        {"0xg", 0, "strconv.ParseInt: parsing \"0xg\": invalid syntax"},
        {"1a", 0, "strconv.ParseInt: parsing \"1a\": invalid syntax"},
        {"a", 0, "strconv.ParseInt: parsing \"a\": invalid syntax"},
        {" 1", 0, "strconv.ParseInt: parsing \" 1\": invalid syntax"},
        {"1 ", 0, "strconv.ParseInt: parsing \"1 \": invalid syntax"},
        {"1.5", 0, "strconv.ParseInt: parsing \"1.5\": invalid syntax"},
        {"1e3", 0, "strconv.ParseInt: parsing \"1e3\": invalid syntax"},
        {"1_000", 1000, ""},
        {"0x_1F", 31, ""},
        {"0_7", 7, ""},
        {"0b_1", 1, ""},
        {"0o_7", 7, ""},
        {"-1_0", -10, ""},
        {"_1", 0, "strconv.ParseInt: parsing \"_1\": invalid syntax"},
        {"1_", 0, "strconv.ParseInt: parsing \"1_\": invalid syntax"},
        {"1__0", 0, "strconv.ParseInt: parsing \"1__0\": invalid syntax"},
        {"0_x1", 0, "strconv.ParseInt: parsing \"0_x1\": invalid syntax"},
        {"0x1_", 0, "strconv.ParseInt: parsing \"0x1_\": invalid syntax"},
        {"0x__1", 0, "strconv.ParseInt: parsing \"0x__1\": invalid syntax"},
        {"0x_", 0, "strconv.ParseInt: parsing \"0x_\": invalid syntax"},
        {"_", 0, "strconv.ParseInt: parsing \"_\": invalid syntax"},
        {"0_", 0, "strconv.ParseInt: parsing \"0_\": invalid syntax"},
        {"-_1", 0, "strconv.ParseInt: parsing \"-_1\": invalid syntax"},
        {"0_9", 0, "strconv.ParseInt: parsing \"0_9\": invalid syntax"},
        {"0x1_G", 0, "strconv.ParseInt: parsing \"0x1_G\": invalid syntax"},
        {"9223372036854775807", maxInt64, ""},
        {"9223372036854775808", maxInt64, "strconv.ParseInt: parsing \"9223372036854775808\": value out of range"},
        {"-9223372036854775807", -9223372036854775807, ""},
        {"-9223372036854775808", minInt64, ""},
        {"-9223372036854775809", minInt64, "strconv.ParseInt: parsing \"-9223372036854775809\": value out of range"},
        {"18446744073709551615", maxInt64, "strconv.ParseInt: parsing \"18446744073709551615\": value out of range"},
        {"18446744073709551616", maxInt64, "strconv.ParseInt: parsing \"18446744073709551616\": value out of range"},
        {"-18446744073709551616", minInt64, "strconv.ParseInt: parsing \"-18446744073709551616\": value out of range"},
        {"99999999999999999999999999", maxInt64, "strconv.ParseInt: parsing \"99999999999999999999999999\": value out of range"},
        {"-99999999999999999999999999", minInt64, "strconv.ParseInt: parsing \"-99999999999999999999999999\": value out of range"},
        {"0x7fffffffffffffff", maxInt64, ""},
        {"0x8000000000000000", maxInt64, "strconv.ParseInt: parsing \"0x8000000000000000\": value out of range"},
        {"-0x8000000000000000", minInt64, ""},
        {"0xffffffffffffffff", maxInt64, "strconv.ParseInt: parsing \"0xffffffffffffffff\": value out of range"},
        {"0x10000000000000000", maxInt64, "strconv.ParseInt: parsing \"0x10000000000000000\": value out of range"},
        {"0777777777777777777777", maxInt64, ""},
        {"01000000000000000000000", maxInt64, "strconv.ParseInt: parsing \"01000000000000000000000\": value out of range"},
        {"99999999999999999999x", maxInt64, "strconv.ParseInt: parsing \"99999999999999999999x\": value out of range"},
        {"9223372036854775808x", 0, "strconv.ParseInt: parsing \"9223372036854775808x\": invalid syntax"},
        {"99999999999999999999_", maxInt64, "strconv.ParseInt: parsing \"99999999999999999999_\": value out of range"},
        {"1_8446744073709551615_", 0, "strconv.ParseInt: parsing \"1_8446744073709551615_\": invalid syntax"},
        {"٣", 0, "strconv.ParseInt: parsing \"٣\": invalid syntax"},
        {"1٣", 0, "strconv.ParseInt: parsing \"1٣\": invalid syntax"},
        {"é", 0, "strconv.ParseInt: parsing \"é\": invalid syntax"},
        {"\xef\xbf\xbd", 0, "strconv.ParseInt: parsing \"\xef\xbf\xbd\": invalid syntax"},
        {"1\xff", 0, "strconv.ParseInt: parsing \"1\\xff\": invalid syntax"},
        {"\xe6\x97", 0, "strconv.ParseInt: parsing \"\\xe6\\x97\": invalid syntax"},
        {"\"", 0, "strconv.ParseInt: parsing \"\\\"\": invalid syntax"},
        {"\\", 0, "strconv.ParseInt: parsing \"\\\\\": invalid syntax"},
        {"\x07\x08\x0c\n\r\t\x0b", 0, "strconv.ParseInt: parsing \"\\a\\b\\f\\n\\r\\t\\v\": invalid syntax"},
        {"\x01\x1f\x7f", 0, "strconv.ParseInt: parsing \"\\x01\\x1f\\x7f\": invalid syntax"},
        {"a'b~", 0, "strconv.ParseInt: parsing \"a'b~\": invalid syntax"},
        {std::string("\x00", 1), 0, "strconv.ParseInt: parsing \"\\x00\": invalid syntax"},
        {std::string("1\x00", 2), 0, "strconv.ParseInt: parsing \"1\\x00\": invalid syntax"},
        {std::string("\x00" "1", 2), 0, "strconv.ParseInt: parsing \"\\x001\": invalid syntax"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        auto [num, err] = strconvParseInt(tt.s);
        CHECK(num == tt.want);
        CHECK(err == tt.wantErr);
    }
}

TEST_CASE("osPathError")
{
    struct test {
        int err = 0;
        std::string want;
    };
    std::vector<test> tests = {
        {ENOENT, "open x.pory: no such file or directory"},
        {EACCES, "open x.pory: permission denied"},
        {EISDIR, "open x.pory: is a directory"},
        {ENOTDIR, "open x.pory: not a directory"},
        {EINVAL, "open x.pory: invalid argument"},
        {ENOSPC, "open x.pory: no space left on device"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.want);
        errno = tt.err;
        CHECK(osPathError("open", "x.pory") == tt.want);
    }
}

// On Windows, Go's own error text is different.
TEST_CASE("ioutilReadFile and ioutilReadAll")
{
    auto [bytes, err] = ioutilReadFile("tests/main.cpp");
    CHECK(bytes == "#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN\n#include \"doctest.h\"\n");
    CHECK(err == "");
    std::tie(bytes, err) = ioutilReadFile("tests/missing.txt");
    CHECK(bytes == "");
    CHECK(err == "open tests/missing.txt: no such file or directory");
    std::tie(bytes, err) = ioutilReadFile("tests");
    CHECK(bytes == "");
#ifndef _WIN32
    CHECK(err == "read tests: is a directory");
#else
    CHECK(err != "");
#endif
}

TEST_CASE("bufioScanLines")
{
    struct test {
        std::string s;
        std::vector<std::string> want;
    };
    std::vector<test> tests = {
        {"", {}},
        {"a", {"a"}},
        {"a\n", {"a"}},
        {"\n", {""}},
        {"\n\n", {"", ""}},
        {"a\n\nb", {"a", "", "b"}},
        {"a\r\nb\r\n", {"a", "b"}},
        {"a\r\r\nb\r", {"a\r", "b"}},
        {"a\n\r", {"a", ""}},
        {"a\rb\n\rc", {"a\rb", "\rc"}},
        {"\xff\n\xe2\x80\xa8", {"\xff", "\xe2\x80\xa8"}},
        {std::string("a\x00\n\x00", 4), {std::string("a\x00", 2), std::string("\x00", 1)}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CHECK(bufioScanLines(tt.s) == tt.want);
    }

    std::string longest(65535, 'x');
    CHECK(bufioScanLines("a\n" + longest) == std::vector<std::string>{"a", longest});
    CHECK(bufioScanLines("a\n" + longest + "\nb") == std::vector<std::string>{"a", longest, "b"});
    CHECK(bufioScanLines("a\n" + longest + "x") == std::vector<std::string>{"a"});
    CHECK(bufioScanLines("a\n" + longest + "x\nb") == std::vector<std::string>{"a"});
    CHECK(bufioScanLines("a\n" + longest + "\r\nb") == std::vector<std::string>{"a"});
}

TEST_CASE("urlQueryUnescape")
{
    struct test {
        std::string s;
        std::string want;
    };
    std::vector<test> tests = {
        {"", ""},
        {"abc", "abc"},
        {"file:///c%3A/a%20b.pory", "file:///c:/a b.pory"},
        {"a+b", "a b"},
        {"a%2Bb", "a+b"},
        {"%2b", "+"},
        {"%C3%A9", "é"},
        {"é", "é"},
        {"a%", ""},
        {"a%2", ""},
        {"%zz", ""},
        {"%2g", ""},
        {"%G2", ""},
        {"a%2525", "a%25"},
        {"a%25", "a%"},
        {"%%25", ""},
        {"%fF%0a", "\xff\n"},
        {"%00x", std::string("\x00x", 2)},
        {"a#b?c&d;e=f", "a#b?c&d;e=f"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CHECK(urlQueryUnescape(tt.s) == tt.want);
    }
}

TEST_CASE("flagFlagSet Parse")
{
    struct test {
        std::vector<std::string> arguments;
        bool wantB = false;
        bool wantOn = false;
        int wantN = 0;
        std::string wantText;
        std::string wantMany;
        std::string wantErr;
    };
    // In Go, -n keeps a value that needs 64 bits.
    std::vector<test> tests = {
        {{}, false, true, 3, "say \"hi\"", "", ""},
        {{"-"}, false, true, 3, "say \"hi\"", "", ""},
        {{"--"}, false, true, 3, "say \"hi\"", "", ""},
        {{"x", "-b"}, false, true, 3, "say \"hi\"", "", ""},
        {{"-b"}, true, true, 3, "say \"hi\"", "", ""},
        {{"--b"}, true, true, 3, "say \"hi\"", "", ""},
        {{"-b", "x", "-n", "1"}, true, true, 3, "say \"hi\"", "", ""},
        {{"-b", "--", "-n", "1"}, true, true, 3, "say \"hi\"", "", ""},
        {{"-b", "-", "-n", "1"}, true, true, 3, "say \"hi\"", "", ""},
        {{""}, false, true, 3, "say \"hi\"", "", ""},
        {{"-on=false"}, false, false, 3, "say \"hi\"", "", ""},
        {{"-on=0"}, false, false, 3, "say \"hi\"", "", ""},
        {{"-on=f"}, false, false, 3, "say \"hi\"", "", ""},
        {{"-on=F"}, false, false, 3, "say \"hi\"", "", ""},
        {{"-on=FALSE"}, false, false, 3, "say \"hi\"", "", ""},
        {{"-on=False"}, false, false, 3, "say \"hi\"", "", ""},
        {{"-b=1"}, true, true, 3, "say \"hi\"", "", ""},
        {{"-b=t"}, true, true, 3, "say \"hi\"", "", ""},
        {{"-b=T"}, true, true, 3, "say \"hi\"", "", ""},
        {{"-b=TRUE"}, true, true, 3, "say \"hi\"", "", ""},
        {{"-b=True"}, true, true, 3, "say \"hi\"", "", ""},
        {{"-b=true"}, true, true, 3, "say \"hi\"", "", ""},
        {{"-on", "false", "-b"}, false, true, 3, "say \"hi\"", "", ""},
        {{"-on=false", "-on"}, false, true, 3, "say \"hi\"", "", ""},
        {{"-b="}, false, true, 3, "say \"hi\"", "", "invalid boolean value \"\" for -b: parse error"},
        {{"-b=yes"}, false, true, 3, "say \"hi\"", "", "invalid boolean value \"yes\" for -b: parse error"},
        {{"-b=tRUE"}, false, true, 3, "say \"hi\"", "", "invalid boolean value \"tRUE\" for -b: parse error"},
        {{"-b=a\"b\\\x01\xff"}, false, true, 3, "say \"hi\"", "", "invalid boolean value \"a\\\"b\\\\\\x01\\xff\" for -b: parse error"},
        {{"-n", "5"}, false, true, 5, "say \"hi\"", "", ""},
        {{"-n=5"}, false, true, 5, "say \"hi\"", "", ""},
        {{"--n=-0x10"}, false, true, -16, "say \"hi\"", "", ""},
        {{"-n", "-5"}, false, true, -5, "say \"hi\"", "", ""},
        {{"-n=0b101"}, false, true, 5, "say \"hi\"", "", ""},
        {{"-n=0o17"}, false, true, 15, "say \"hi\"", "", ""},
        {{"-n=017"}, false, true, 15, "say \"hi\"", "", ""},
        {{"-n=1_000"}, false, true, 1000, "say \"hi\"", "", ""},
        {{"-n=+7"}, false, true, 7, "say \"hi\"", "", ""},
        {{"-n=2147483647"}, false, true, 2147483647, "say \"hi\"", "", ""},
        {{"-n=2147483648"}, false, true, 2147483647, "say \"hi\"", "", ""},
        {{"-n=-9223372036854775808"}, false, true, std::numeric_limits<int>::min(), "say \"hi\"", "", ""},
        {{"-n=9223372036854775808"}, false, true, 2147483647, "say \"hi\"", "", "invalid value \"9223372036854775808\" for flag -n: value out of range"},
        {{"-n=-99999999999999999999"}, false, true, std::numeric_limits<int>::min(), "say \"hi\"", "", "invalid value \"-99999999999999999999\" for flag -n: value out of range"},
        {{"-n="}, false, true, 0, "say \"hi\"", "", "invalid value \"\" for flag -n: parse error"},
        {{"-n", ""}, false, true, 0, "say \"hi\"", "", "invalid value \"\" for flag -n: parse error"},
        {{"-n=abc"}, false, true, 0, "say \"hi\"", "", "invalid value \"abc\" for flag -n: parse error"},
        {{"-n=09"}, false, true, 0, "say \"hi\"", "", "invalid value \"09\" for flag -n: parse error"},
        {{"-n= 1"}, false, true, 0, "say \"hi\"", "", "invalid value \" 1\" for flag -n: parse error"},
        {{"-n=1.5"}, false, true, 0, "say \"hi\"", "", "invalid value \"1.5\" for flag -n: parse error"},
        {{"-n=1__0"}, false, true, 0, "say \"hi\"", "", "invalid value \"1__0\" for flag -n: parse error"},
        {{"-n"}, false, true, 3, "say \"hi\"", "", "flag needs an argument: -n"},
        {{"-b", "-n"}, true, true, 3, "say \"hi\"", "", "flag needs an argument: -n"},
        {{"-n=5", "-n=6"}, false, true, 6, "say \"hi\"", "", ""},
        {{"-n=5", "-n=x"}, false, true, 0, "say \"hi\"", "", "invalid value \"x\" for flag -n: parse error"},
        {{"-text="}, false, true, 3, "", "", ""},
        {{"-text", ""}, false, true, 3, "", "", ""},
        {{"-text", "-b"}, false, true, 3, "-b", "", ""},
        {{"-text", "--"}, false, true, 3, "--", "", ""},
        {{"-text=a=b"}, false, true, 3, "a=b", "", ""},
        {{"-text==a"}, false, true, 3, "=a", "", ""},
        {{"-text"}, false, true, 3, "say \"hi\"", "", "flag needs an argument: -text"},
        {{"-m", "a", "-m=b"}, false, true, 3, "say \"hi\"", "a;b;", ""},
        {{"-m=bad"}, false, true, 3, "say \"hi\"", "", "invalid value \"bad\" for flag -m: bad value"},
        {{"-m"}, false, true, 3, "say \"hi\"", "", "flag needs an argument: -m"},
        {{"-=x"}, false, true, 3, "say \"hi\"", "", "bad flag syntax: -=x"},
        {{"---b"}, false, true, 3, "say \"hi\"", "", "bad flag syntax: ---b"},
        {{"--=x"}, false, true, 3, "say \"hi\"", "", "bad flag syntax: --=x"},
        {{"---"}, false, true, 3, "say \"hi\"", "", "bad flag syntax: ---"},
        {{"-z"}, false, true, 3, "say \"hi\"", "", "flag provided but not defined: -z"},
        {{"--z=1"}, false, true, 3, "say \"hi\"", "", "flag provided but not defined: -z"},
        {{"-B"}, false, true, 3, "say \"hi\"", "", "flag provided but not defined: -B"},
        {{"-bb"}, false, true, 3, "say \"hi\"", "", "flag provided but not defined: -bb"},
        {{"-b n"}, false, true, 3, "say \"hi\"", "", "flag provided but not defined: -b n"},
        {{"-help"}, false, true, 3, "say \"hi\"", "", "flag: help requested"},
        {{"--help"}, false, true, 3, "say \"hi\"", "", "flag: help requested"},
        {{"-help=x"}, false, true, 3, "say \"hi\"", "", "flag: help requested"},
        {{"-h"}, false, true, 3, "say \"hi\"", "", "flag: help requested"},
        {{"-h=1"}, false, true, 3, "say \"hi\"", "", "flag: help requested"},
        {{"-b", "--help", "-z"}, true, true, 3, "say \"hi\"", "", "flag: help requested"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.arguments);
        flagFlagSet flag("prog");
        std::shared_ptr<bool> b = flag.Bool("b", false, "a bool");
        std::shared_ptr<bool> on = flag.Bool("on", true, "on by default");
        std::shared_ptr<int> n = flag.Int("n", 3, "a number");
        std::shared_ptr<std::string> text = flag.String("text", "say \"hi\"", "some text");
        std::string many;
        flag.Func("m", "many", [&](const std::string& value) {
            if (value == "bad") {
                return "bad value";
            }
            many += value + ";";
            return "";
        });
        CHECK(flag.Parse(tt.arguments) == tt.wantErr);
        CHECK(*b == tt.wantB);
        CHECK(*on == tt.wantOn);
        CHECK(*n == tt.wantN);
        CHECK(*text == tt.wantText);
        CHECK(many == tt.wantMany);
    }
}

TEST_CASE("flagFlagSet Usage")
{
    flagFlagSet flag("prog");
    flag.String("text", "say \"hi\"", "some text");
    flag.String("e", "", "empty text");
    flag.Bool("b", false, "a bool");
    flag.Bool("on", true, "on by default");
    flag.Bool("t", true, "true by default");
    flag.Bool("off", false, "off by default");
    flag.Int("n", 3, "a number");
    flag.Int("zero", 0, "zero");
    flag.Int("neg", -1, "negative");
    flag.Func("m", "many", [](const std::string& value) { return ""; });
    std::string want =
        "Usage of prog:\n"
        "  -b\ta bool\n"
        "  -e string\n"
        "    \tempty text\n"
        "  -m value\n"
        "    \tmany\n"
        "  -n int\n"
        "    \ta number (default 3)\n"
        "  -neg int\n"
        "    \tnegative (default -1)\n"
        "  -off\n"
        "    \toff by default\n"
        "  -on\n"
        "    \ton by default (default true)\n"
        "  -t\ttrue by default (default true)\n"
        "  -text string\n"
        "    \tsome text (default \"say \\\"hi\\\"\")\n"
        "  -zero int\n"
        "    \tzero\n";
    CHECK(flag.Usage() == want);
}

// libc++ also matches ^ at the end of the previous match, and misses $ and \b in
// an empty string at the end of the text, so no row here depends on those.
TEST_CASE("regexpFindAllStringSubmatchIndex")
{
    struct test {
        std::string pattern;
        std::string s;
        std::vector<std::vector<int>> want;
    };
    std::vector<test> tests = {
        {"a", "", {}},
        {"a", "b", {}},
        {"a*", "", {{0, 0}}},
        {"a*", "baaac", {{0, 0}, {1, 4}, {5, 5}}},
        {"x*", "aé♂", {{0, 0}, {1, 1}, {3, 3}, {6, 6}}},
        {"x*", "a\xff" "b", {{0, 0}, {1, 1}, {2, 2}, {3, 3}}},
        {"(?:é)?", "aéé", {{0, 0}, {1, 3}, {3, 5}}},
        {R"(\b)", "a é bc.", {{0, 0}, {1, 1}, {5, 5}, {7, 7}}},
        {"^a", "aba", {{0, 1}}},
        {"a|ab", "abab", {{0, 1}, {2, 3}}},
        {"(a)?b", "abb", {{0, 2, 0, 1}, {2, 3, -1, -1}}},
        {"(a+)(b*)", "aabab", {{0, 3, 0, 2, 2, 3}, {3, 5, 3, 4, 4, 5}}},
        {"(a)|(é)", "éa", {{0, 2, -1, -1, 0, 2}, {2, 3, 2, 3, -1, -1}}},
        {R"(\\h(\d+))", R"(x\h30y\h5\h)", {{1, 5, 3, 5}, {6, 9, 8, 9}}},
        {R"(\{[^}]*\})", "{A é}{}{B", {{0, 6}, {6, 8}}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.pattern);
        CAPTURE(tt.s);
        CHECK(regexpFindAllStringSubmatchIndex(std::regex(tt.pattern), tt.s) == tt.want);
    }
}

TEST_CASE("regexpExpandString")
{
    // The match of (a+)(x)?(é)
    std::string src = "_aaé_";
    std::vector<int> match = {1, 5, 1, 3, -1, -1, 3, 5};
    struct test {
        std::string tmpl;
        std::string want;
    };
    std::vector<test> tests = {
        {"", ""},
        {"no groups", "no groups"},
        {"$0", "aaé"},
        {"$1", "aa"},
        {"${1}", "aa"},
        {"$1$3", "aaé"},
        {"<${3}>", "<é>"},
        {"$2", ""},
        {"$4", ""},
        {"$10", ""},
        {"$$", "$"},
        {"$$1", "$1"},
        {"$1x", ""},
        {"${1}x", "aax"},
        {"$1_", ""},
        {"$1é", ""},
        {"$1٣", ""},
        {"$1-", "aa-"},
        {"$x", ""},
        {"${x}", ""},
        {"$é", ""},
        {"$01", ""},
        {"$", "$"},
        {"a$", "a$"},
        {"$1$", "aa$"},
        {"a$$", "a$"},
        {"$-", "$-"},
        {"$ 1", "$ 1"},
        {"${", "${"},
        {"${}", "${}"},
        {"${1", "${1"},
        {"${1-}", "${1-}"},
        {"$999999999", ""},
        {"$2147483648", ""},
        {"$99999999999999999999", ""},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.tmpl);
        CHECK(regexpExpandString(tt.tmpl, src, match) == tt.want);
    }

    // The match of (a)(b)(c)(d)(e)(f)(g)(h)(i)(j)(k)(é)
    src = "abcdefghijké";
    match = {0, 13, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 13};
    CHECK(regexpExpandString("$9", src, match) == "i");
    CHECK(regexpExpandString("$10", src, match) == "j");
    CHECK(regexpExpandString("${12}", src, match) == "é");
    CHECK(regexpExpandString("$13", src, match) == "");
    CHECK(regexpExpandString("$09", src, match) == "");
}

TEST_CASE("regexpIsWord, regexpSkipWord and regexpSkipSpace")
{
    std::string word;
    std::string space;
    for (int i = 0; i < 256; i++) {
        std::string c(1, char(i));
        CHECK(regexpIsWord(c[0]) == (i < 0x80 && (unicodeIsLetter(i) || unicodeIsDigit(i) || i == '_')));
        int index = 0;
        regexpSkipWord(c, index);
        if (index == 1) {
            word += c;
        }
        index = 0;
        regexpSkipSpace(c, index);
        if (index == 1) {
            space += c;
        }
    }
    CHECK(word == "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz");
    CHECK(space == "\t\n\f\r ");

    int index = 1;
    regexpSkipWord(" ab_9 c", index);
    CHECK(index == 5);
    regexpSkipSpace(" ab_9 \r\nc", index);
    CHECK(index == 8);
    index = 3;
    regexpSkipWord("abc", index);
    CHECK(index == 3);
    regexpSkipSpace("abc", index);
    CHECK(index == 3);
}

TEST_CASE("jsonField")
{
    json11::Json json = json11::Json::object{
        {"numLines", 1}, {"NUMLINES", 2}, {"MaxLineLength", 3}, {"null", nullptr}, {"é", 4}, {"a@", 5}, {"AZ", 6}, {"a[", 7}};
    CHECK(jsonField(json, "numLines").int_value() == 1);
    CHECK(jsonField(json, "maxLineLength").int_value() == 3);
    CHECK(jsonField(json, "é").int_value() == 4);
    CHECK(jsonField(json, "null").is_null());
    CHECK(jsonField(json, "missing").is_null());
    CHECK(jsonField(json, "maxLineLengt").is_null());
    CHECK(jsonField(json, "maxLineLengthX").is_null());
    CHECK(jsonField(json, "É").is_null());
    CHECK(jsonField(json, "a`").is_null());
    CHECK(jsonField(json, "az").int_value() == 6);
    CHECK(jsonField(json, "a{").is_null());
    CHECK(jsonField(json11::Json("text"), "numLines").is_null());
    CHECK(jsonField(json11::Json(), "numLines").is_null());
    // With no exact match, the first key in byte order is used.
    CHECK(jsonField(json, "numlines").int_value() == 2);
}

TEST_CASE("jsonCheckType")
{
    std::string err;
    jsonCheckType(json11::Json("text"), json11::Json::STRING, "name", err);
    CHECK(err == "");
    jsonCheckType(json11::Json(), json11::Json::STRING, "name", err);
    CHECK(err == "");
    jsonCheckType(json11::Json(5), json11::Json::STRING, "name", err);
    CHECK(err == "invalid JSON value for 'name': expected a string");
    err = "";
    jsonCheckType(json11::Json(5), json11::Json::BOOL, "name", err);
    CHECK(err == "invalid JSON value for 'name': expected a boolean");
    err = "";
    jsonCheckType(json11::Json(5), json11::Json::ARRAY, "name", err);
    CHECK(err == "invalid JSON value for 'name': expected an array");
    err = "";
    jsonCheckType(json11::Json(5), json11::Json::OBJECT, "name", err);
    CHECK(err == "invalid JSON value for 'name': expected an object");
    // The first error is kept.
    jsonCheckType(json11::Json(5), json11::Json::STRING, "other", err);
    CHECK(err == "invalid JSON value for 'name': expected an object");
}

TEST_CASE("jsonInt")
{
    struct test {
        json11::Json json;
        int want = 0;
        std::string wantErr;
    };
    std::vector<test> tests = {
        {5, 5, ""},
        {-5, -5, ""},
        {nullptr, 0, ""},
        {2147483647.0, 2147483647, ""},
        {-2147483648.0, std::numeric_limits<int>::min(), ""},
        {2147483648.0, 0, "invalid JSON value for 'name': expected an integer"},
        {-2147483649.0, 0, "invalid JSON value for 'name': expected an integer"},
        {2.9, 0, "invalid JSON value for 'name': expected an integer"},
        {"5", 0, "invalid JSON value for 'name': expected a number"},
        {true, 0, "invalid JSON value for 'name': expected a number"},
    };
    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        std::string err;
        CHECK(jsonInt(tt.json, "name", err) == tt.want);
        CHECK(err == tt.wantErr);
    }
    std::string err = "earlier error";
    CHECK(jsonInt(2.9, "name", err) == 0);
    CHECK(err == "earlier error");
}

TEST_CASE("jsonParse")
{
    struct test {
        std::string data;
        std::string want;
    };
    std::vector<test> tests = {
        {R"("a\u00e9\n\\\"\/é😀")", "aé\n\\\"/é😀"},
        {R"("\ud83d\ude00\uD83D\uDE00")", "😀😀"},
        // Lone surrogates
        {R"("a\ud83d\ud83d\ude00\\ud800b")", "a\uFFFD😀\\ud800b"},
        {R"("\ude00\ud83dx\uD83D\\uDE00")", "\uFFFD\uFFFDx\uFFFD\\uDE00"},
        {R"("\ud83d\u0041")", "\uFFFDA"},
        {R"("\uDBFF\uDFFF\uDC00")", "\U0010FFFF\uFFFD"},
        {R"("\ud800")", "\uFFFD"},
        {R"("\udbff")", "\uFFFD"},
        {R"("\udfff")", "\uFFFD"},
        // Invalid UTF-8
        {"\"\xFF\xE2\x80\xED\xA0\x80é\"", "\uFFFD\uFFFD\uFFFD\uFFFD\uFFFD\uFFFDé"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.data);
        auto [json, err] = jsonParse(tt.data);
        CHECK(err == "");
        CHECK(json.string_value() == tt.want);
    }

    auto [object, objectErr] = jsonParse(R"({"\ud83d": [1, null]})");
    CHECK(objectErr == "");
    CHECK(object["\uFFFD"].array_items().size() == 2);

    for (const std::string& data : std::vector<std::string>{"", "{", "\"", "\"\\", R"("\ud83)", R"("\ud83d\ude0)", R"("\x")", "1 2"}) {
        CAPTURE(data);
        auto [json, err] = jsonParse(data);
        CHECK(err != "");
        CHECK(json.is_null());
    }
}

TEST_CASE("jsonMarshal")
{
    CHECK(jsonMarshal("\xFF" "a\xE2\x80\xED\xA0\x80é\"") == "\"\uFFFDa\uFFFD\uFFFD\uFFFD\uFFFD\uFFFDé\\\"\"");
    CHECK(jsonMarshal(std::string("\0", 1)) == "\"\\u0000\"");
    CHECK(jsonMarshal(json11::Json::object{{"b", 1}, {"a", nullptr}}) == R"({"a": null, "b": 1})");
    // Whole numbers never have a fraction, nor an exponent below 1e17.
    CHECK(jsonMarshal(0) == "0");
    CHECK(jsonMarshal(-2147483648.0) == "-2147483648");
    CHECK(jsonMarshal(1000000.0) == "1000000");
    CHECK(jsonMarshal(9007199254740992.0) == "9007199254740992");
}

TEST_CASE("jsonSetOmitEmpty")
{
    json11::Json::object object;
    jsonSetOmitEmpty(object, "a", 0);
    jsonSetOmitEmpty(object, "b", false);
    jsonSetOmitEmpty(object, "c", "");
    jsonSetOmitEmpty(object, "d", std::vector<std::string>());
    jsonSetOmitEmpty(object, "e", std::map<std::string, int>());
    jsonSetOmitEmpty(object, "f", nullptr);
    CHECK(object.empty());
    jsonSetOmitEmpty(object, "a", -1);
    jsonSetOmitEmpty(object, "b", true);
    jsonSetOmitEmpty(object, "c", " ");
    jsonSetOmitEmpty(object, "d", std::vector<std::string>{""});
    jsonSetOmitEmpty(object, "e", std::map<std::string, int>{{"", 0}});
    CHECK(jsonMarshal(object) == R"({"a": -1, "b": true, "c": " ", "d": [""], "e": {"": 0}})");
}

TEST_CASE("jsonNullable")
{
    std::optional<std::vector<int>> value;
    CHECK(jsonNullable(value).dump() == "null");
    value.emplace();
    CHECK(jsonNullable(value).dump() == "[]");
    value->push_back(0);
    CHECK(jsonNullable(value).dump() == "[0]");
}

TEST_CASE("jsonUnmarshalInt")
{
    struct test {
        json11::Json json;
        int want = 0;
        std::string wantErr;
    };
    std::vector<test> tests = {
        {-5, -5, ""},
        {nullptr, 0, ""},
        {2147483647.0, 2147483647, ""},
        // These fit in Go's int.
        {2147483648.0, 2147483647, ""},
        {-2147483649.0, std::numeric_limits<int>::min(), ""},
        {9223372036854775807.0, 2147483647, ""},
        {-9223372036854775808.0, std::numeric_limits<int>::min(), ""},
        {1e30, 0, "json: cannot unmarshal number 1e+30 into Go value of type int"},
        {2.5, 0, "json: cannot unmarshal number 2.5 into Go value of type int"},
        {-0.5, 0, "json: cannot unmarshal number -0.5 into Go value of type int"},
        {"5", 0, "json: cannot unmarshal string into Go value of type int"},
        {false, 0, "json: cannot unmarshal bool into Go value of type int"},
    };
    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        auto [n, err] = jsonUnmarshalInt(tt.json);
        CHECK(n == tt.want);
        CHECK(err == tt.wantErr);
    }
}

TEST_CASE("jsonUnmarshalUint")
{
    struct test {
        json11::Json json;
        uint64_t want = 0;
        std::string wantErr;
    };
    std::vector<test> tests = {
        {5, 5, ""},
        {nullptr, 0, ""},
        {4294967296.0, 4294967296, ""},
        {18446744073709551615.0, std::numeric_limits<uint64_t>::max(), ""},
        {-1, 0, "json: cannot unmarshal number -1 into Go value of type uint64"},
        {1.5, 0, "json: cannot unmarshal number 1.5 into Go value of type uint64"},
        {1e30, 0, "json: cannot unmarshal number 1e+30 into Go value of type uint64"},
        {"1", 0, "json: cannot unmarshal string into Go value of type uint64"},
    };
    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        auto [n, err] = jsonUnmarshalUint(tt.json);
        CHECK(n == tt.want);
        CHECK(err == tt.wantErr);
    }

    // Go gives an error for -0, but json11 reads it as 0. That difference is accepted.
    auto [json, parseErr] = jsonParse("-0");
    CHECK(parseErr == "");
    auto [n, err] = jsonUnmarshalUint(json);
    CHECK(n == 0);
    CHECK(err == "");
}

TEST_CASE("jsonUnmarshalSlice")
{
    struct test {
        std::string data;
        std::vector<int> want;
        std::string wantErr;
    };
    std::vector<test> tests = {
        {"[1, 2]", {1, 2}, ""},
        {"null", {}, ""},
        // An error doesn't end the slice, and the first one is kept.
        {R"([1, "a", true, null, 5])", {1, 0, 0, 0, 5}, "json: cannot unmarshal string into Go value of type int"},
        {"{}", {}, "json: cannot unmarshal object into Go value of type []int"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.data);
        auto [json, parseErr] = jsonParse(tt.data);
        CHECK(parseErr == "");
        auto [values, err] = jsonUnmarshalSlice<int>(json, "[]int", [](const json11::Json& item) { return jsonUnmarshalInt(item); });
        CHECK(values == tt.want);
        CHECK(err == tt.wantErr);
    }
}

TEST_CASE("jsonUnmarshalStringSlice")
{
    struct test {
        std::string data;
        std::vector<std::string> want;
        std::string wantErr;
    };
    std::vector<test> tests = {
        {R"(["a", "b"])", {"a", "b"}, ""},
        {"null", {}, ""},
        {R"(["a", 5, "b", null, false])", {"a", "", "b", "", ""}, "json: cannot unmarshal number into Go value of type string"},
        {"5", {}, "json: cannot unmarshal number into Go value of type []string"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.data);
        auto [json, parseErr] = jsonParse(tt.data);
        CHECK(parseErr == "");
        auto [values, err] = jsonUnmarshalStringSlice(json);
        CHECK(values == tt.want);
        CHECK(err == tt.wantErr);
    }
}

TEST_CASE("jsonStructDecoder")
{
    json11::Json json = json11::Json::object{
        {"s", "text"}, {"B", true}, {"i", -3}, {"u", 3}, {"null", nullptr}, {"strings", json11::Json::array{"a", nullptr}}, {"ints", json11::Json::array{1, 2}}, {"struct", json11::Json::object{{"i", "5"}}}};
    std::string err;
    jsonStructDecoder d(json, "pkg.Outer", err);
    CHECK(d.String("s") == "text");
    CHECK(d.String("null") == "");
    CHECK(d.String("missing") == "");
    CHECK(d.Bool("b"));
    CHECK(d.Int("i") == -3);
    CHECK(d.Uint("u") == 3);
    CHECK(d.Interface("i").int_value() == -3);
    REQUIRE(d.RawMessage("null").has_value());
    CHECK(d.RawMessage("null")->is_null());
    CHECK(d.RawMessage("b").has_value());
    CHECK(!d.RawMessage("missing").has_value());
    CHECK(d.StringSlice("strings") == std::vector<std::string>{"a", ""});
    CHECK(d.IntSlice("ints") == std::vector<int>{1, 2});
    CHECK(d.Array("null", "[]int").empty());
    CHECK(d.Anonymous("null").json.is_null());
    CHECK(err == "");

    jsonStructDecoder anonymous = d.Anonymous("struct");
    CHECK(anonymous.Int("i") == 0);
    CHECK(err == "json: cannot unmarshal string into Go struct field .struct.i of type int");
    // The first error is kept.
    d.Int("s");
    CHECK(err == "json: cannot unmarshal string into Go struct field .struct.i of type int");
    err = "";
    d.Bool("s");
    CHECK(err == "json: cannot unmarshal string into Go struct field Outer.s of type bool");
    err = "";
    d.IntSlice("strings");
    CHECK(err == "json: cannot unmarshal string into Go struct field Outer.strings of type int");
    err = "";
    d.StringSlice("s", "[]pkg.Kind");
    CHECK(err == "json: cannot unmarshal string into Go struct field Outer.s of type []pkg.Kind");
    err = "";
    d.StringSlice("ints", "[]pkg.Kind");
    CHECK(err == "json: cannot unmarshal number into Go struct field Outer.ints of type pkg.Kind");
    err = "";
    d.addError("a", "json: cannot unmarshal string into Go struct field Inner.b of type int");
    CHECK(err == "json: cannot unmarshal string into Go struct field Inner.a.b of type int");
    err = "";
    anonymous.addError("a", "json: cannot unmarshal string into Go struct field Inner.b of type int");
    CHECK(err == "json: cannot unmarshal string into Go struct field Inner.struct.a.b of type int");
    err = "";
    jsonStructDecoder array(json11::Json::array(), "pkg.Outer", err);
    CHECK(err == "json: cannot unmarshal array into Go value of type pkg.Outer");
}

}  // namespace poryscript
