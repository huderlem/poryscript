#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "doctest.h"

#include "lexer.h"
#include "refactor.h"
#include "token.h"

namespace poryscript {

static std::vector<Token> tokenize(const std::string& content);

TEST_CASE("TestDetectStringStyle")
{
    struct test {
        std::string name;
        std::string input;
        StringStyle expected = StyleAuto;
    };
    std::vector<test> tests = {
        {
            "single line string",
            R"("Hello, world.")",
            StyleSingleLine,
        },
        {
            "single line with break codes",
            R"("Hello\nworld\lthird line.\pNew paragraph.")",
            StyleSingleLine,
        },
        {
            "auto string",
            R"("Hello, I'm the first line,
                     and I'm the second line.")",
            StyleAuto,
        },
        {
            "concatenated strings",
            R"("Hello, line 1.\n"
                    "Line 2.")",
            StyleConcatenated,
        },
        {
            "concatenated strings with indentation",
            R"("Hello, line 1.\n"
                    "Line 2.\l"
                    "Line 3.")",
            StyleConcatenated,
        },
    };

    for (const test& tt : tests) {
        CAPTURE(tt.name);
        StringStyle got = DetectStringStyle(tt.input);
        CHECK(got == tt.expected);
    }
}

TEST_CASE("TestConvertAutoToConcatenated")
{
    std::string input = R"("Hello, I'm the first line,
	           and I'm the second line,
		       and this is the third.

		       This is a new paragraph because
		       of the blank line above.")";
    std::string indent = "       ";

    auto [got, err] = ConvertString(input, StyleConcatenated, indent);
    REQUIRE(err == "");

    std::string expected = "\"Hello, I'm the first line,\\n\"\n" +
                           indent + "\"and I'm the second line,\\l\"\n" +
                           indent + "\"and this is the third.\\p\"\n" +
                           indent + "\"This is a new paragraph because\\n\"\n" +
                           indent + "\"of the blank line above.\"";

    CHECK(got == expected);
}

TEST_CASE("TestConvertAutoToSingleLine")
{
    std::string input = R"("Hello, I'm the first line,
		       and I'm the second line,
		       and this is the third.

		       This is a new paragraph.")";

    auto [got, err] = ConvertString(input, StyleSingleLine, "");
    REQUIRE(err == "");

    std::string expected = R"("Hello, I'm the first line,\nand I'm the second line,\land this is the third.\pThis is a new paragraph.")";

    CHECK(got == expected);
}

TEST_CASE("TestConvertConcatenatedToAuto")
{
    std::string input = R"("Hello, I'm the first line.\n"
		      "and I'm the second line,\l"
		      "and this is the third.\p"
		      "This is a new paragraph.")";
    std::string indent = "        ";

    auto [got, err] = ConvertString(input, StyleAuto, indent);
    REQUIRE(err == "");

    std::string expected = "\"Hello, I'm the first line.\n" +
                           indent + "and I'm the second line,\n" +
                           indent + "and this is the third.\n" +
                           indent + "\n" +
                           indent + "This is a new paragraph.\"";

    CHECK(got == expected);
}

TEST_CASE("TestConvertConcatenatedToSingleLine")
{
    std::string input = R"("Hello, line 1.\n"
              "Line 2.\l"
			  "Line 3.")";

    auto [got, err] = ConvertString(input, StyleSingleLine, "");
    REQUIRE(err == "");

    std::string expected = R"("Hello, line 1.\nLine 2.\lLine 3.")";

    CHECK(got == expected);
}

TEST_CASE("TestConvertSingleLineToConcatenated")
{
    std::string input = R"("Hello, line 1.\nLine 2.\lLine 3.\pNew paragraph.")";
    std::string indent = "       ";

    auto [got, err] = ConvertString(input, StyleConcatenated, indent);
    REQUIRE(err == "");

    std::string expected = "\"Hello, line 1.\\n\"\n" +
                           indent + "\"Line 2.\\l\"\n" +
                           indent + "\"Line 3.\\p\"\n" +
                           indent + "\"New paragraph.\"";

    CHECK(got == expected);
}

TEST_CASE("TestConvertSingleLineToAuto")
{
    std::string input = R"("Hello, line 1.\nLine 2.\lLine 3.\pNew paragraph.")";
    std::string indent = "    ";

    auto [got, err] = ConvertString(input, StyleAuto, indent);
    REQUIRE(err == "");

    std::string expected = "\"Hello, line 1.\n" +
                           indent + "Line 2.\n" +
                           indent + "Line 3.\n" +
                           indent + "\n" +
                           indent + "New paragraph.\"";

    CHECK(got == expected);
}

TEST_CASE("TestConvertSameStyleIsNoOp")
{
    struct test {
        std::string source;
        StringStyle style = StyleAuto;
    };
    std::vector<test> inputs = {
        {R"("Hello, world.")", StyleSingleLine},
        {"\"Hello\nworld\"", StyleAuto},
        {"\"Hello\\n\"\n\"world\"", StyleConcatenated},
    };

    for (const test& tt : inputs) {
        auto [got, err] = ConvertString(tt.source, tt.style, "");
        REQUIRE(err == "");
        CHECK(got == tt.source);
    }
}

TEST_CASE("TestConvertNoBreakCodes")
{
    // A plain string with no break codes should produce equivalent output in all styles.
    std::string input = R"("Hello, world.")";

    for (StringStyle style : {StyleAuto, StyleConcatenated, StyleSingleLine}) {
        CAPTURE(style);
        auto [got, err] = ConvertString(input, style, "    ");
        REQUIRE(err == "");
        CHECK(got == input);
    }
}

TEST_CASE("TestConvertPreservesNonBreakEscapes")
{
    // Escape sequences that are NOT break codes should be preserved.
    std::string input = R"("Hello {PLAYER}.\nYou found \\100 coins!")";

    auto [got, err] = ConvertString(input, StyleConcatenated, "");
    REQUIRE(err == "");

    std::string expected = R"("Hello {PLAYER}.\n"
"You found \\100 coins!")";

    CHECK(got == expected);
}

TEST_CASE("TestConvertBreakCodeMidText")
{
    // Break code in the middle of text content.
    std::string input = R"("Hello\nWorld")";

    auto [got, err] = ConvertString(input, StyleConcatenated, "");
    REQUIRE(err == "");

    std::string expected = R"("Hello\n"
"World")";

    CHECK(got == expected);
}

TEST_CASE("TestConvertMultipleConsecutivePageBreaks")
{
    std::string input = R"("Line 1.\pLine 2.\pLine 3.")";

    auto [got, err] = ConvertString(input, StyleAuto, "    ");
    REQUIRE(err == "");

    // Each \p should produce a blank line in auto string.
    std::string expected = R"("Line 1.
    
    Line 2.
    
    Line 3.")";

    CHECK(got == expected);
}

TEST_CASE("TestConvertUnicodeStrings")
{
    // Single-line with unicode characters including CJK, emoji, and accented chars.
    SUBCASE("single to concatenated preserves unicode") {
        std::string input = R"("こんにちは世界\n第二行テスト\ltroisième ligne")";
        auto [got, err] = ConvertString(input, StyleConcatenated, "");
        REQUIRE(err == "");
        std::string expected = "\"こんにちは世界\\n\"\n\"第二行テスト\\l\"\n\"troisième ligne\"";
        CHECK(got == expected);
    }

    SUBCASE("concatenated to single-line preserves unicode") {
        std::string input = "\"café\\n\"\n\"naïve\"";
        auto [got, err] = ConvertString(input, StyleSingleLine, "");
        REQUIRE(err == "");
        std::string expected = R"("café\nnaïve")";
        CHECK(got == expected);
    }

    SUBCASE("single to auto preserves unicode") {
        std::string input = R"("你好\p再见")";
        auto [got, err] = ConvertString(input, StyleAuto, "    ");
        REQUIRE(err == "");
        std::string expected = "\"你好\n    \n    再见\"";
        CHECK(got == expected);
    }

    SUBCASE("auto to single-line preserves unicode") {
        std::string input = "\"première ligne\n    deuxième ligne\"";
        auto [got, err] = ConvertString(input, StyleSingleLine, "");
        REQUIRE(err == "");
        std::string expected = R"("première ligne\ndeuxième ligne")";
        CHECK(got == expected);
    }

    SUBCASE("unicode with game placeholders") {
        std::string input = R"("{COLOR RED}アイテム「ポーション」\nを手に入れた！")";
        auto [got, err] = ConvertString(input, StyleConcatenated, "");
        REQUIRE(err == "");
        std::string expected = "\"{COLOR RED}アイテム「ポーション」\\n\"\n\"を手に入れた！\"";
        CHECK(got == expected);
    }
}

TEST_CASE("TestExtractQuotedSegmentsUnicode")
{
    struct test {
        std::string name;
        std::string input;
        std::vector<std::string> expected;
    };
    std::vector<test> tests = {
        {
            "CJK characters",
            R"("こんにちは")",
            {"こんにちは"},
        },
        {
            "accented characters",
            R"("café" "naïve")",
            {"café", "naïve"},
        },
        {
            "emoji",
            R"("hello 🌍")",
            {"hello 🌍"},
        },
    };
    for (const test& tt : tests) {
        CAPTURE(tt.name);
        std::vector<std::string> got = extractQuotedSegments(tt.input);
        REQUIRE(got.size() == tt.expected.size());
        for (int i = 0; i < int(got.size()); i++) {
            CAPTURE(i);
            CHECK(got[i] == tt.expected[i]);
        }
    }
}

TEST_CASE("TestSplitOnBreakCodesUnicode")
{
    std::vector<segment> got = splitOnBreakCodes(R"(こんにちは\n世界\pさようなら)");
    REQUIRE(got.size() == 3);
    CHECK(got[0].text == "こんにちは");
    CHECK(got[0].brk == breakNewline);
    CHECK(got[1].text == "世界");
    CHECK(got[1].brk == breakPage);
    CHECK(got[2].text == "さようなら");
}

TEST_CASE("TestExtractQuotedSegments")
{
    struct test {
        std::string name;
        std::string input;
        std::vector<std::string> expected;
    };
    std::vector<test> tests = {
        {
            "single segment",
            R"("hello")",
            {"hello"},
        },
        {
            "two segments",
            R"("hello" "world")",
            {"hello", "world"},
        },
        {
            "segments with newline between",
            "\"hello\"\n\"world\"",
            {"hello", "world"},
        },
        {
            "segment with escaped quote",
            R"("he\"llo")",
            {R"(he\"llo)"},
        },
        {
            "empty string",
            R"("")",
            {""},
        },
    };

    for (const test& tt : tests) {
        CAPTURE(tt.name);
        std::vector<std::string> got = extractQuotedSegments(tt.input);
        REQUIRE(got.size() == tt.expected.size());
        for (int i = 0; i < int(got.size()); i++) {
            CAPTURE(i);
            CHECK(got[i] == tt.expected[i]);
        }
    }
}

TEST_CASE("TestSplitOnBreakCodes")
{
    struct test {
        std::string name;
        std::string input;
        std::vector<segment> expected;
    };
    std::vector<test> tests = {
        {
            "no breaks",
            "hello world",
            {{"hello world"}},
        },
        {
            "single newline break",
            R"(hello\nworld)",
            {
                {"hello", breakNewline},
                {"world"},
            },
        },
        {
            "all three breaks",
            R"(line1\nline2\lline3\pline4)",
            {
                {"line1", breakNewline},
                {"line2", breakScroll},
                {"line3", breakPage},
                {"line4"},
            },
        },
        {
            "escaped backslash not treated as break",
            R"(hello\\nworld)",
            {{R"(hello\\nworld)"}},
        },
        {
            "other escape preserved",
            R"(hello\tworld\nbye)",
            {
                {R"(hello\tworld)", breakNewline},
                {"bye"},
            },
        },
    };

    for (const test& tt : tests) {
        CAPTURE(tt.name);
        std::vector<segment> got = splitOnBreakCodes(tt.input);
        REQUIRE(got.size() == tt.expected.size());
        for (int i = 0; i < int(got.size()); i++) {
            CAPTURE(i);
            CHECK(got[i].text == tt.expected[i].text);
            if (i < int(tt.expected.size()) - 1) {
                CHECK(got[i].brk == tt.expected[i].brk);
            }
        }
    }
}

static std::vector<Token> tokenize(const std::string& content)
{
    Lexer l(content);
    std::vector<Token> tokens;
    while (true) {
        Token t = l.NextToken();
        if (t.Type == EOF_TOKEN) {
            break;
        }
        tokens.push_back(t);
    }
    return tokens;
}

TEST_CASE("TestFindStringTokenAtPosition")
{
    SUBCASE("single-line string") {
        std::string content = R"(script MyScript {
    msgbox("Hello, world.")
})";
        std::vector<Token> tokens = tokenize(content);

        // Cursor on the opening quote (line 1, col 11).
        Token tok;
        bool found = false;
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 11);
        REQUIRE_MESSAGE(found, "expected to find string token at opening quote");
        CHECK(tok.Type == STRING);

        // Cursor in the middle of the string.
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 18);
        REQUIRE_MESSAGE(found, "expected to find string token in middle of string");
        CHECK(tok.Type == STRING);

        // Cursor on the closing quote.
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, tok.EndUtf8CharIndex);
        REQUIRE_MESSAGE(found, "expected to find string token at closing quote");

        // Cursor before the string (on 'msgbox').
        std::tie(std::ignore, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 4);
        CHECK_MESSAGE(!found, "should not find string token before the string");

        // Cursor after the string (past closing quote).
        std::tie(std::ignore, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 27);
        CHECK_MESSAGE(!found, "should not find string token after the string");

        // Cursor on a different line entirely.
        std::tie(std::ignore, std::ignore, found) = FindStringTokenAtPosition(tokens, 0, 5);
        CHECK_MESSAGE(!found, "should not find string token on the script keyword line");
    }

    SUBCASE("multi-line auto string") {
        std::string content = "text MyText {\n    \"Hello first line\n     second line\n     third line\"\n}";
        std::vector<Token> tokens = tokenize(content);

        // Cursor on the first line of the string.
        Token tok;
        bool found = false;
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 6);
        REQUIRE_MESSAGE(found, "expected to find string token on first line");
        CHECK(tok.Type == AUTOSTRING);

        // Cursor on a middle line.
        std::tie(std::ignore, std::ignore, found) = FindStringTokenAtPosition(tokens, 2, 10);
        REQUIRE_MESSAGE(found, "expected to find string token on middle line");

        // Cursor on the last line of the string.
        std::tie(std::ignore, std::ignore, found) = FindStringTokenAtPosition(tokens, 3, 10);
        REQUIRE_MESSAGE(found, "expected to find string token on last line");

        // Cursor on the closing brace line.
        std::tie(std::ignore, std::ignore, found) = FindStringTokenAtPosition(tokens, 4, 0);
        CHECK_MESSAGE(!found, "should not find string token on closing brace line");
    }

    SUBCASE("no string tokens") {
        std::string content = "script MyScript {\n    lock\n}";
        std::vector<Token> tokens = tokenize(content);
        bool found = false;
        std::tie(std::ignore, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 4);
        CHECK_MESSAGE(!found, "should not find string token in script with no strings");
    }

    SUBCASE("multiple strings picks correct one") {
        std::string content = "script MyScript {\n    msgbox(\"first\")\n    msgbox(\"second\")\n}";
        std::vector<Token> tokens = tokenize(content);

        // Cursor in first string.
        Token tok;
        bool found = false;
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 13);
        REQUIRE_MESSAGE(found, "expected to find first string token");
        CHECK(tok.Literal == "first");

        // Cursor in second string.
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 2, 13);
        REQUIRE_MESSAGE(found, "expected to find second string token");
        CHECK(tok.Literal == "second");
    }

    SUBCASE("cursor just outside single-line string bounds") {
        std::string content = R"(    "hello")";
        std::vector<Token> tokens = tokenize(content);

        // One character before the opening quote.
        bool found = false;
        std::tie(std::ignore, std::ignore, found) = FindStringTokenAtPosition(tokens, 0, 3);
        CHECK_MESSAGE(!found, "should not find string token one char before opening quote");
    }
}

TEST_CASE("TestExtractTokenSourceText")
{
    SUBCASE("single-line string") {
        std::string content = R"(script MyScript {
    msgbox("Hello, world.")
})";
        std::vector<Token> tokens = tokenize(content);
        Token tok;
        bool found = false;
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 12);
        REQUIRE_MESSAGE(found, "expected to find string token");
        std::string got = ExtractTokenSourceText(content, tok);
        std::string expected = R"("Hello, world.")";
        CHECK(got == expected);
    }

    SUBCASE("multi-line auto string") {
        std::string content = "text MyText {\n    \"first line\n     second line\"\n}";
        std::vector<Token> tokens = tokenize(content);
        Token tok;
        bool found = false;
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 5);
        REQUIRE_MESSAGE(found, "expected to find string token");
        std::string got = ExtractTokenSourceText(content, tok);
        std::string expected = "\"first line\n     second line\"";
        CHECK(got == expected);
    }

    SUBCASE("string with leading content on line") {
        std::string content = R"(script MyScript {
    msgbox("test string")
})";
        std::vector<Token> tokens = tokenize(content);
        Token tok;
        bool found = false;
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 12);
        REQUIRE_MESSAGE(found, "expected to find string token");
        std::string got = ExtractTokenSourceText(content, tok);
        std::string expected = R"("test string")";
        CHECK(got == expected);
    }

    SUBCASE("invalid token line returns empty") {
        std::string content = "hello";
        Token tok;
        tok.LineNumber = 100;  // way out of bounds
        tok.EndLineNumber = 100;
        std::string got = ExtractTokenSourceText(content, tok);
        CHECK(got == "");
    }

    SUBCASE("multi-line string with three lines") {
        std::string content = "text MyText {\n    \"line one\n     line two\n     line three\"\n}";
        std::vector<Token> tokens = tokenize(content);
        Token tok;
        bool found = false;
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 5);
        REQUIRE_MESSAGE(found, "expected to find string token");
        std::string got = ExtractTokenSourceText(content, tok);
        std::string expected = "\"line one\n     line two\n     line three\"";
        CHECK(got == expected);
    }

    SUBCASE("extracted text round-trips through DetectStringStyle") {
        std::string content = "text MyText {\n    \"first line\n     second line\"\n}";
        std::vector<Token> tokens = tokenize(content);
        Token tok;
        bool found = false;
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 5);
        REQUIRE_MESSAGE(found, "expected to find string token");
        std::string sourceText = ExtractTokenSourceText(content, tok);
        StringStyle style = DetectStringStyle(sourceText);
        CHECK(style == StyleAuto);
    }

    SUBCASE("single-line extracted text round-trips through DetectStringStyle") {
        std::string content = "script MyScript {\n    msgbox(\"Hello\\nWorld\")\n}";
        std::vector<Token> tokens = tokenize(content);
        Token tok;
        bool found = false;
        std::tie(tok, std::ignore, found) = FindStringTokenAtPosition(tokens, 1, 12);
        REQUIRE_MESSAGE(found, "expected to find string token");
        std::string sourceText = ExtractTokenSourceText(content, tok);
        StringStyle style = DetectStringStyle(sourceText);
        CHECK(style == StyleSingleLine);
    }
}

TEST_CASE("TestIsFormatStringToken")
{
    SUBCASE("string inside format()") {
        std::string content = "text MyText {\n    format(\"Hello world\")\n}";
        std::vector<Token> tokens = tokenize(content);
        int idx = 0;
        bool found = false;
        std::tie(std::ignore, idx, found) = FindStringTokenAtPosition(tokens, 1, 12);
        REQUIRE_MESSAGE(found, "expected to find string token");
        CHECK_MESSAGE(IsFormatStringToken(tokens, idx), "expected string inside format() to be detected");
    }

    SUBCASE("string not inside format()") {
        std::string content = "text MyText {\n    msgbox(\"Hello world\")\n}";
        std::vector<Token> tokens = tokenize(content);
        int idx = 0;
        bool found = false;
        std::tie(std::ignore, idx, found) = FindStringTokenAtPosition(tokens, 1, 12);
        REQUIRE_MESSAGE(found, "expected to find string token");
        CHECK_MESSAGE(!IsFormatStringToken(tokens, idx), "string inside msgbox() should not be detected as format string");
    }

    SUBCASE("bare string in text block") {
        std::string content = "text MyText {\n    \"Hello world\"\n}";
        std::vector<Token> tokens = tokenize(content);
        int idx = 0;
        bool found = false;
        std::tie(std::ignore, idx, found) = FindStringTokenAtPosition(tokens, 1, 5);
        REQUIRE_MESSAGE(found, "expected to find string token");
        CHECK_MESSAGE(!IsFormatStringToken(tokens, idx), "bare string should not be detected as format string");
    }

    SUBCASE("format with string type prefix") {
        std::string content = "text MyText {\n    format(ascii\"Hello world\")\n}";
        std::vector<Token> tokens = tokenize(content);
        int idx = 0;
        bool found = false;
        std::tie(std::ignore, idx, found) = FindStringTokenAtPosition(tokens, 1, 16);
        REQUIRE_MESSAGE(found, "expected to find string token");
        CHECK_MESSAGE(IsFormatStringToken(tokens, idx), "expected string inside format(ascii...) to be detected");
    }
}

// The expected values in the cases below come from running the Go refactor package
// with Go 1.19.13. Go panics where they expect an exception.

TEST_CASE("ConvertStringEdgeCases")
{
    struct test {
        std::string name;
        std::string source;
        StringStyle style = StyleAuto;
        std::string expected;
        std::string expectedErr;
    };
    std::vector<test> tests = {
        {"carriage returns at the end of lines", "\"a\r\nb\r\"", StyleSingleLine, R"("a\nb")", ""},
        {"carriage return inside a line", "\"a\rb\"", StyleSingleLine, "\"a\rb\"", ""},
        {"trailing blank lines", "\"a\nb\n\n  \n\"", StyleSingleLine, R"("a\nb")", ""},
        {"trailing blank lines", "\"a\nb\n\n  \n\"", StyleConcatenated, "\"a\\n\"\n\"b\"", ""},
        {"no quotes", "nothing", StyleAuto, "", "no quoted string found in source text"},
        {"no quotes", "nothing", StyleConcatenated, "", "no quoted string found in source text"},
        {"no quotes, same style", "nothing", StyleSingleLine, "nothing", ""},
    };

    for (const test& tt : tests) {
        CAPTURE(tt.name);
        CAPTURE(tt.style);
        auto [got, err] = ConvertString(tt.source, tt.style, "");
        CHECK(got == tt.expected);
        CHECK(err == tt.expectedErr);
    }
}

TEST_CASE("IsFormatStringTokenOutOfRange")
{
    std::vector<Token> tokens(1);
    CHECK(!IsFormatStringToken(tokens, 1));
    CHECK_THROWS_AS(IsFormatStringToken(tokens, 2), std::out_of_range);
    tokens.push_back(Token());
    CHECK(!IsFormatStringToken(tokens, 2));
    CHECK_THROWS_AS(IsFormatStringToken(tokens, 3), std::out_of_range);
}

TEST_CASE("FindStringTokenAtPositionColumns")
{
    struct test {
        std::string content;
        int line = 0;
        int character = 0;
        int expectedIndex = 0;
    };
    std::vector<test> tests = {
        // The string covers characters 3 to 7, and bytes 6 to 11.
        {"é世 \"éa\" b", 0, 2, -1},
        {"é世 \"éa\" b", 0, 3, 1},
        {"é世 \"éa\" b", 0, 7, 1},
        {"é世 \"éa\" b", 0, 8, -1},
        // The string ends at character 5 of its last line.
        {"\"ab\n  cd\" ef", 1, 5, 0},
        {"\"ab\n  cd\" ef", 1, 6, -1},
    };

    for (const test& tt : tests) {
        CAPTURE(tt.content);
        CAPTURE(tt.character);
        auto [tok, idx, found] = FindStringTokenAtPosition(tokenize(tt.content), tt.line, tt.character);
        CHECK(idx == tt.expectedIndex);
        CHECK(found == (tt.expectedIndex != -1));
    }
}

TEST_CASE("ExtractTokenSourceTextColumns")
{
    std::string content = "\té \"a\"\n\"b\"\nend";
    Token tok;
    tok.LineNumber = 1;
    tok.StartCharIndex = 5;
    tok.EndLineNumber = 1;
    tok.EndCharIndex = 3;
    CHECK_THROWS_AS(ExtractTokenSourceText(content, tok), std::out_of_range);
    tok.StartCharIndex = 50;
    tok.EndCharIndex = 40;
    CHECK(ExtractTokenSourceText(content, tok) == "");
    tok.StartCharIndex = 5;
    tok.EndLineNumber = 2;
    tok.EndCharIndex = 3;
    CHECK(ExtractTokenSourceText(content, tok) == "a\"\n\"b\"");
    tok.EndCharIndex = -1;
    CHECK_THROWS_AS(ExtractTokenSourceText(content, tok), std::out_of_range);
}

TEST_CASE("ComputeConversionIndent")
{
    struct test {
        std::string name;
        int lineNumber = 0;
        int startCharIndex = 0;
        std::string expectedAuto;
        std::string expectedConcatenated;
    };
    std::vector<test> tests = {
        {"after a tab and a non-ASCII character", 1, 4, "     ", "    "},
        {"first column", 2, 0, " ", ""},
        {"last byte of the line", 3, 2, "   ", "  "},
        {"end of the line", 3, 3, "", ""},
        {"past the last line", 4, 0, "", ""},
    };

    std::string content = "\té \"a\"\n\"b\"\nend";
    for (const test& tt : tests) {
        CAPTURE(tt.name);
        Token tok;
        tok.LineNumber = tt.lineNumber;
        tok.StartCharIndex = tt.startCharIndex;
        CHECK(ComputeConversionIndent(content, tok, StyleAuto) == tt.expectedAuto);
        CHECK(ComputeConversionIndent(content, tok, StyleConcatenated) == tt.expectedConcatenated);
        CHECK(ComputeConversionIndent(content, tok, StyleSingleLine) == "");
    }

    Token tok;
    CHECK_THROWS_AS(ComputeConversionIndent(content, tok, StyleAuto), std::out_of_range);
    CHECK_THROWS_AS(ComputeConversionIndent(content, tok, StyleConcatenated), std::out_of_range);
    CHECK(ComputeConversionIndent(content, tok, StyleSingleLine) == "");
    tok.LineNumber = 1;
    tok.StartCharIndex = -1;
    CHECK(ComputeConversionIndent(content, tok, StyleAuto) == "");
    CHECK_THROWS_AS(ComputeConversionIndent(content, tok, StyleConcatenated), std::length_error);
}

}  // namespace poryscript
