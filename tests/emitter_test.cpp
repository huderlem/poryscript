#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "doctest.h"

#include "json11.hpp"

#include "ast.h"
#include "emitter.h"
#include "goutil.h"
#include "lexer.h"
#include "parse_error.h"
#include "parser.h"

namespace poryscript {

// fixtureOptions holds the compiler options set by a case's options.txt.
struct fixtureOptions {
    std::string fontConfigFilepath;
    bool enableLineMarkers = false;
    std::string inputFilepath;
    std::map<std::string, std::string> switches;
};

static std::vector<std::filesystem::directory_entry> readDir(const std::string& dir);
static void runEmitFixture(const std::string& dir);
static fixtureOptions parseFixtureOptions(const std::string& text);
static std::string readFixture(const std::string& dir, const std::string& name);
static void compareOutput(const std::string& name, const std::string& expected, const std::string& result);

// The emitter test cases live in tests/fixtures/emitter, one directory per
// case, so that the Go and C++ implementations are checked against the same
// files. See tests/fixtures/README.md for the layout.
static const std::string fixturesDir = "tests/fixtures/emitter";

TEST_CASE("TestEmitFixtures")
{
    std::vector<std::filesystem::directory_entry> entries = readDir(fixturesDir);
    REQUIRE(entries.size() > 0);
    for (const std::filesystem::directory_entry& entry : entries) {
        std::string name = entry.path().filename().string();
        CAPTURE(name);
        bool isDir = entry.symlink_status().type() == std::filesystem::file_type::directory;
        CHECK_MESSAGE(isDir, "every case must be a directory");
        if (!isDir) {
            continue;
        }
        runEmitFixture(fixturesDir + "/" + name);
    }
}

static std::vector<std::filesystem::directory_entry> readDir(const std::string& dir)
{
    std::vector<std::filesystem::directory_entry> entries;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir)) {
        entries.push_back(entry);
    }
    std::sort(entries.begin(), entries.end());
    return entries;
}

// fixtureFiles are the only files a case directory may contain.
static const std::map<std::string, bool> fixtureFiles = {
    {"input.pory", true},
    {"expected.inc", true},
    {"expected_optimized.inc", true},
    {"options.txt", true},
    {"command_config.json", true},
};

// runEmitFixture compiles a case's input.pory and compares the result with
// expected.inc (unoptimized) and expected_optimized.inc (optimized).
static void runEmitFixture(const std::string& dir)
{
    std::vector<std::filesystem::directory_entry> entries = readDir(dir);
    std::map<std::string, bool> files;
    for (const std::filesystem::directory_entry& entry : entries) {
        std::string name = entry.path().filename().string();
        REQUIRE_MESSAGE(fixtureFiles.count(name) > 0, fmtSprintf("unexpected file %s in case directory", name.c_str()));
        files[name] = true;
    }
    REQUIRE_MESSAGE(files["input.pory"], "case has no input.pory");
    REQUIRE_MESSAGE((files["expected.inc"] || files["expected_optimized.inc"]), "case has neither expected.inc nor expected_optimized.inc");

    CommandConfig commandConfig;
    if (files["command_config.json"]) {
        std::string err;
        json11::Json json = json11::Json::parse(readFixture(dir, "command_config.json"), err);
        REQUIRE_MESSAGE(err.empty(), fmtSprintf("command_config.json: %s", err.c_str()));
        std::tie(commandConfig, err) = CommandConfigFromJson(json);
        REQUIRE_MESSAGE(err.empty(), fmtSprintf("command_config.json: %s", err.c_str()));
    }
    fixtureOptions opts;
    if (files["options.txt"]) {
        opts = parseFixtureOptions(readFixture(dir, "options.txt"));
    }

    Parser p(Lexer(readFixture(dir, "input.pory")), commandConfig, opts.fontConfigFilepath, "", 0, opts.switches);
    std::unique_ptr<Program> program = p.ParseProgram();
    if (files["expected.inc"]) {
        std::string result = Emitter(program.get(), false, opts.enableLineMarkers, opts.inputFilepath).Emit();
        compareOutput("expected.inc", readFixture(dir, "expected.inc"), result);
    }
    if (files["expected_optimized.inc"]) {
        std::string result = Emitter(program.get(), true, opts.enableLineMarkers, opts.inputFilepath).Emit();
        compareOutput("expected_optimized.inc", readFixture(dir, "expected_optimized.inc"), result);
    }
}

// parseFixtureOptions reads options.txt, which has one key=value per line.
// It is strict, so that a typo fails the case instead of being ignored.
static fixtureOptions parseFixtureOptions(const std::string& text)
{
    REQUIRE_MESSAGE(stringsIndex(text, "\r") == -1, "options.txt contains a carriage return; use LF line endings");
    fixtureOptions opts;
    std::map<std::string, bool> seen;
    for (const std::string& line : stringsSplit(text, "\n")) {
        if (line == "") {
            continue;
        }
        CAPTURE(line);
        int i = stringsIndex(line, "=");
        REQUIRE_MESSAGE(i != -1, "options.txt: expected key=value");
        std::string key = line.substr(0, i);
        std::string value = line.substr(i + 1);
        REQUIRE_MESSAGE(value != "", "options.txt: expected key=value");
        if (key != "switch") {
            REQUIRE_MESSAGE(!seen[key], "options.txt: repeated option");
            seen[key] = true;
        }
        if (key == "font_config") {
            // Font config paths in options.txt are relative to the repository root.
            opts.fontConfigFilepath = value;
        } else if (key == "line_markers") {
            REQUIRE_MESSAGE(value == "on", "options.txt: line_markers must be 'on'");
            opts.enableLineMarkers = true;
        } else if (key == "input_file") {
            opts.inputFilepath = value;
        } else if (key == "switch") {
            int j = stringsIndex(value, "=");
            REQUIRE_MESSAGE(j != -1, "options.txt: expected switch=NAME=VALUE");
            std::string name = value.substr(0, j);
            std::string switchValue = value.substr(j + 1);
            REQUIRE_MESSAGE(name != "", "options.txt: expected switch=NAME=VALUE");
            REQUIRE_MESSAGE(opts.switches.count(name) == 0, "options.txt: repeated switch");
            opts.switches[name] = switchValue;
        } else {
            FAIL("options.txt: unknown option");
        }
    }
    return opts;
}

// readFixture returns the exact bytes of a fixture file.
static std::string readFixture(const std::string& dir, const std::string& name)
{
    std::ifstream file(dir + "/" + name, std::ios::binary);
    REQUIRE(file.is_open());
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

// compareOutput reports the first line where the emitted output differs from
// the expected file. The comparison is byte-for-byte.
static void compareOutput(const std::string& name, const std::string& expected, const std::string& result)
{
    if (result == expected) {
        return;
    }
    std::vector<std::string> expectedLines = stringsSplit(expected, "\n");
    std::vector<std::string> resultLines = stringsSplit(result, "\n");
    for (int i = 0; i < int(expectedLines.size()) && i < int(resultLines.size()); i++) {
        if (expectedLines[i] != resultLines[i]) {
            CHECK_MESSAGE(resultLines[i] == expectedLines[i], fmtSprintf("%s differs at line %d", name.c_str(), i + 1));
            return;
        }
    }
    // One is a prefix of the other, so only the line count differs.
    FAIL_CHECK(fmtSprintf("%s differs in length: expected %d lines, got %d", name.c_str(), int(expectedLines.size()), int(resultLines.size())));
}

// The fixtures can't hold a program that fails to emit. The expected values come
// from running the Go emitter with Go 1.19.13.
TEST_CASE("DuplicateLabels")
{
    struct test {
        std::string input;
        std::string expectedMessage;
        int expectedLine = 0;
        int expectedCharStart = 0;
        int expectedUtf8CharStart = 0;
        int expectedCharEnd = 0;
        int expectedUtf8CharEnd = 0;
    };
    std::vector<test> tests = {
        {
            R"(
script S {
	if (flag(A)) {
		a
	}
	é S_1:
}
)",
            "duplicate script label 'S_1'. Choose a unique label that won't clash with the auto-generated script labels", 6, 4, 3, 7, 6,
        },
        {
            R"PORY(
script S {
	msgbox("hi")
	é S_Text_0:
}
)PORY",
            "duplicate text label 'S_Text_0'. Choose a unique label that won't clash with the auto-generated text labels", 4, 4, 3, 12, 11,
        },
    };
    for (const test& tt : tests) {
        CAPTURE(tt.input);
        std::unique_ptr<Program> program = Parser(Lexer(tt.input), CommandConfig(), "", "", 0, {}).ParseProgram();
        for (bool optimize : {false, true}) {
            CAPTURE(optimize);
            try {
                Emitter(program.get(), optimize, false, "").Emit();
                FAIL_CHECK("expected a ParseError, but no error occurred");
            } catch (const ParseError& e) {
                CHECK(e.Message == tt.expectedMessage);
                CHECK(std::string(e.what()) == fmtSprintf("line %d: %s", tt.expectedLine, tt.expectedMessage.c_str()));
                CHECK(e.LineNumberStart == tt.expectedLine);
                CHECK(e.LineNumberEnd == tt.expectedLine);
                CHECK(e.CharStart == tt.expectedCharStart);
                CHECK(e.Utf8CharStart == tt.expectedUtf8CharStart);
                CHECK(e.CharEnd == tt.expectedCharEnd);
                CHECK(e.Utf8CharEnd == tt.expectedUtf8CharEnd);
            }
        }
    }
}

// The parser accepts any token as the operator after "A && B". Go panics when
// such an expression is the right side of another one, and C++ throws.
TEST_CASE("InvalidBooleanOperator")
{
    std::vector<std::string> inputs = {
        "script S { if (flag(X) || flag(A) && flag(B) | flag(C)) { a } }",
        "script S { if (flag(X) && (flag(A) && flag(B) foo flag(C))) { a } }",
    };
    for (const std::string& input : inputs) {
        CAPTURE(input);
        std::unique_ptr<Program> program = Parser(Lexer(input), CommandConfig(), "", "", 0, {}).ParseProgram();
        for (bool optimize : {false, true}) {
            CAPTURE(optimize);
            CHECK_THROWS_WITH_AS(Emitter(program.get(), optimize, false, "").Emit(), "could not emit boolean expression because it has an operator other than '&&' or '||'", std::runtime_error);
        }
    }

    // On its own, it emits a jump to a label that doesn't exist, as in Go 1.19.13.
    std::unique_ptr<Program> program = Parser(Lexer("script S { if (flag(A) && flag(B) foo flag(C)) { a } }"), CommandConfig(), "", "", 0, {}).ParseProgram();
    for (bool optimize : {false, true}) {
        CAPTURE(optimize);
        CHECK(Emitter(program.get(), optimize, false, "").Emit() == "S::\n\tgoto S_-1\n\n\ta\n\treturn\n\n");
    }
}

}  // namespace poryscript
