#include <exception>
#include <optional>
#include <string>
#include <vector>

#include "doctest.h"

#include "parse_error.h"
#include "token.h"

namespace poryscript {

// The expected values come from running the real package with Go 1.19.13.

// Every position is different, so that a mixed-up field fails.
static const Token tok1 = {IDENT, "first", 11, 12, 13, 14, 15, 16, {}};
static const Token tok2 = {IDENT, "second", 21, 22, 23, 24, 25, 26, {}};

TEST_CASE("ParseError")
{
    struct test {
        std::string name;
        ParseError err;
        int LineNumberStart;
        int LineNumberEnd;
        int CharStart;
        int Utf8CharStart;
        int CharEnd;
        int Utf8CharEnd;
        std::string Message;
        std::string what;
    };
    std::vector<test> tests = {
        {"one token", NewParseError(tok1, "missing name"), 11, 14, 12, 13, 15, 16, "missing name", "line 11: missing name"},
        {"range", NewRangeParseError(tok1, tok2, "missing '}'"), 11, 24, 12, 13, 25, 26, "missing '}'", "line 11: missing '}'"},
        {"percent signs", NewParseError(tok2, "100% %s %d %%"), 21, 24, 22, 23, 25, 26, "100% %s %d %%", "line 21: 100% %s %d %%"},
        {"empty message", NewRangeParseError(tok2, tok1, ""), 21, 14, 22, 23, 15, 16, "", "line 21: "},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.name);
        CHECK(tt.err.LineNumberStart == tt.LineNumberStart);
        CHECK(tt.err.LineNumberEnd == tt.LineNumberEnd);
        CHECK(tt.err.CharStart == tt.CharStart);
        CHECK(tt.err.Utf8CharStart == tt.Utf8CharStart);
        CHECK(tt.err.CharEnd == tt.CharEnd);
        CHECK(tt.err.Utf8CharEnd == tt.Utf8CharEnd);
        CHECK(tt.err.Message == tt.Message);
        CHECK(std::string(tt.err.what()) == tt.what);
    }
}

TEST_CASE("ParseErrorOutlivesItsInputs")
{
    std::optional<ParseError> copied;
    {
        Token tok = tok1;
        std::string message = "a message too long for the small string optimization";
        ParseError original = NewParseError(tok, message);
        copied = original;
    }
    CHECK(copied->Message == "a message too long for the small string optimization");
    CHECK(std::string(copied->what()) == "line 11: a message too long for the small string optimization");
}

TEST_CASE("ThrowParseError")
{
    // The parser returns its error this way from expectPeek.
    std::optional<ParseError> err = NewRangeParseError(tok1, tok2, "missing name");
    REQUIRE(err.has_value());
    CHECK_THROWS_WITH_AS(throw *err, "line 11: missing name", ParseError);
    CHECK_THROWS_WITH_AS(throw *err, "line 11: missing name", std::exception);
    try {
        throw *err;
    } catch (const ParseError& e) {
        CHECK(e.LineNumberStart == 11);
        CHECK(e.Utf8CharEnd == 26);
        CHECK(e.Message == "missing name");
    }
}

}  // namespace poryscript
