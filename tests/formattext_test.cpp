#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "formattext.h"
#include "goutil.h"

namespace poryscript {

static FontConfig newTestFontConfig();

TEST_CASE("TestFormatText")
{
    struct test {
        int maxWidth = 0;
        int cursorOverlapWidth = 0;
        std::string inputText;
        std::string expected;
        int numLines = 0;
    };
    std::vector<test> tests = {
        {40, 0, "", "", 2},
        {40, 0, "Hello", "Hello", 2},
        {100, 0, "Foo bar", "Foo bar", 2},
        {140, 0, "Foo {MUS} baz", "Foo {MUS}\\n\nbaz", 2},
        {139, 0, "Foo {MUS} baz", "Foo\\n\n{MUS}\\l\nbaz", 2},
        {40, 0, "ßŒœ ♂Üあ   ", "ßŒœ\\n\n♂Üあ", 2},
        {40, 0, "   Foo    bar          baz  baz2", "Foo\\n\nbar\\l\nbaz\\l\nbaz2", 2},
        {100, 0, R"(Hello.\pI am writing a test.)", "Hello.\\p\nI am\\n\nwriting a\\l\ntest.", 2},
        {100, 0, R"(Hello.\nI am writing a longer \l“test.”)", "Hello.\\n\nI am\\l\nwriting a\\l\nlonger\\l\n“test.”", 2},
        {190, 0, R"(First\nSecond Third Fourth)", "First\\n\nSecond Third Fourth", 2},
        {190, 1, R"(First\nSecond Third Fourth)", "First\\n\nSecond Third Fourth", 2},
        {190, 0, R"(First\nSecond Third Fourth Second Third Fourth)", "First\\n\nSecond Third Fourth\\l\nSecond Third Fourth", 2},
        {190, 1, R"(First\nSecond Third Fourth Second Third Fourth)", "First\\n\nSecond Third\\l\nFourth Second\\l\nThird Fourth", 2},
        {130, 0, R"(Apple Banana\pOrange)", "Apple Banana\\p\nOrange", 2},
        {130, 10, R"(Apple Banana\pOrange)", "Apple Banana\\p\nOrange", 2},
        {130, 11, R"(Apple Banana\pOrange)", "Apple\\n\nBanana\\p\nOrange", 2},
        {100, 0, R"(Hello.\NI am writing a longer \N“test.”)", "Hello.\\n\nI am\\l\nwriting a\\l\nlonger\\l\n“test.”", 2},
        {100, 0, R"(Hello.\NI am\Nwriting\la longer \N“test.”)", "Hello.\\n\nI am\\l\nwriting\\l\na longer\\l\n“test.”", 2},
        {100, 0, R"(Hello.\NI am\Nwriting\pa longer \N“test.”)", "Hello.\\n\nI am\\l\nwriting\\p\na longer\\n\n“test.”", 2},
        {100, 0, R"(Hello.\NI am\Nwriting\la longer \N“test.”)", "Hello.\\n\nI am\\n\nwriting\\l\na longer\\l\n“test.”", 3},
        {100, 0, R"(Hello.\NI am\Nwriting\pa longer \N“test.”)", "Hello.\\n\nI am\\n\nwriting\\p\na longer\\n\n“test.”", 3},
        {100, 0, R"(Hello.\NI am\Nwriting\pa longer \N“test.”)", "Hello.\\l\nI am\\l\nwriting\\p\na longer\\l\n“test.”", 1},
    };

    FontConfig fc;

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        std::string result = fc.FormatText(tt.inputText, tt.maxWidth, tt.cursorOverlapWidth, testFontID, tt.numLines);
        CHECK(result == tt.expected);
    }
}

TEST_CASE("TestGetNextWord")
{
    struct test {
        std::string inputText;
        int expectedPos = 0;
        std::string expectedValue;
    };
    std::vector<test> tests = {
        {"", 0, ""},
        {"    ", 4, ""},
        {"A", 1, "A"},
        {"  B", 3, "B"},
        {"  C  ", 3, "C"},
        {"Hello", 5, "Hello"},
        {"{PLAYER} is cool", 8, "{PLAYER}"},
        {"{PLAYER}is cool", 10, "{PLAYER}is"},
        {"{COLOR BLUE}Player is cool", 18, "{COLOR BLUE}Player"},
        {"{  COLOR BLUE RED }Player is cool", 25, "{  COLOR BLUE RED }Player"},
        {"Foo Bar", 3, "Foo"},
        {R"(Foo\nBar)", 3, "Foo"},
        {R"(Foo\lBar)", 3, "Foo"},
        {R"(Foo\pBar)", 3, "Foo"},
        {R"(Foo\tBar)", 8, R"(Foo\tBar)"},
        {R"( \nBar)", 3, R"(\n)"},
        {R"(   \l  Bar)", 5, R"(\l)"},
        {R"(\p  Bar)", 2, R"(\p)"},
        {R"( \ \p  Bar)", 2, R"(\)"},
    };

    FontConfig fc;

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        auto [resultPos, resultValue] = fc.getNextWord(tt.inputText);
        CHECK(resultPos == tt.expectedPos);
        CHECK(resultValue == tt.expectedValue);
    }
}

TEST_CASE("TestValidateLineWidths")
{
    FontConfig fc;

    // Lines within limit — no errors
    std::vector<LineTooLongError> errors = fc.ValidateLineWidths("Hello", testFontID, 100, 0);
    CHECK(errors.size() == 0);

    // Empty text — no errors
    errors = fc.ValidateLineWidths("", testFontID, 100, 0);
    CHECK(errors.size() == 0);

    // maxWidth <= 0 — validation skipped
    errors = fc.ValidateLineWidths("Hello World This Is Long", testFontID, 0, 0);
    CHECK(errors.size() == 0);
    errors = fc.ValidateLineWidths("Hello World This Is Long", testFontID, -1, 0);
    CHECK(errors.size() == 0);

    // Single line exceeding limit (each char is 10px in TEST font, "Hello" = 50px)
    errors = fc.ValidateLineWidths("Hello", testFontID, 40, 0);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].LineIndex == 0);
    CHECK(errors[0].PixelWidth == 50);
    CHECK(errors[0].MaxWidth == 40);
    CHECK(errors[0].OverflowCharOffset == 4);
    CHECK(errors[0].OverflowUtf8CharOffset == 4);

    // Multiple logical lines (real newlines), second exceeds.
    // Simulates AUTOSTRING: "Hi\n\nHello World\l\n"
    // Line 0: "Hi\n" → content "Hi" = 20px
    // Line 1: "Hello World\l" → content "Hello World" = 110px
    errors = fc.ValidateLineWidths("Hi\\n\nHello World\\l\n", testFontID, 100, 0);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].LineIndex == 1);
    CHECK(errors[0].PixelWidth == 110);

    // Both lines exceed
    errors = fc.ValidateLineWidths("Hello World\\n\nHello World\\l\n", testFontID, 100, 0);
    REQUIRE(errors.size() == 2);
    CHECK(errors[0].LineIndex == 0);
    CHECK(errors[1].LineIndex == 1);

    // Manual escape line breaks split into sub-segments.
    // "Hi\nWorld" splits into "Hi" (20px) and "World" (50px).
    // With maxWidth 40, only "World" exceeds.
    // "World" starts at byte offset 4 (after "Hi\n"), rune offset 4, length 5.
    errors = fc.ValidateLineWidths(R"(Hi\nWorld)", testFontID, 40, 0);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].LineIndex == 0);
    CHECK(errors[0].PixelWidth == 50);
    CHECK(errors[0].LineText == "World");
    CHECK(errors[0].CharOffset == 4);
    CHECK(errors[0].Utf8CharOffset == 4);
    CHECK(errors[0].CharLength == 5);
    CHECK(errors[0].Utf8CharLength == 5);
    CHECK(errors[0].OverflowCharOffset == 8);
    CHECK(errors[0].OverflowUtf8CharOffset == 8);

    // Each manual-break segment has an independent overflow range.
    errors = fc.ValidateLineWidths(R"(aaa\naaaaaaaaa\naaa)", testFontID, 50, 0);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].CharOffset == 5);
    CHECK(errors[0].Utf8CharOffset == 5);
    CHECK(errors[0].OverflowCharOffset == 10);
    CHECK(errors[0].OverflowUtf8CharOffset == 10);

    // Byte and rune offsets differ for multi-byte UTF-8 characters.
    errors = fc.ValidateLineWidths("ééé", testFontID, 20, 0);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].OverflowCharOffset == 4);
    CHECK(errors[0].OverflowUtf8CharOffset == 2);

    // Spaces are counted individually (not collapsed).
    // "A  B" = 4 chars * 10px = 40px. Both spaces count.
    errors = fc.ValidateLineWidths("A  B", testFontID, 30, 0);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].PixelWidth == 40);

    // Trailing spaces contribute to width.
    // "Hi   " on first logical line = 5 chars * 10px = 50px
    errors = fc.ValidateLineWidths("Hi   \\n\nOk\\l\n", testFontID, 40, 0);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].LineIndex == 0);
    CHECK(errors[0].PixelWidth == 50);

    // Leading spaces contribute to width.
    // "   Hi" on second logical line = 5 chars * 10px = 50px
    errors = fc.ValidateLineWidths("Ok\\n\n   Hi\\l\n", testFontID, 40, 0);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].LineIndex == 1);
    CHECK(errors[0].PixelWidth == 50);

    // Control codes contribute their width (100px in TEST font).
    // "{PLAYER}Hi" = 100 + 20 = 120px
    errors = fc.ValidateLineWidths("{PLAYER}Hi", testFontID, 110, 0);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].PixelWidth == 120);
    CHECK(errors[0].OverflowCharOffset == 9);
    CHECK(errors[0].OverflowUtf8CharOffset == 9);
}

TEST_CASE("TestValidateLineWidthsCursorOverlap")
{
    FontConfig fc;

    // Cursor is rendered in-game before \l and \p escapes only.
    // \n does NOT show a cursor.
    std::vector<LineTooLongError> errors = fc.ValidateLineWidths(R"(Hi\lWorld)", testFontID, 100, 15);
    CHECK(errors.size() == 0);

    errors = fc.ValidateLineWidths(R"(Hello\lWorld)", testFontID, 60, 15);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].LineText == "Hello");
    CHECK(errors[0].MaxWidth == 45);

    errors = fc.ValidateLineWidths(R"(Hello\nWorld)", testFontID, 60, 15);
    CHECK(errors.size() == 0);

    errors = fc.ValidateLineWidths(R"(Hello\pWorld)", testFontID, 60, 15);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].LineText == "Hello");
    CHECK(errors[0].MaxWidth == 45);

    errors = fc.ValidateLineWidths(R"(Hi\lWorld)", testFontID, 50, 15);
    CHECK(errors.size() == 0);

    errors = fc.ValidateLineWidths(R"(Hello\lWorld)", testFontID, 50, 0);
    CHECK(errors.size() == 0);

    errors = fc.ValidateLineWidths(R"(AA\lBBBB\lCC)", testFontID, 40, 10);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].LineText == "BBBB");
    CHECK(errors[0].MaxWidth == 30);

    errors = fc.ValidateLineWidths(R"(AA\lBBBB\lCC\pDD)", testFontID, 30, 10);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].LineText == "BBBB");
}

TEST_CASE("TestProcessControlCodes")
{
    struct test {
        std::string inputText;
        std::string expectedValue;
        int expectedWidth = 0;
    };
    std::vector<test> tests = {
        {"", "", 0},
        {"NoCodes", "NoCodes", 0},
        {"}NoCodes{", "}NoCodes{", 0},
        {"Has{}Codes", "HasCodes", 100},
        {"Has{FOO}{PLAYE{R}}Codes", "Has}Codes", 200},
    };

    FontConfig fc;

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        auto [resultValue, resultWidth] = fc.processControlCodes(tt.inputText, testFontID);
        CHECK(resultValue == tt.expectedValue);
        CHECK(resultWidth == tt.expectedWidth);
    }
}

TEST_CASE("TestApplyTextReplacements")
{
    FontConfig fc;
    fc.TextReplacements = {
        {"$", "¥"},
        {"\\e", "é"},
        {"\\m", "♂"},
        {"\\f", "♀"},
        {R"(\\h(\d+))", "{PAUSE_$1}", true},
        {R"(\\a([udrl]))", "{ARROW_$1}", true},
    };
    fc.compileReplacements();

    struct test {
        std::string input;
        std::string expected;
    };
    std::vector<test> tests = {
        {R"(Price is $5)", "Price is ¥5"},
        {R"(Pok\emon)", "Pokémon"},
        {R"(Boy\m Girl\f)", "Boy♂ Girl♀"},
        {R"(Wait \h30 frames)", "Wait {PAUSE_30} frames"},
        {R"(Press \au to go up)", "Press {ARROW_u} to go up"},
        {"No replacements here", "No replacements here"},
        {"", ""},
    };

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        std::string result = fc.ApplyTextReplacements(tt.input);
        CHECK(result == tt.expected);
    }
}

TEST_CASE("TestApplyTextReplacementsWithOffsets")
{
    FontConfig fc;
    fc.TextReplacements = {
        {"\\e", "é"},
        {"é", "{E}"},
        {R"(\\h(\d+))", "{PAUSE_$1}", true},
        {"~", ""},
    };
    fc.compileReplacements();

    struct test {
        std::string input;
        std::string expected;
        std::vector<int> expectedOffsets;
    };
    std::vector<test> tests = {
        {"abc", "abc", {0, 1, 2, 3}},
        {"", "", {0}},
        // Chained replacements map back to the original text, not the
        // intermediate result.
        {R"(a\eb)", "a{E}b", {0, 1, 1, 1, 3, 4}},
        {R"(\h5x)", "{PAUSE_5}x", {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 4}},
        // Nothing comes before the removed text.
        {"~a", "a", {1, 2}},
    };

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        auto [result, offsets] = fc.ApplyTextReplacementsWithOffsets(tt.input);
        CHECK(result == tt.expected);
        CHECK(offsets == tt.expectedOffsets);
    }
}

TEST_CASE("TestApplyTextReplacementsEmptyLiteralPattern")
{
    // An empty literal pattern behaves like strings.ReplaceAll, inserting the
    // replacement before every character and at the end.
    FontConfig fc;
    fc.TextReplacements = {
        {"", "-"},
    };
    fc.compileReplacements();
    std::string result = fc.ApplyTextReplacements("aé");
    CHECK(result == "-a-é-");
}

TEST_CASE("TestApplyTextReplacementsEmpty")
{
    FontConfig fc;
    fc.compileReplacements();
    std::string result = fc.ApplyTextReplacements("Hello $ World");
    CHECK(result == "Hello $ World");
}

TEST_CASE("TestCompileReplacementsInvalidRegex")
{
    FontConfig fc;
    fc.TextReplacements = {
        {"[invalid", "x", true},
    };
    std::string err;
    try {
        fc.compileReplacements();
    } catch (const std::runtime_error& e) {
        err = e.what();
    }
    CHECK(stringsIndex(err, "invalid regex pattern in font config's textReplacements[0]: ") == 0);
}

// The expected values in the cases below come from running the Go parser package
// with Go 1.19.13, except for the text of JSON and file errors.

TEST_CASE("LoadFontConfig")
{
    FontConfig fc;
    LoadFontConfig("font_config.json", fc);
    fc.compileReplacements();
    CHECK(fc.DefaultFontID == "1_latin_rse");
    REQUIRE(fc.Fonts.count("1_latin_frlg") > 0);
    Fonts font = fc.Fonts.at("1_latin_frlg");
    CHECK(font.Widths.at("{PLAYER}") == 42);
    CHECK(font.MaxLineLength == 208);
    CHECK(font.NumLines == 2);
    CHECK(font.CursorOverlapWidth == 10);
    CHECK(fc.ApplyTextReplacements(R"(Pok\emon\h30)") == "Pokémon{PAUSE_30}");
}

TEST_CASE("LoadFontConfigErrors")
{
    FontConfig fc;
    CHECK_THROWS_WITH_AS(LoadFontConfig("missing_font_config.json", fc), "open missing_font_config.json: no such file or directory", std::runtime_error);
    CHECK_THROWS_AS(LoadFontConfig("README.md", fc), std::runtime_error);
    CHECK(fc.Fonts.size() == 0);
}

TEST_CASE("FontConfigFromJson")
{
    std::string err;
    json11::Json json = json11::Json::parse(R"({
        "DEFAULTFONTID": "f",
        "fonts": {
            "f": {"widths": {"a": 1, "b": "x", "c": null}, "cursorOverlapWidth": 2, "maxLineLength": 3, "numLines": 4},
            "g": null,
            "h": 5
        },
        "textReplacements": [{"pattern": "p", "replacement": "r", "regex": true}, null, {"pattern": 1}]
    })", err);
    REQUIRE(err == "");

    // The valid fields are filled in despite the error.
    FontConfig fc;
    CHECK_THROWS_WITH_AS(FontConfigFromJson(json, fc), "invalid JSON value for 'widths': expected a number", std::runtime_error);
    CHECK(fc.DefaultFontID == "f");
    REQUIRE(fc.Fonts.size() == 3);
    CHECK(fc.Fonts.at("f").Widths == std::unordered_map<std::string, int>{{"a", 1}, {"b", 0}, {"c", 0}});
    CHECK(fc.Fonts.at("f").CursorOverlapWidth == 2);
    CHECK(fc.Fonts.at("f").MaxLineLength == 3);
    CHECK(fc.Fonts.at("f").NumLines == 4);
    CHECK(fc.Fonts.at("h").MaxLineLength == 0);
    REQUIRE(fc.TextReplacements.size() == 3);
    CHECK(fc.TextReplacements[0].Pattern == "p");
    CHECK(fc.TextReplacements[0].Replacement == "r");
    CHECK(fc.TextReplacements[0].IsRegex);
    CHECK(fc.TextReplacements[2].Pattern == "");

    fc = FontConfig();
    FontConfigFromJson(json11::Json(), fc);
    CHECK(fc.Fonts.size() == 0);

    // Each of these has one value of the wrong type.
    std::vector<std::string> tests = {
        R"([])",
        R"({"defaultFontId": 1})",
        R"({"fonts": []})",
        R"({"fonts": {"f": 5}})",
        R"({"fonts": {"f": {"widths": 5}}})",
        R"({"fonts": {"f": {"widths": {"a": 2.5}}}})",
        R"({"fonts": {"f": {"cursorOverlapWidth": "5"}}})",
        R"({"fonts": {"f": {"maxLineLength": "5"}}})",
        R"({"fonts": {"f": {"numLines": "5"}}})",
        R"({"textReplacements": {}})",
        R"({"textReplacements": ["a"]})",
        R"({"textReplacements": [{"pattern": 1}]})",
        R"({"textReplacements": [{"replacement": 1}]})",
        R"({"textReplacements": [{"regex": 1}]})",
    };
    for (const std::string& input : tests) {
        CAPTURE(input);
        std::string parseErr;
        json = json11::Json::parse(input, parseErr);
        REQUIRE(parseErr == "");
        fc = FontConfig();
        CHECK_THROWS_AS(FontConfigFromJson(json, fc), std::runtime_error);
    }
}

// Go returns this error along with a partly compiled config.
TEST_CASE("CompileReplacementsInvalidRegexIndex")
{
    FontConfig fc;
    fc.TextReplacements = {
        {"a", "b"},
        {"(c)", "$1$1", true},
        {"[x", "-", true},
        {"d", "e"},
    };
    std::string err;
    try {
        fc.compileReplacements();
    } catch (const std::runtime_error& e) {
        err = e.what();
    }
    CHECK(stringsIndex(err, "invalid regex pattern in font config's textReplacements[2]: ") == 0);

    // The same rules load once the invalid one is gone.
    fc.TextReplacements.erase(fc.TextReplacements.begin() + 2);
    fc.compileReplacements();
    CHECK(fc.ApplyTextReplacements("acd") == "bcce");
}

TEST_CASE("ApplyTextReplacementsMultiByteOffsets")
{
    FontConfig fc;
    fc.TextReplacements = {
        {"é", ""},
        {R"((\d)x?)", "é$1", true},
        {"", "-"},
    };
    fc.compileReplacements();
    auto [result, offsets] = fc.ApplyTextReplacementsWithOffsets("éa1x♂é");
    CHECK(result == "-a-é-1-♂-");
    CHECK(offsets == std::vector<int>{2, 2, 3, 3, 3, 3, 3, 5, 5, 6, 7, 10, 10});
}

// With "<$0>", each match shows as <match>. libc++ misses $ and \b in an empty string
// at the end of the text, so no row here depends on those.
TEST_CASE("ApplyTextReplacementsRegex")
{
    struct test {
        std::string pattern;
        std::string replacement;
        std::string input;
        std::string expected;
        std::vector<int> expectedOffsets;
    };
    std::vector<test> tests = {
        {"a", "<$0>", "", "", {0}},
        {"a", "<$0>", "b", "b", {0, 1}},
        {"a", "", "ab", "b", {1, 2}},
        {"a|ab", "<$0>", "abab", "<a>b<a>b", {0, 0, 0, 1, 2, 2, 2, 3, 4}},
        // The text before the search position counts for ^ and \b.
        {"^a", "<$0>", "aab", "<a>ab", {0, 0, 0, 1, 2, 3}},
        {R"(\ba)", "<$0>", "aaé a", "<a>aé <a>", {0, 0, 0, 1, 2, 3, 4, 5, 5, 5, 6}},
        {R"(\Ba)", "<$0>", "aaa", "a<a><a>", {0, 1, 1, 1, 2, 2, 2, 3}},
        // Groups, some of them not part of the match.
        {"(a)?b", "[$1]", "abb", "[a][]", {0, 0, 0, 2, 2, 3}},
        {"(a)|(é)", "$2${1}x$$", "éa", "éx$ax$", {0, 0, 0, 0, 2, 2, 2, 3}},
        {"(a+)(b*)", "$2$1", "aabab", "baaba", {0, 0, 0, 3, 3, 5}},
        // Empty matches, which can come directly after another match but are never
        // inside a character.
        {"a*", "-", "", "-", {0, 0}},
        {"a*", "-", "baaac", "-b--c-", {0, 0, 1, 4, 4, 5, 5}},
        {"a*", "-", "baaa", "-b--", {0, 0, 1, 4, 4}},
        {"x*", "-", "aé♂", "-a-é-♂-", {0, 0, 1, 1, 2, 3, 3, 4, 5, 6, 6}},
        {"(?:é)?", "-", "aéé", "-a---", {0, 0, 1, 3, 5, 5}},
        {R"(\b)", "|", "a é bc.", "|a| é |bc|.", {0, 0, 1, 1, 2, 3, 4, 5, 5, 6, 7, 7, 8}},
        {R"(\B)", "-", "é♂a", "-é-♂a", {0, 0, 1, 2, 2, 3, 4, 5, 6}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.pattern);
        CAPTURE(tt.input);
        FontConfig fc;
        fc.TextReplacements = {{tt.pattern, tt.replacement, true}};
        fc.compileReplacements();
        auto [result, offsets] = fc.ApplyTextReplacementsWithOffsets(tt.input);
        CHECK(result == tt.expected);
        CHECK(offsets == tt.expectedOffsets);
    }
}

static FontConfig newTestFontConfig()
{
    FontConfig fc;
    fc.Fonts["b"].Widths = {{"default", 6}, {" ", 3}, {"é", 9}, {"{PLAYER}", 40}, {"\\", 2}};
    fc.Fonts["a"].Widths = {{"x", 4}};
    fc.Fonts["B"] = Fonts();
    return fc;
}

TEST_CASE("FormatTextUnknownFontID")
{
    FontConfig fc = newTestFontConfig();
    CHECK_THROWS_WITH_AS(fc.FormatText("text", 100, 0, "nope", 2), "unknown fontID 'nope' used in format(). List of valid fontIDs are '[B a b]'", std::runtime_error);
    CHECK_THROWS_WITH_AS(FontConfig().FormatText("text", 100, 0, "nope", 2), "unknown fontID 'nope' used in format(). List of valid fontIDs are '[]'", std::runtime_error);
    CHECK(fc.FormatText("text text", 10, 0, "", 2) == "text text");
}

TEST_CASE("FormatTextFontWidths")
{
    struct test {
        std::string text;
        int maxWidth = 0;
        int cursorOverlapWidth = 0;
        std::string fontID;
        int numLines = 0;
        std::string want;
    };
    std::vector<test> tests = {
        {"aé\n{PLAYER} aa aa", 59, 0, "b", 2, "aé {PLAYER}\\n\naa aa"},
        {"no a{PLAYER} b", 61, 0, "b", 2, "no a{PLAYER}\\n\nb"},
        {"no a{PLAYER} b", 60, 0, "b", 2, "no\\n\na{PLAYER} b"},
        {R"(\eno no)", 20, 0, "b", 2, "\\eno\\n\nno"},
        {"a{PLAYER}b c", 60, 0, "b", 2, "a{PLAYER}b\\n\nc"},
        {"xyz x", 7, 0, "a", 2, "xyz\\n\nx"},
        {"xyz x", 8, 0, "a", 2, "xyz x"},
        {"aa bb cc dd ee", 27, 1, "b", 3, "aa bb\\n\ncc dd\\n\nee"},
        {"aa }{A B}", 27, 0, "b", 2, "aa }{A B}"},
    };
    FontConfig fc = newTestFontConfig();
    for (const test& tt : tests) {
        CAPTURE(tt.text);
        CHECK(fc.FormatText(tt.text, tt.maxWidth, tt.cursorOverlapWidth, tt.fontID, tt.numLines) == tt.want);
    }
}

TEST_CASE("ProcessControlCodesLongText")
{
    // This overflowed the stack when it used std::regex.
    std::string text(2000000, 'a');
    FontConfig fc = newTestFontConfig();
    auto [result, width] = fc.processControlCodes("{" + text, "b");
    CHECK(result == "{" + text);
    CHECK(width == 0);
    std::tie(result, width) = fc.processControlCodes("é{PLAYER}{" + text + "}{", "b");
    CHECK(result == "é{");
    CHECK(width == 46);
}

TEST_CASE("ValidateLineWidthsMultiByteOffsets")
{
    struct test {
        std::string text;
        int maxWidth = 0;
        int cursorOverlapWidth = 0;
        LineTooLongError want;
    };
    std::vector<test> tests = {
        {R"(é\n{PLAYER}éa)", 45, 0, {0, "{PLAYER}éa", 55, 45, 4, 3, 11, 10, 12, 11}},
        {"é\\p\né{PLAYER}é", 48, 0, {1, "é{PLAYER}é", 58, 48, 0, 0, 12, 10, 2, 1}},
        {R"(éé\eé\né)", 20, 0, {0, R"(éé\eé)", 35, 20, 0, 0, 8, 5, 4, 2}},
        {R"(é{é\né)", 5, 0, {0, R"(é{é\né)", 9, 5, 0, 0, 9, 6, 0, 0}},
        {R"(éaaa{é}\l)", 20, 5, {0, "éaaa{é}", 33, 15, 0, 0, 9, 7, 3, 2}},
        {R"(aa\\naa)", 10, 0, {0, R"(aa\\naa)", 34, 10, 0, 0, 7, 7, 1, 1}},
        {R"(é\nééé\né)", 20, 0, {0, "ééé", 27, 20, 4, 3, 6, 3, 8, 5}},
        {R"(}é\néé)", 17, 0, {0, "éé", 18, 17, 5, 4, 4, 2, 7, 5}},
        {"}{PLAYER}{PLAYER}é", 60, 0, {0, "}{PLAYER}{PLAYER}é", 95, 60, 0, 0, 19, 18, 9, 9}},
        {R"(\eééé)", 20, 0, {0, R"(\eééé)", 35, 20, 0, 0, 8, 5, 4, 3}},
        {R"(aaa\\n\né)", 17, 0, {0, R"(aaa\)", 18, 17, 0, 0, 4, 6, 2, 2}},
        {R"(aaa\\l\né)", 17, 0, {0, R"(aaa\)", 18, 17, 0, 0, 4, 6, 2, 2}},
        {R"(aaa\\p\né)", 17, 0, {0, R"(aaa\)", 18, 17, 0, 0, 4, 6, 2, 2}},
        {R"(néé\né)", 20, 0, {0, "néé", 24, 20, 0, 0, 5, 3, 3, 2}},
    };
    FontConfig fc = newTestFontConfig();
    for (const test& tt : tests) {
        CAPTURE(tt.text);
        std::vector<LineTooLongError> errors = fc.ValidateLineWidths(tt.text, "b", tt.maxWidth, tt.cursorOverlapWidth);
        REQUIRE(errors.size() == 1);
        CHECK(errors[0].LineIndex == tt.want.LineIndex);
        CHECK(errors[0].LineText == tt.want.LineText);
        CHECK(errors[0].PixelWidth == tt.want.PixelWidth);
        CHECK(errors[0].MaxWidth == tt.want.MaxWidth);
        CHECK(errors[0].CharOffset == tt.want.CharOffset);
        CHECK(errors[0].Utf8CharOffset == tt.want.Utf8CharOffset);
        CHECK(errors[0].CharLength == tt.want.CharLength);
        CHECK(errors[0].Utf8CharLength == tt.want.Utf8CharLength);
        CHECK(errors[0].OverflowCharOffset == tt.want.OverflowCharOffset);
        CHECK(errors[0].OverflowUtf8CharOffset == tt.want.OverflowUtf8CharOffset);
    }
}

}  // namespace poryscript
