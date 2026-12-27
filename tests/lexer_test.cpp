#include <stdexcept>
#include <string>
#include <vector>

#include "doctest.h"

#include "lexer.h"
#include "token.h"

namespace poryscript {

struct expectedToken {
    poryscript::Type Type;
    std::string Literal;
    int LineNumber;
    int StartCharIndex;
    int StartUtf8CharIndex;
    int EndLineNumber;
    int EndCharIndex;
    int EndUtf8CharIndex;
};

struct tokensTest {
    std::string name;
    std::string input;
    std::vector<expectedToken> expectedTokens;
};

static void checkTokens(const std::vector<tokensTest>& tests);

TEST_CASE("TestNextToken")
{
    std::string input = R"(script(local) BugContestOfficer_EnterContest_23
{
	if (var(VAR_BUG_CONTEST_PRIZE) != ITEM_NONE) {
		giveitém_std(VAR_BUG_CONTEST_PRIZE)
		if (flag(FLAG_TEST) == TRUE) {
			setvar(VAR_BUG_CONTEST_PRIZE, ITEM_NONE)
		} elif (var(VAR_TEST) <= value(5)) {
		} else { ##
		#}
// >
		< // >=
		> //#
		>= #
		=
		!
		/
		&&&
		|||
		do
		break
		global
		continue
		[]
		switch
		0x5ABCDEF
		0435
		-23
		case: default
		while
		defeated
		text
		poryswitch
		const
		movement
		mapscripts
		*
		format
		("Hello\n"
		"I'm glad to sée$")
		ascii "Regular"braille"WithType"
		raw RawTest `
	step`
	>
		mart
		"multiline text
		string"
	moves
		"trailing comment\n" // this is comment
		"works correctly")";

    struct test {
        Type expectedType;
        std::string expectedLiteral;
        int expectedLine;
        int expectedCharStart;
        int expectedUtf8CharStart;
        int expectedLineEnd;
        int expectedCharEnd;
        int expectedUtf8CharEnd;
    };
    std::vector<test> tests = {
        {SCRIPT, "script", 1, 0, 0, 1, 6, 6},
        {LPAREN, "(", 1, 6, 6, 1, 7, 7},
        {LOCAL, "local", 1, 7, 7, 1, 12, 12},
        {RPAREN, ")", 1, 12, 12, 1, 13, 13},
        {IDENT, "BugContestOfficer_EnterContest_23", 1, 14, 14, 1, 47, 47},
        {LBRACE, "{", 2, 0, 0, 2, 1, 1},
        {IF, "if", 3, 1, 1, 3, 3, 3},
        {LPAREN, "(", 3, 4, 4, 3, 5, 5},
        {VAR, "var", 3, 5, 5, 3, 8, 8},
        {LPAREN, "(", 3, 8, 8, 3, 9, 9},
        {IDENT, "VAR_BUG_CONTEST_PRIZE", 3, 9, 9, 3, 30, 30},
        {RPAREN, ")", 3, 30, 30, 3, 31, 31},
        {NEQ, "!=", 3, 32, 32, 3, 34, 34},
        {IDENT, "ITEM_NONE", 3, 35, 35, 3, 44, 44},
        {RPAREN, ")", 3, 44, 44, 3, 45, 45},
        {LBRACE, "{", 3, 46, 46, 3, 47, 47},
        {IDENT, "giveitém_std", 4, 2, 2, 4, 15, 14},
        {LPAREN, "(", 4, 15, 14, 4, 16, 15},
        {IDENT, "VAR_BUG_CONTEST_PRIZE", 4, 16, 15, 4, 37, 36},
        {RPAREN, ")", 4, 37, 36, 4, 38, 37},
        {IF, "if", 5, 2, 2, 5, 4, 4},
        {LPAREN, "(", 5, 5, 5, 5, 6, 6},
        {FLAG, "flag", 5, 6, 6, 5, 10, 10},
        {LPAREN, "(", 5, 10, 10, 5, 11, 11},
        {IDENT, "FLAG_TEST", 5, 11, 11, 5, 20, 20},
        {RPAREN, ")", 5, 20, 20, 5, 21, 21},
        {EQ, "==", 5, 22, 22, 5, 24, 24},
        {TRUE, "TRUE", 5, 25, 25, 5, 29, 29},
        {RPAREN, ")", 5, 29, 29, 5, 30, 30},
        {LBRACE, "{", 5, 31, 31, 5, 32, 32},
        {IDENT, "setvar", 6, 3, 3, 6, 9, 9},
        {LPAREN, "(", 6, 9, 9, 6, 10, 10},
        {IDENT, "VAR_BUG_CONTEST_PRIZE", 6, 10, 10, 6, 31, 31},
        {COMMA, ",", 6, 31, 31, 6, 32, 32},
        {IDENT, "ITEM_NONE", 6, 33, 33, 6, 42, 42},
        {RPAREN, ")", 6, 42, 42, 6, 43, 43},
        {RBRACE, "}", 7, 2, 2, 7, 3, 3},
        {ELSEIF, "elif", 7, 4, 4, 7, 8, 8},
        {LPAREN, "(", 7, 9, 9, 7, 10, 10},
        {VAR, "var", 7, 10, 10, 7, 13, 13},
        {LPAREN, "(", 7, 13, 13, 7, 14, 14},
        {IDENT, "VAR_TEST", 7, 14, 14, 7, 22, 22},
        {RPAREN, ")", 7, 22, 22, 7, 23, 23},
        {LTE, "<=", 7, 24, 24, 7, 26, 26},
        {VALUE, "value", 7, 27, 27, 7, 32, 32},
        {LPAREN, "(", 7, 32, 32, 7, 33, 33},
        {INT, "5", 7, 33, 33, 7, 34, 34},
        {RPAREN, ")", 7, 34, 34, 7, 35, 35},
        {RPAREN, ")", 7, 35, 35, 7, 36, 36},
        {LBRACE, "{", 7, 37, 37, 7, 38, 38},
        {RBRACE, "}", 8, 2, 2, 8, 3, 3},
        {ELSE, "else", 8, 4, 4, 8, 8, 8},
        {LBRACE, "{", 8, 9, 9, 8, 10, 10},
        {LT, "<", 11, 2, 2, 11, 3, 3},
        {GT, ">", 12, 2, 2, 12, 3, 3},
        {GTE, ">=", 13, 2, 2, 13, 4, 4},
        {ASSIGN, "=", 14, 2, 2, 14, 3, 3},
        {NOT, "!", 15, 2, 2, 15, 3, 3},
        {ILLEGAL, "/", 16, 2, 2, 16, 3, 3},
        {AND, "&&", 17, 2, 2, 17, 4, 4},
        {ILLEGAL, "&", 17, 4, 4, 17, 5, 5},
        {OR, "||", 18, 2, 2, 18, 4, 4},
        {ILLEGAL, "|", 18, 4, 4, 18, 5, 5},
        {DO, "do", 19, 2, 2, 19, 4, 4},
        {BREAK, "break", 20, 2, 2, 20, 7, 7},
        {GLOBAL, "global", 21, 2, 2, 21, 8, 8},
        {CONTINUE, "continue", 22, 2, 2, 22, 10, 10},
        {LBRACKET, "[", 23, 2, 2, 23, 3, 3},
        {RBRACKET, "]", 23, 3, 3, 23, 4, 4},
        {SWITCH, "switch", 24, 2, 2, 24, 8, 8},
        {INT, "0x5ABCDEF", 25, 2, 2, 25, 11, 11},
        {INT, "0435", 26, 2, 2, 26, 6, 6},
        {INT, "-23", 27, 2, 2, 27, 5, 5},
        {CASE, "case", 28, 2, 2, 28, 6, 6},
        {COLON, ":", 28, 6, 6, 28, 7, 7},
        {DEFAULT, "default", 28, 8, 8, 28, 15, 15},
        {WHILE, "while", 29, 2, 2, 29, 7, 7},
        {DEFEATED, "defeated", 30, 2, 2, 30, 10, 10},
        {TEXT, "text", 31, 2, 2, 31, 6, 6},
        {PORYSWITCH, "poryswitch", 32, 2, 2, 32, 12, 12},
        {CONST, "const", 33, 2, 2, 33, 7, 7},
        {MOVEMENT, "movement", 34, 2, 2, 34, 10, 10},
        {MAPSCRIPTS, "mapscripts", 35, 2, 2, 35, 12, 12},
        {MUL, "*", 36, 2, 2, 36, 3, 3},
        {FORMAT, "format", 37, 2, 2, 37, 8, 8},
        {LPAREN, "(", 38, 2, 2, 38, 3, 3},
        {STRING, "Hello\\n\nI'm glad to sée$", 38, 3, 3, 39, 21, 20},
        {RPAREN, ")", 39, 21, 20, 39, 22, 21},
        {IDENT, "ascii", 40, 2, 2, 40, 7, 7},
        {STRING, "Regular", 40, 8, 8, 40, 17, 17},
        {STRINGTYPE, "braille", 40, 17, 17, 40, 24, 24},
        {STRING, "WithType", 40, 24, 24, 40, 34, 34},
        {RAW, "raw", 41, 2, 2, 41, 5, 5},
        {IDENT, "RawTest", 41, 6, 6, 41, 13, 13},
        {RAWSTRING, "\n\tstep", 41, 14, 14, 42, 6, 6},
        {GT, ">", 43, 1, 1, 43, 2, 2},
        {MART, "mart", 44, 2, 2, 44, 6, 6},
        {AUTOSTRING, "multiline text\\n\nstring", 45, 2, 2, 46, 9, 9},
        {MOVES, "moves", 47, 1, 1, 47, 6, 6},
        {STRING, "trailing comment\\n\nworks correctly", 48, 2, 2, 49, 19, 19},
        {EOF_TOKEN, "", 49, 19, 19, 49, 19, 19},
    };

    Lexer l(input);

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        Token tok = l.NextToken();

        CHECK(tok.Type == tt.expectedType);
        CHECK(tok.Literal == tt.expectedLiteral);
        CHECK(tok.LineNumber == tt.expectedLine);
        CHECK(tok.StartCharIndex == tt.expectedCharStart);
        CHECK(tok.StartUtf8CharIndex == tt.expectedUtf8CharStart);
        CHECK(tok.EndLineNumber == tt.expectedLineEnd);
        CHECK(tok.EndCharIndex == tt.expectedCharEnd);
        CHECK(tok.EndUtf8CharIndex == tt.expectedUtf8CharEnd);
    }
}

TEST_CASE("TestEOFPosition")
{
    struct test {
        std::string name;
        std::string input;
        int expectedLine;
        int expectedCharIndex;
        int expectedUtf8CharIndex;
    };
    std::vector<test> tests = {
        {"empty input", "", 1, 0, 0},
        {"no trailing newline", "sée", 1, 4, 3},
        {"trailing newline", "sée\n", 2, 0, 0},
        {"trailing CRLF", "sée\r\n", 2, 0, 0},
        {"only newlines", "\n\n", 3, 0, 0},
    };

    for (const test& tt : tests) {
        CAPTURE(tt.name);
        Lexer l(tt.input);
        Token tok = l.NextToken();
        while (tok.Type != EOF_TOKEN) {
            tok = l.NextToken();
        }

        CHECK(tok.LineNumber == tt.expectedLine);
        CHECK(tok.EndLineNumber == tt.expectedLine);
        CHECK(tok.StartCharIndex == tt.expectedCharIndex);
        CHECK(tok.EndCharIndex == tt.expectedCharIndex);
        CHECK(tok.StartUtf8CharIndex == tt.expectedUtf8CharIndex);
        CHECK(tok.EndUtf8CharIndex == tt.expectedUtf8CharIndex);
    }
}

// An unterminated string that runs to the end of the input ends where the
// EOF token starts.
TEST_CASE("TestUnterminatedStringEndPosition")
{
    struct test {
        std::string name;
        std::string input;
        Type expectedType;
        int expectedLineEnd;
        int expectedCharEnd;
        int expectedUtf8CharEnd;
    };
    std::vector<test> tests = {
        {"string", "\"sée\n", STRING, 2, 0, 0},
        {"raw string", "`sée\n", RAWSTRING, 2, 0, 0},
    };

    for (const test& tt : tests) {
        CAPTURE(tt.name);
        Lexer l(tt.input);
        Token tok = l.NextToken();

        CHECK(tok.Type == tt.expectedType);
        CHECK(tok.EndLineNumber == tt.expectedLineEnd);
        CHECK(tok.EndCharIndex == tt.expectedCharEnd);
        CHECK(tok.EndUtf8CharIndex == tt.expectedUtf8CharEnd);
    }
}

// Raw strings and numbers end right after their last character, whatever
// comes before or after them. Each case checks the first token of the
// expected type.
TEST_CASE("TestTokenEndPosition")
{
    struct test {
        std::string name;
        std::string input;
        Type expectedType;
        std::string expectedLiteral;
        int expectedLineEnd;
        int expectedCharEnd;
        int expectedUtf8CharEnd;
    };
    std::vector<test> tests = {
        {"raw string then space", "`a` x", RAWSTRING, "a", 1, 3, 3},
        {"raw string then multi-byte char", "`a`é", RAWSTRING, "a", 1, 3, 3},
        {"raw string at end of input", "`a`", RAWSTRING, "a", 1, 3, 3},
        {"raw string then newline", "`a`\nx", RAWSTRING, "a", 1, 3, 3},
        {"raw string then CRLF", "`a`\r\nx", RAWSTRING, "a", 1, 3, 3},
        {"empty raw string", "``x", RAWSTRING, "", 1, 2, 2},
        {"multi-line raw string", "`a\nbé`é", RAWSTRING, "a\nbé", 2, 4, 3},
        {"zero at end of input", "0", INT, "0", 1, 1, 1},
        {"leading zero at end of input", "05", INT, "05", 1, 2, 2},
        {"leading zero then multi-byte char", "05é", INT, "05", 1, 2, 2},
        {"leading zero then letter", "0abc", INT, "0", 1, 1, 1},
        {"hex at end of input", "0x1F", INT, "0x1F", 1, 4, 4},
        {"hex then multi-byte char", "0x1Fé", INT, "0x1F", 1, 4, 4},
        {"hex without digits", "0x", INT, "0x", 1, 2, 2},
        {"hex after newline", "\n0x1F", INT, "0x1F", 2, 4, 4},
        {"hex after multi-byte char", "é 0x1F", INT, "0x1F", 1, 7, 6},
    };

    for (const test& tt : tests) {
        CAPTURE(tt.name);
        Lexer l(tt.input);
        Token tok = l.NextToken();
        while (tok.Type != tt.expectedType && tok.Type != EOF_TOKEN) {
            tok = l.NextToken();
        }

        CHECK(tok.Type == tt.expectedType);
        CHECK(tok.Literal == tt.expectedLiteral);
        CHECK(tok.EndLineNumber == tt.expectedLineEnd);
        CHECK(tok.EndCharIndex == tt.expectedCharEnd);
        CHECK(tok.EndUtf8CharIndex == tt.expectedUtf8CharEnd);
    }
}

TEST_CASE("TestMultiLineString")
{
    struct test {
        std::string name;
        std::string input;
        Type expectedType;
        std::string expectedLiteral;
    };
    std::vector<test> tests = {
        {
            "single line string",
            R"("Hello world")",
            STRING,
            "Hello world",
        },
        {
            "multi-line string with first newline",
            R"("Hello
world")",
            AUTOSTRING,
            "Hello\\n\nworld",
        },
        {
            "multi-line string with multiple newlines",
            R"("Line one
Line two
Line three
Line four")",
            AUTOSTRING,
            "Line one\\n\nLine two\\l\nLine three\\l\nLine four",
        },
        {
            "multi-line string with paragraph break",
            R"("First paragraph

Second paragraph")",
            AUTOSTRING,
            "First paragraph\\p\nSecond paragraph",
        },
        {
            "multi-line string with paragraph and subsequent lines",
            R"("First line
Second line

New paragraph
Another line")",
            AUTOSTRING,
            "First line\\n\nSecond line\\p\nNew paragraph\\n\nAnother line",
        },
        {
            "multi-line string with indentation stripping",
            R"("First line
            Second line
            Third line")",
            AUTOSTRING,
            "First line\\n\nSecond line\\l\nThird line",
        },
        {
            "multi-line string with apostrophes",
            R"("I'm happy and it's great
            don't you think?")",
            AUTOSTRING,
            "I'm happy and it's great\\n\ndon't you think?",
        },
        {
            "complex multi-line string",
            R"("This is the first line, and
 now we are on the second line, and
 now we are onto the third line.


 This is a new paragraph
 and here is another line.")",
            AUTOSTRING,
            "This is the first line, and\\n\nnow we are on the second line, and\\l\nnow we are onto the third line.\\p\nThis is a new paragraph\\n\nand here is another line.",
        },
        {
            "blank line with whitespace on it",
            "\"The first line\n        The last line\n            \n        Should be new paragraph\"",
            AUTOSTRING,
            "The first line\\n\nThe last line\\p\nShould be new paragraph",
        },
    };

    for (const test& tt : tests) {
        CAPTURE(tt.name);
        Lexer l(tt.input);
        Token tok = l.NextToken();

        CHECK(tok.Type == tt.expectedType);
        CHECK(tok.Literal == tt.expectedLiteral);
    }
}

TEST_CASE("TestMultiLineStringWithStringType")
{
    std::string input = R"(ascii"Hello
world")";

    Lexer l(input);

    Token tok = l.NextToken();
    CHECK(tok.Type == STRINGTYPE);
    CHECK(tok.Literal == "ascii");

    tok = l.NextToken();
    CHECK(tok.Type == AUTOSTRING);
    std::string expectedLiteral = "Hello\\n\nworld";
    CHECK(tok.Literal == expectedLiteral);
}

// Go panics when it reads the invalid byte.
TEST_CASE("InvalidUtf8")
{
    CHECK_THROWS_WITH_AS(Lexer("\xff"), "Unable to parse invalid UTF-8 character on line 1 and character 0", std::runtime_error);

    // The position counts bytes, not characters.
    CHECK_THROWS_WITH_AS(Lexer("é\xff"), "Unable to parse invalid UTF-8 character on line 1 and character 2", std::runtime_error);
    CHECK_THROWS_WITH_AS(Lexer("ab\nc\xff"), "Unable to parse invalid UTF-8 character on line 2 and character 1", std::runtime_error);

    // A valid U+FFFD is rejected too.
    CHECK_THROWS_WITH_AS(Lexer("\uFFFD"), "Unable to parse invalid UTF-8 character on line 1 and character 0", std::runtime_error);

    // A cut-off character
    CHECK_THROWS_WITH_AS(Lexer("a\xe6\x97"), "Unable to parse invalid UTF-8 character on line 1 and character 1", std::runtime_error);
}

// The whole input is checked first. Go only finds an invalid byte when it gets there,
// so it can report an earlier syntax error instead, or stop at a NUL byte.
TEST_CASE("InvalidUtf8 comes first")
{
    CHECK_THROWS_WITH_AS(Lexer("script {\n}\nscript B {\n}\n\xff"), "Unable to parse invalid UTF-8 character on line 5 and character 0", std::runtime_error);
    CHECK_THROWS_WITH_AS(Lexer(std::string("a\0\xff", 3)), "Unable to parse invalid UTF-8 character on line 1 and character 2", std::runtime_error);
}

// Nothing in the Go tests checks OriginalLines. The expected values come from
// running the Go lexer with Go 1.19.13.
TEST_CASE("OriginalLines")
{
    struct test {
        std::string name;
        std::string input;
        std::vector<SourceLinePosition> expectedLines;
    };
    std::vector<test> tests = {
        {"single-line string", "\"One\"", {
            {1, 1, 1, 4, 4},
        }},
        {"paragraph breaks", "\"One\n  Two\n \t\n    Three\n\nFour\"", {
            {1, 1, 1, 4, 4},
            {2, 2, 2, 5, 5},
            {4, 4, 4, 9, 9},
            {6, 0, 0, 4, 4},
        }},
        {"empty strings", "\"\" \"\"", {
            {1, 1, 1, 1, 1},
            {1, 4, 4, 4, 4},
        }},
        {"adjacent strings", "\"One\\n\" // comment\n\t\"Two\"", {
            {1, 1, 1, 6, 6},
            {2, 2, 2, 5, 5},
        }},
        {"string type", "ascii\"One\nTwo\"", {
            {1, 6, 6, 9, 9},
            {2, 0, 0, 3, 3},
        }},
        {"CRLF", "\"One\r\nTwo\r\n\r\nThree\"", {
            {1, 1, 1, 4, 4},
            {2, 0, 0, 3, 3},
            {4, 0, 0, 5, 5},
        }},
        {"multi-byte chars", "é \"sée\n  né\" \"é\"", {
            {1, 4, 3, 8, 6},
            {2, 2, 2, 5, 4},
            {2, 8, 7, 10, 8},
        }},
        {"lone CR", "\"é\rTwo\"", {
            {1, 1, 1, 3, 2},
            {1, 4, 3, 7, 6},
        }},
        {"closing quote on its own line", "\"One\nTwo\n\"", {
            {1, 1, 1, 4, 4},
            {2, 0, 0, 3, 3},
            {2, 0, 0, 3, 3},
        }},
        {"unterminated", "\"One\nTwo\n", {
            {1, 1, 1, 4, 4},
            {2, 0, 0, 3, 3},
            {2, 0, 0, 3, 3},
        }},
    };

    for (const test& tt : tests) {
        CAPTURE(tt.name);
        Lexer l(tt.input);
        Token tok = l.NextToken();
        while (!IsStringLikeToken(tok.Type) && tok.Type != EOF_TOKEN) {
            tok = l.NextToken();
        }

        REQUIRE(tok.OriginalLines.size() == tt.expectedLines.size());
        for (int i = 0; i < int(tt.expectedLines.size()); i++) {
            CAPTURE(i);
            CHECK(tok.OriginalLines[i].Line == tt.expectedLines[i].Line);
            CHECK(tok.OriginalLines[i].StartChar == tt.expectedLines[i].StartChar);
            CHECK(tok.OriginalLines[i].StartUtf8Char == tt.expectedLines[i].StartUtf8Char);
            CHECK(tok.OriginalLines[i].EndChar == tt.expectedLines[i].EndChar);
            CHECK(tok.OriginalLines[i].EndUtf8Char == tt.expectedLines[i].EndUtf8Char);
        }
    }
}

static void checkTokens(const std::vector<tokensTest>& tests)
{
    for (const tokensTest& tt : tests) {
        CAPTURE(tt.name);
        Lexer l(tt.input);
        for (int i = 0; i < int(tt.expectedTokens.size()); i++) {
            const expectedToken& expected = tt.expectedTokens[i];
            CAPTURE(i);
            Token tok = l.NextToken();

            CHECK(tok.Type == expected.Type);
            CHECK(tok.Literal == expected.Literal);
            CHECK(tok.LineNumber == expected.LineNumber);
            CHECK(tok.StartCharIndex == expected.StartCharIndex);
            CHECK(tok.StartUtf8CharIndex == expected.StartUtf8CharIndex);
            CHECK(tok.EndLineNumber == expected.EndLineNumber);
            CHECK(tok.EndCharIndex == expected.EndCharIndex);
            CHECK(tok.EndUtf8CharIndex == expected.EndUtf8CharIndex);
        }
    }
}

// Positions the Go tests miss. The expected values come from running the Go
// lexer with Go 1.19.13.
TEST_CASE("TokenPositions")
{
    checkTokens({
        {"operators after multi-byte char", "é== != <= >= && || *", {
            {IDENT, "é", 1, 0, 0, 1, 2, 1},
            {EQ, "==", 1, 2, 1, 1, 4, 3},
            {NEQ, "!=", 1, 5, 4, 1, 7, 6},
            {LTE, "<=", 1, 8, 7, 1, 10, 9},
            {GTE, ">=", 1, 11, 10, 1, 13, 12},
            {AND, "&&", 1, 14, 13, 1, 16, 15},
            {OR, "||", 1, 17, 16, 1, 19, 18},
            {MUL, "*", 1, 20, 19, 1, 21, 20},
            {EOF_TOKEN, "", 1, 21, 20, 1, 21, 20},
            {EOF_TOKEN, "", 1, 21, 20, 1, 21, 20},
        }},
        {"single-char tokens after multi-byte char", "é = ! < > & | ( ) [ ] { } , :", {
            {IDENT, "é", 1, 0, 0, 1, 2, 1},
            {ASSIGN, "=", 1, 3, 2, 1, 4, 3},
            {NOT, "!", 1, 5, 4, 1, 6, 5},
            {LT, "<", 1, 7, 6, 1, 8, 7},
            {GT, ">", 1, 9, 8, 1, 10, 9},
            {ILLEGAL, "&", 1, 11, 10, 1, 12, 11},
            {ILLEGAL, "|", 1, 13, 12, 1, 14, 13},
            {LPAREN, "(", 1, 15, 14, 1, 16, 15},
            {RPAREN, ")", 1, 17, 16, 1, 18, 17},
            {LBRACKET, "[", 1, 19, 18, 1, 20, 19},
            {RBRACKET, "]", 1, 21, 20, 1, 22, 21},
            {LBRACE, "{", 1, 23, 22, 1, 24, 23},
            {RBRACE, "}", 1, 25, 24, 1, 26, 25},
            {COMMA, ",", 1, 27, 26, 1, 28, 27},
            {COLON, ":", 1, 29, 28, 1, 30, 29},
            {EOF_TOKEN, "", 1, 30, 29, 1, 30, 29},
            {EOF_TOKEN, "", 1, 30, 29, 1, 30, 29},
        }},
        {"literals after multi-byte char", "é `é` \"é\" 5 05 -5 0x5 b\"é\" c", {
            {IDENT, "é", 1, 0, 0, 1, 2, 1},
            {RAWSTRING, "é", 1, 3, 2, 1, 7, 5},
            {STRING, "é", 1, 8, 6, 1, 12, 9},
            {INT, "5", 1, 13, 10, 1, 14, 11},
            {INT, "05", 1, 15, 12, 1, 17, 14},
            {INT, "-5", 1, 18, 15, 1, 20, 17},
            {INT, "0x5", 1, 21, 18, 1, 24, 21},
            {STRINGTYPE, "b", 1, 25, 22, 1, 26, 23},
            {STRING, "é", 1, 26, 23, 1, 30, 26},
            {IDENT, "c", 1, 31, 27, 1, 32, 28},
            {EOF_TOKEN, "", 1, 32, 28, 1, 32, 28},
            {EOF_TOKEN, "", 1, 32, 28, 1, 32, 28},
        }},
        {"start of line", "aé\nb\n1\n-1\n\"c\"\n`d`\n0\n==", {
            {IDENT, "aé", 1, 0, 0, 1, 3, 2},
            {IDENT, "b", 2, 0, 0, 2, 1, 1},
            {INT, "1", 3, 0, 0, 3, 1, 1},
            {INT, "-1", 4, 0, 0, 4, 2, 2},
            {STRING, "c", 5, 0, 0, 5, 3, 3},
            {RAWSTRING, "d", 6, 0, 0, 6, 3, 3},
            {INT, "0", 7, 0, 0, 7, 1, 1},
            {EQ, "==", 8, 0, 0, 8, 2, 2},
            {EOF_TOKEN, "", 8, 2, 2, 8, 2, 2},
            {EOF_TOKEN, "", 8, 2, 2, 8, 2, 2},
        }},
        {"multi-line literals", "é \"é\né\" `é\né` b", {
            {IDENT, "é", 1, 0, 0, 1, 2, 1},
            {AUTOSTRING, "é\\n\né", 1, 3, 2, 2, 3, 2},
            {RAWSTRING, "é\né", 2, 4, 3, 3, 3, 2},
            {IDENT, "b", 3, 4, 3, 3, 5, 4},
            {EOF_TOKEN, "", 3, 5, 4, 3, 5, 4},
            {EOF_TOKEN, "", 3, 5, 4, 3, 5, 4},
        }},
        {"comments", "é # é\né // é\nb", {
            {IDENT, "é", 1, 0, 0, 1, 2, 1},
            {IDENT, "é", 2, 0, 0, 2, 2, 1},
            {IDENT, "b", 3, 0, 0, 3, 1, 1},
            {EOF_TOKEN, "", 3, 1, 1, 3, 1, 1},
            {EOF_TOKEN, "", 3, 1, 1, 3, 1, 1},
        }},
        {"minus without digit", "é - 5 -a", {
            {IDENT, "é", 1, 0, 0, 1, 2, 1},
            {ILLEGAL, "-", 1, 3, 2, 1, 4, 3},
            {INT, "5", 1, 5, 4, 1, 6, 5},
            {ILLEGAL, "-", 1, 7, 6, 1, 8, 7},
            {IDENT, "a", 1, 8, 7, 1, 9, 8},
            {EOF_TOKEN, "", 1, 9, 8, 1, 9, 8},
            {EOF_TOKEN, "", 1, 9, 8, 1, 9, 8},
        }},
        {"raw string right-trim", "` a \t\r\n\v\f`b", {
            {RAWSTRING, " a", 1, 0, 0, 2, 3, 3},
            {IDENT, "b", 2, 3, 3, 2, 4, 4},
            {EOF_TOKEN, "", 2, 4, 4, 2, 4, 4},
            {EOF_TOKEN, "", 2, 4, 4, 2, 4, 4},
        }},
    });
}

// These results look wrong but are deliberate: they are what the Go lexer
// gives (run with Go 1.19.13), and the port keeps them. Do not "fix" them.
TEST_CASE("DeliberateOddities")
{
    checkTokens({
        {"NUL", std::string("a\0b", 3), {
            {IDENT, "a", 1, 0, 0, 1, 1, 1},
            {EOF_TOKEN, "", 1, 2, 2, 1, 2, 2},
            {IDENT, "b", 1, 2, 2, 1, 3, 3},
            {EOF_TOKEN, "", 1, 3, 3, 1, 3, 3},
            {EOF_TOKEN, "", 1, 3, 3, 1, 3, 3},
        }},
        {"NUL in comment", std::string("a # b\0c\nd", 9), {
            {IDENT, "a", 1, 0, 0, 1, 1, 1},
            {IDENT, "c", 1, 6, 6, 1, 7, 7},
            {IDENT, "d", 2, 0, 0, 2, 1, 1},
            {EOF_TOKEN, "", 2, 1, 1, 2, 1, 1},
            {EOF_TOKEN, "", 2, 1, 1, 2, 1, 1},
        }},
        {"NUL in string", std::string("\"a\0b\" c", 7), {
            {STRING, "a", 1, 0, 0, 1, 3, 3},
            {STRINGTYPE, "b", 1, 3, 3, 1, 4, 4},
            {STRING, " c", 1, 4, 4, 1, 7, 7},
            {EOF_TOKEN, "", 1, 7, 7, 1, 7, 7},
            {EOF_TOKEN, "", 1, 7, 7, 1, 7, 7},
        }},
        {"NUL in raw string", std::string("`a\0b` c", 7), {
            {RAWSTRING, "a", 1, 0, 0, 1, 3, 3},
            {IDENT, "b", 1, 3, 3, 1, 4, 4},
            {RAWSTRING, " c", 1, 4, 4, 1, 7, 7},
            {EOF_TOKEN, "", 1, 7, 7, 1, 7, 7},
            {EOF_TOKEN, "", 1, 7, 7, 1, 7, 7},
        }},
        {"lone CR", "a\rb", {
            {IDENT, "a", 1, 0, 0, 1, 1, 1},
            {IDENT, "b", 1, 2, 2, 1, 3, 3},
            {EOF_TOKEN, "", 1, 3, 3, 1, 3, 3},
            {EOF_TOKEN, "", 1, 3, 3, 1, 3, 3},
        }},
        {"lone CR in string", "\"a\rb\" c", {
            {AUTOSTRING, "a\\n\nb", 1, 0, 0, 1, 5, 5},
            {IDENT, "c", 1, 6, 6, 1, 7, 7},
            {EOF_TOKEN, "", 1, 7, 7, 1, 7, 7},
            {EOF_TOKEN, "", 1, 7, 7, 1, 7, 7},
        }},
    });
}

// Go only allows Unicode letters and digits in an identifier, takes any Unicode digit as a
// number, and trims any Unicode space from the end of a raw string.
TEST_CASE("NonAsciiCharacters")
{
    checkTokens({
        {"symbols", "é 😀 b♀=1", {
            {IDENT, "é", 1, 0, 0, 1, 2, 1},
            {IDENT, "😀", 1, 3, 2, 1, 7, 3},
            {IDENT, "b♀", 1, 8, 4, 1, 12, 6},
            {ASSIGN, "=", 1, 12, 6, 1, 13, 7},
            {INT, "1", 1, 13, 7, 1, 14, 8},
            {EOF_TOKEN, "", 1, 14, 8, 1, 14, 8},
        }},
        {"symbol before a string", "😀\"é\"", {
            {STRINGTYPE, "😀", 1, 0, 0, 1, 4, 1},
            {STRING, "é", 1, 4, 1, 1, 8, 4},
            {EOF_TOKEN, "", 1, 8, 4, 1, 8, 4},
        }},
        {"digits", "٣ -٣ 0٣ a٣", {
            {IDENT, "٣", 1, 0, 0, 1, 2, 1},
            {ILLEGAL, "-", 1, 3, 2, 1, 4, 3},
            {IDENT, "٣", 1, 4, 3, 1, 6, 4},
            {INT, "0", 1, 7, 5, 1, 8, 6},
            {IDENT, "٣", 1, 8, 6, 1, 10, 7},
            {IDENT, "a٣", 1, 11, 8, 1, 14, 10},
            {EOF_TOKEN, "", 1, 14, 10, 1, 14, 10},
        }},
        {"space at the end of a raw string", "`é\u2003 `", {
            {RAWSTRING, "é\u2003", 1, 0, 0, 1, 8, 5},
            {EOF_TOKEN, "", 1, 8, 5, 1, 8, 5},
        }},
    });
}

// As in Go, these are never part of an identifier, but Go gives them the wrong
// StartCharIndex.
TEST_CASE("InvisibleCharacters")
{
    checkTokens({
        {"at the start of a statement", "é\n\u00a0lock\n\u3000\u200block", {
            {IDENT, "é", 1, 0, 0, 1, 2, 1},
            {ILLEGAL, "\u00a0", 2, 0, 0, 2, 2, 1},
            {IDENT, "lock", 2, 2, 1, 2, 6, 5},
            {ILLEGAL, "\u3000", 3, 0, 0, 3, 3, 1},
            {ILLEGAL, "\u200b", 3, 3, 1, 3, 6, 2},
            {IDENT, "lock", 3, 6, 2, 3, 10, 6},
            {EOF_TOKEN, "", 3, 10, 6, 3, 10, 6},
        }},
        {"after an identifier", "é♀\u0085\nend\u2028b1\u00a0", {
            {IDENT, "é♀", 1, 0, 0, 1, 5, 2},
            {ILLEGAL, "\u0085", 1, 5, 2, 1, 7, 3},
            {IDENT, "end", 2, 0, 0, 2, 3, 3},
            {ILLEGAL, "\u2028", 2, 3, 3, 2, 6, 4},
            {IDENT, "b1", 2, 6, 4, 2, 8, 6},
            {ILLEGAL, "\u00a0", 2, 8, 6, 2, 10, 7},
            {EOF_TOKEN, "", 2, 10, 7, 2, 10, 7},
        }},
        {"before a string", "ascii\u2060\"\u00a0\"", {
            {IDENT, "ascii", 1, 0, 0, 1, 5, 5},
            {ILLEGAL, "\u2060", 1, 5, 5, 1, 8, 6},
            {STRING, "\u00a0", 1, 8, 6, 1, 12, 9},
            {EOF_TOKEN, "", 1, 12, 9, 1, 12, 9},
        }},
    });

    for (const std::string& ch : std::vector<std::string>{"\u0085", "\u00a0", "\u1680", "\u2000", "\u200a", "\u200b", "\u200d", "\u2028", "\u2029", "\u202f", "\u205f", "\u2060", "\u3000", "\ufeff"}) {
        CAPTURE(ch);
        Token tok = Lexer(ch + "a").NextToken();
        CHECK(tok.Type == ILLEGAL);
        CHECK(tok.Literal == ch);
    }
    // Their neighbours, and characters that share bytes with them
    for (const std::string& ch : std::vector<std::string>{"¡", "\u200e", "\u2010", "\u2027", "\u2030", "\u205e", "\u2061", "、", "\ufefe", "‰", "〠", "😀"}) {
        CAPTURE(ch);
        Token tok = Lexer("a" + ch + "b").NextToken();
        CHECK(tok.Type == IDENT);
        CHECK(tok.Literal == "a" + ch + "b");
    }
}

}  // namespace poryscript
