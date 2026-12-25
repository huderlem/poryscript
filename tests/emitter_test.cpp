#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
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

// emitTest is a row of the tests for bugs that were fixed after the port.
struct emitTest {
    std::string input;
    std::string expected;
    std::string expectedOptimized;
};

static std::vector<std::filesystem::directory_entry> readDir(const std::string& dir);
static void runEmitFixture(const std::string& dir);
static fixtureOptions parseFixtureOptions(const std::string& text);
static std::string readFixture(const std::string& dir, const std::string& name);
static void compareOutput(const std::string& name, const std::string& expected, const std::string& result);
static void runEmitTests(const std::vector<emitTest>& tests, const std::string& inputFilepath);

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

// Go 3.6.1 has a bug in each of the cases from here on, and gives other results.
static void runEmitTests(const std::vector<emitTest>& tests, const std::string& inputFilepath)
{
    CommandConfig newCommandConfig;
    newCommandConfig.AutoVarCommands = {
        {"specialvar", {"", 0}},
        {"checkitem", {"VAR_RESULT", std::nullopt}},
        {"getpartysize", {"VAR_RESULT", std::nullopt}},
    };
    for (const emitTest& tt : tests) {
        CAPTURE(tt.input);
        std::unique_ptr<Program> program = Parser(Lexer(tt.input), newCommandConfig, "", "", 0, {{"V", "X"}}).ParseProgram();
        CHECK(Emitter(program.get(), false, true, inputFilepath).Emit() == tt.expected);
        CHECK(Emitter(program.get(), true, true, inputFilepath).Emit() == tt.expectedOptimized);
    }
}

// Go emits only a return for the first of these, and leaves out the default body.
TEST_CASE("SwitchDefaultBeforeEmptyCases")
{
    std::vector<emitTest> tests = {
        {
            R"(
script S {
	switch (var(V)) {
		default: foo
		case 2:
	}
}
)",
            R"(S::
	switch V
	case 2, S_3
	foo
	return

S_3:
	return

)",
            R"(S::
	switch V
	case 2, S_3
	foo
	return

S_3:
	return

)",
        },
        {
            R"(
script S {
	switch (var(V)) {
		default:
			if (flag(F)) {
				foo
			}
			L: bar
		case 2:
		case 3:
	}
	after
}
)",
            R"(S::
	goto S_2

S_1:
	after
	return

S_2:
	switch V
	case 2, S_1
	case 3, S_1
	goto S_6

S_4:
L:
	bar
	goto S_1

S_5:
	foo
	goto S_4

S_6:
	goto_if_set F, S_5
	goto S_4

)",
            R"(S::
	switch V
	case 2, S_1
	case 3, S_1
	goto_if_set F, S_5
S_4:
L:
	bar
S_1:
	after
	return

S_5:
	foo
	goto S_4

)",
        },
        {
            R"(
script S {
	switch (var(V)) {
		default:
		case 2:
	}
	after
}
)",
            R"(S::
	goto S_2

S_1:
	after
	return

S_2:
	goto S_1

)",
            R"(S::
	after
	return

)",
        },
    };
    runEmitTests(tests, "");
}

// Go leaves the trailing empty cases out, so they run the default body.
TEST_CASE("SwitchEmptyCasesAfterDefault")
{
    std::vector<emitTest> tests = {
        {
            R"(
script S {
	switch (var(V)) {
		case 0: bar
		default: foo
		case 1:
		case 2:
	}
}
)",
            R"(S::
	switch V
	case 0, S_2
	case 1, S_4
	case 2, S_4
	goto S_3

S_2:
	bar
	return

S_3:
	foo
	return

S_4:
	return

)",
            R"(S::
	switch V
	case 0, S_2
	case 1, S_4
	case 2, S_4
	foo
	return

S_2:
	bar
	return

S_4:
	return

)",
        },
        {
            R"(
script S {
	switch (var(V)) {
		case 0:
		default: foo
		case 1:
	}
	after
}
)",
            R"(S::
	goto S_2

S_1:
	after
	return

S_2:
	switch V
	case 0, S_3
	case 1, S_1
S_3:
	foo
	goto S_1

)",
            R"(S::
	switch V
	case 0, S_3
	case 1, S_1
S_3:
	foo
S_1:
	after
	return

)",
        },
        {
            R"(
script S {
	while (flag(W)) {
		switch (var(V)) {
			case 0:
			default:
			case 1: foo
			case 2:
		}
	}
}
)",
            R"(S::
S_1:
	goto S_3

S_2:
	goto S_4

S_3:
	goto_if_set W, S_2
	return

S_4:
	switch V
	case 0, S_5
	case 1, S_5
	case 2, S_1
S_5:
	foo
	goto S_1

)",
            R"(S::
S_1:
	goto_if_set W, S_2
	return

S_2:
	switch V
	case 0, S_5
	case 1, S_5
	case 2, S_1
S_5:
	foo
	goto S_1

)",
        },
        {
            R"(
script S {
	switch (var(V)) {
		case 0: bar
		default:
		case 1:
	}
	after
}
)",
            R"(S::
	goto S_2

S_1:
	after
	return

S_2:
	switch V
	case 0, S_3
	goto S_1

S_3:
	bar
	goto S_1

)",
            R"(S::
	switch V
	case 0, S_3
S_1:
	after
	return

S_3:
	bar
	goto S_1

)",
        },
    };
    runEmitTests(tests, "");
}

// Go emits the chunks nested in the shared body twice.
TEST_CASE("SwitchDefaultSharesCaseBody")
{
    std::vector<emitTest> tests = {
        {
            R"(
script S {
	switch (var(V)) {
		default:
		case 2:
			if (flag(F)) {
				foo
			}
			MyLabel: bar
	}
}
)",
            R"(S::
	switch V
	case 2, S_2
S_2:
	goto S_5

S_3:
MyLabel:
	bar
	return

S_4:
	foo
	goto S_3

S_5:
	goto_if_set F, S_4
	goto S_3

)",
            R"(S::
	switch V
	case 2, S_2
S_2:
	goto_if_set F, S_4
S_3:
MyLabel:
	bar
	return

S_4:
	foo
	goto S_3

)",
        },
        {
            R"(
script S {
	switch (var(V)) {
		case 1:
		default:
		case 2:
			while (flag(F)) {
				foo
			}
		case 3: baz
	}
	after
}
)",
            R"(S::
	goto S_2

S_1:
	after
	return

S_2:
	switch V
	case 1, S_3
	case 2, S_3
	case 3, S_4
S_3:
	goto S_5

S_4:
	baz
	goto S_1

S_5:
	goto S_7

S_6:
	foo
	goto S_5

S_7:
	goto_if_set F, S_6
	goto S_1

)",
            R"(S::
	switch V
	case 1, S_3
	case 2, S_3
	case 3, S_4
S_3:
S_5:
	goto_if_set F, S_6
S_1:
	after
	return

S_4:
	baz
	goto S_1

S_6:
	foo
	goto S_5

)",
        },
    };
    runEmitTests(tests, "");
}

// Go drops everything after a break. Only the part that no label can reach is still dropped.
TEST_CASE("LabelAfterBreak")
{
    std::vector<emitTest> tests = {
        {
            R"(
script S {
	goto(Lost)
	while (flag(F)) {
		a
		break
		Lost: c
	}
}
)",
            R"(S::
	goto Lost
S_1:
	goto S_3

S_2:
	a
	return

S_3:
	goto_if_set F, S_2
	return

Lost:
	c
	goto S_1

)",
            R"(S::
	goto Lost
S_1:
	goto_if_set F, S_2
	return

S_2:
	a
	return

Lost:
	c
	goto S_1

)",
        },
        {
            R"(
script S {
	while (flag(F)) {
		a
		break
		b
	}
}
)",
            R"(S::
	goto S_3

S_2:
	a
	return

S_3:
	goto_if_set F, S_2
	return

)",
            R"(S::
	goto_if_set F, S_2
	return

S_2:
	a
	return

)",
        },
        {
            R"(
script S {
	switch (var(V)) {
		case 1:
			a
			break
			b
			if (flag(F)) {
				Nested: c
				break
				Last:
			}
			d
		case 2: e
	}
	after
}
)",
            R"(S::
	goto S_2

S_1:
	after
	return

S_2:
	switch V
	case 1, S_3
	case 2, S_4
	goto S_1

S_3:
	a
	goto S_1

S_4:
	e
	goto S_1

	goto S_8

S_6:
	d
	goto S_1

S_7:
Nested:
	c
	goto S_1

S_8:
	goto_if_set F, S_7
	goto S_6

Last:
	goto S_6

)",
            R"(S::
	switch V
	case 1, S_3
	case 2, S_4
S_1:
	after
	return

S_3:
	a
	goto S_1

S_4:
	e
	goto S_1

	goto_if_set F, S_7
S_6:
	d
	goto S_1

S_7:
Nested:
	c
	goto S_1

Last:
	goto S_6

)",
        },
        {
            R"(
script S {
	goto(Lost)
	while (flag(F)) {
		poryswitch(V) {
			_: continue
		}
		Lost: c
	}
}
)",
            R"(S::
	goto Lost
S_1:
	goto S_3

S_2:
	goto S_1

S_3:
	goto_if_set F, S_2
	return

Lost:
	c
	goto S_1

)",
            R"(S::
	goto Lost
S_1:
	goto_if_set F, S_2
	return

S_2:
	goto S_1

Lost:
	c
	goto S_1

)",
        },
    };
    runEmitTests(tests, "");
}

// Go jumps to the start of the body, and never tests the condition.
TEST_CASE("ContinueInDoWhile")
{
    std::vector<emitTest> tests = {
        {
            R"(
script S {
	do {
		a
		if (flag(X)) {
			continue
		}
		b
	} while (flag(F))
}
)",
            R"(S::
	goto S_2

S_1:
	goto S_3

S_2:
	a
	goto S_6

S_3:
	goto_if_set F, S_2
	return

S_4:
	b
	goto S_1

S_5:
	goto S_1

S_6:
	goto_if_set X, S_5
	goto S_4

)",
            R"(S::
S_2:
	a
	goto_if_set X, S_5
	b
S_1:
	goto_if_set F, S_2
	return

S_5:
	goto S_1

)",
        },
        {
            R"(
script S {
	do {
		while (flag(W)) {
			a
			continue
		}
		switch (var(V)) {
			case 1: continue
		}
		b
	} while (flag(F) && flag(G))
	after
}
)",
            R"(S::
	goto S_3

S_1:
	after
	return

S_2:
	goto S_5

S_3:
	goto S_8

S_4:
	goto S_6

S_5:
	goto_if_set F, S_4
	goto S_1

S_6:
	goto_if_set G, S_3
	goto S_1

S_7:
	goto S_12

S_8:
	goto S_10

S_9:
	a
	goto S_8

S_10:
	goto_if_set W, S_9
	goto S_7

S_11:
	b
	goto S_2

S_12:
	switch V
	case 1, S_13
	goto S_11

S_13:
	goto S_2

)",
            R"(S::
S_3:
S_8:
	goto_if_set W, S_9
	switch V
	case 1, S_13
	b
S_2:
	goto_if_set F, S_4
S_1:
	after
	return

S_4:
	goto_if_set G, S_3
	goto S_1

S_9:
	a
	goto S_8

S_13:
	goto S_2

)",
        },
    };
    runEmitTests(tests, "");
}

// Go gives the variable of an autovar command line marker 0, and the command itself none.
TEST_CASE("AutoVarLineMarkers")
{
    std::vector<emitTest> tests = {
        {
            R"(
script S {
	if (specialvar(VAR_X, Foo) == 1) {
		a
	} elif (flag(F) && checkitem(
			ITEM_X)) {
		b
	}
	switch (getpartysize) {
		case 1: c
	}
}
)",
            R"(S::
	goto S_7

S_1:
# 9 "file.pory"
	getpartysize
	goto S_8

S_2:
# 4 "file.pory"
	a
	goto S_1

S_3:
# 7 "file.pory"
	b
	goto S_1

S_4:
	goto S_6

S_5:
# 5 "file.pory"
	goto_if_set F, S_4
	goto S_1

S_6:
# 5 "file.pory"
	checkitem ITEM_X
# 5 "file.pory"
	compare VAR_RESULT, 0
	goto_if_ne S_3
	goto S_1

S_7:
# 3 "file.pory"
	specialvar VAR_X, Foo
# 3 "file.pory"
	compare VAR_X, 1
	goto_if_eq S_2
	goto S_5

S_8:
# 9 "file.pory"
	switch VAR_RESULT
# 10 "file.pory"
	case 1, S_9
	return

S_9:
# 10 "file.pory"
	c
	return

)",
            R"(S::
# 3 "file.pory"
	specialvar VAR_X, Foo
# 3 "file.pory"
	compare VAR_X, 1
	goto_if_eq S_2
# 5 "file.pory"
	goto_if_set F, S_4
S_1:
# 9 "file.pory"
	getpartysize
# 9 "file.pory"
	switch VAR_RESULT
# 10 "file.pory"
	case 1, S_9
	return

S_2:
# 4 "file.pory"
	a
	goto S_1

S_3:
# 7 "file.pory"
	b
	goto S_1

S_4:
# 5 "file.pory"
	checkitem ITEM_X
# 5 "file.pory"
	compare VAR_RESULT, 0
	goto_if_ne S_3
	goto S_1

S_9:
# 10 "file.pory"
	c
	return

)",
        },
    };
    runEmitTests(tests, "file.pory");
}

// Go doesn't report a label that repeats in its script, or that equals an implicit movement label.
TEST_CASE("DuplicateLabelsInScript")
{
    struct test {
        std::string input;
        std::string expectedMessage;
        int expectedLineStart = 0;
        int expectedLineEnd = 0;
        int expectedCharStart = 0;
        int expectedCharEnd = 0;
        int expectedUtf8CharStart = 0;
        int expectedUtf8CharEnd = 0;
    };
    std::vector<test> tests = {
        {
            R"(
script S {
	applymovement(1, moves(up))
	é S_Movement_0: b
}
)",
            "duplicate movement label 'S_Movement_0'. Choose a unique label that won't clash with the auto-generated movement labels", 4, 4, 4, 16, 3, 15,
        },
        {
            R"(
script S {
	if (specialvar(1, moves(up)) == 1) {
		a
	}
	S_Movement_1: b
	applymovement(1, moves(down))
}
)",
            "duplicate movement label 'S_Movement_1'. Choose a unique label that won't clash with the auto-generated movement labels", 6, 6, 1, 13, 1, 13,
        },
        {
            R"(
mapscripts M {
	T {
		applymovement(1, moves(up))
		M_T_Movement_0: b
	}
}
)",
            "duplicate movement label 'M_T_Movement_0'. Choose a unique label that won't clash with the auto-generated movement labels", 5, 5, 2, 16, 2, 16,
        },
        {
            R"(
script S {
	L: a
	é L: b
}
)",
            "duplicate script label 'L'. Choose a unique label that won't clash with the auto-generated script labels", 4, 4, 4, 5, 3, 4,
        },
        {
            R"(
script S {
	if (flag(A)) {
		L: a
	}
	L: b
}
)",
            "duplicate script label 'L'. Choose a unique label that won't clash with the auto-generated script labels", 6, 6, 1, 2, 1, 2,
        },
        {
            R"(
script S {
	if (flag(A)) { L: a } L: b L: c
}
)",
            "duplicate script label 'L'. Choose a unique label that won't clash with the auto-generated script labels", 3, 3, 23, 24, 23, 24,
        },
        {
            R"(
script S {
	while (flag(A)) {
		a
		break
		L: b
	}
	L: c
}
)",
            "duplicate script label 'L'. Choose a unique label that won't clash with the auto-generated script labels", 8, 8, 1, 2, 1, 2,
        },
        {
            R"(
script S {
	while (flag(A)) {
		a
		break
		S_2: b
	}
}
)",
            "duplicate script label 'S_2'. Choose a unique label that won't clash with the auto-generated script labels", 6, 6, 2, 5, 2, 5,
        },
    };
    CommandConfig newCommandConfig;
    newCommandConfig.AutoVarCommands = {{"specialvar", {"VAR_RESULT", std::nullopt}}};
    for (const test& tt : tests) {
        CAPTURE(tt.input);
        std::unique_ptr<Program> program = Parser(Lexer(tt.input), newCommandConfig, "", "", 0, {}).ParseProgram();
        for (bool optimize : {false, true}) {
            CAPTURE(optimize);
            try {
                Emitter(program.get(), optimize, false, "").Emit();
                FAIL_CHECK("expected a ParseError, but no error occurred");
            } catch (const ParseError& e) {
                CHECK(e.Message == tt.expectedMessage);
                CHECK(std::string(e.what()) == fmtSprintf("line %d: %s", tt.expectedLineStart, tt.expectedMessage.c_str()));
                CHECK(e.LineNumberStart == tt.expectedLineStart);
                CHECK(e.LineNumberEnd == tt.expectedLineEnd);
                CHECK(e.CharStart == tt.expectedCharStart);
                CHECK(e.CharEnd == tt.expectedCharEnd);
                CHECK(e.Utf8CharStart == tt.expectedUtf8CharStart);
                CHECK(e.Utf8CharEnd == tt.expectedUtf8CharEnd);
            }
        }
    }
}

// Clashes between top-level statements are left to the assembler, because conditional
// directives in raw statements can keep one of them out. The expected values come from Go 3.6.1.
TEST_CASE("DuplicateLabelsBetweenStatements")
{
    std::vector<emitTest> tests = {
        {
            R"(
raw `#if FEATURE`
script Foo {
	if (flag(FLAG_A)) {
		goto(Foo_End)
	}
	bb
	Foo_End: release
}
raw `#else`
script Foo {
	aa
	Foo_End: release
}
raw `#endif`
)",
            R"(#if FEATURE

Foo::
	goto Foo_3

Foo_1:
	bb
Foo_End:
	release
	return

Foo_2:
	goto Foo_End
	goto Foo_1

Foo_3:
	goto_if_set FLAG_A, Foo_2
	goto Foo_1


#else

Foo::
	aa
Foo_End:
	release
	return


#endif
)",
            R"(#if FEATURE

Foo::
	goto_if_set FLAG_A, Foo_2
Foo_1:
	bb
Foo_End:
	release
	return

Foo_2:
	goto Foo_End
	goto Foo_1


#else

Foo::
	aa
Foo_End:
	release
	return


#endif
)",
        },
        {
            R"(
raw `.if FEATURE`
script Foo {
	if (flag(FLAG_A)) {
		goto(Foo_End)
	}
	bb
	Foo_End: release
}
raw `.else`
script Foo {
	aa
	Foo_End: release
}
raw `.endif`
)",
            R"(.if FEATURE

Foo::
	goto Foo_3

Foo_1:
	bb
Foo_End:
	release
	return

Foo_2:
	goto Foo_End
	goto Foo_1

Foo_3:
	goto_if_set FLAG_A, Foo_2
	goto Foo_1


.else

Foo::
	aa
Foo_End:
	release
	return


.endif
)",
            R"(.if FEATURE

Foo::
	goto_if_set FLAG_A, Foo_2
Foo_1:
	bb
Foo_End:
	release
	return

Foo_2:
	goto Foo_End
	goto Foo_1


.else

Foo::
	aa
Foo_End:
	release
	return


.endif
)",
        },
        {
            R"(
raw `#ifdef X`
script Foo {
	if (flag(A)) {
		a
	}
	if (flag(B)) {
		b
	}
}
raw `#else`
script Foo {
	bb
}
script Foo_2 {
	bb
}
raw `#endif`
)",
            R"(#ifdef X

Foo::
	goto Foo_3

Foo_1:
	goto Foo_5

Foo_2:
	a
	goto Foo_1

Foo_3:
	goto_if_set A, Foo_2
	goto Foo_1

Foo_4:
	b
	return

Foo_5:
	goto_if_set B, Foo_4
	return


#else

Foo::
	bb
	return


Foo_2::
	bb
	return


#endif
)",
            R"(#ifdef X

Foo::
	goto_if_set A, Foo_2
Foo_1:
	goto_if_set B, Foo_4
	return

Foo_2:
	a
	goto Foo_1

Foo_4:
	b
	return


#else

Foo::
	bb
	return


Foo_2::
	bb
	return


#endif
)",
        },
        {
            R"(
raw `.ifdef X`
script Foo {
	if (flag(A)) {
		a
	}
	if (flag(B)) {
		b
	}
}
raw `.else`
script Foo {
	bb
}
script Foo_2 {
	bb
}
raw `.endif`
)",
            R"(.ifdef X

Foo::
	goto Foo_3

Foo_1:
	goto Foo_5

Foo_2:
	a
	goto Foo_1

Foo_3:
	goto_if_set A, Foo_2
	goto Foo_1

Foo_4:
	b
	return

Foo_5:
	goto_if_set B, Foo_4
	return


.else

Foo::
	bb
	return


Foo_2::
	bb
	return


.endif
)",
            R"(.ifdef X

Foo::
	goto_if_set A, Foo_2
Foo_1:
	goto_if_set B, Foo_4
	return

Foo_2:
	a
	goto Foo_1

Foo_4:
	b
	return


.else

Foo::
	bb
	return


Foo_2::
	bb
	return


.endif
)",
        },
        {
            R"(
script S {
	L: a
}
script T {
	L: b
}
)",
            R"(S::
L:
	a
	return


T::
L:
	b
	return

)",
            R"(S::
L:
	a
	return


T::
L:
	b
	return

)",
        },
        {
            R"(
script S {
	T_1: a
}
script T {
	if (flag(A)) {
		b
	}
	c
}
)",
            R"(S::
T_1:
	a
	return


T::
	goto T_3

T_1:
	c
	return

T_2:
	b
	goto T_1

T_3:
	goto_if_set A, T_2
	goto T_1

)",
            R"(S::
T_1:
	a
	return


T::
	goto_if_set A, T_2
T_1:
	c
	return

T_2:
	b
	goto T_1

)",
        },
        {
            R"(
script S {
	if (flag(A)) {
		a
	}
	b
}
script S_1 {
	c
}
)",
            R"(S::
	goto S_3

S_1:
	b
	return

S_2:
	a
	goto S_1

S_3:
	goto_if_set A, S_2
	goto S_1


S_1::
	c
	return

)",
            R"(S::
	goto_if_set A, S_2
S_1:
	b
	return

S_2:
	a
	goto S_1


S_1::
	c
	return

)",
        },
        {
            R"(
script S {
	x(moves(up))
}
script T {
	x(moves(up))
	S_Movement_0: a
	T_Movement_0: b
}
)",
            R"(S::
	x S_Movement_0
	return


T::
	x S_Movement_0
S_Movement_0:
	a
T_Movement_0:
	b
	return


S_Movement_0:
	up
	step_end
)",
            R"(S::
	x S_Movement_0
	return


T::
	x S_Movement_0
S_Movement_0:
	a
T_Movement_0:
	b
	return


S_Movement_0:
	up
	step_end
)",
        },
        {
            R"(
script S {
	S_Movement_1_Movement_0: a
}
script S_Movement_1 {
	x(moves(up))
}
)",
            R"(S::
S_Movement_1_Movement_0:
	a
	return


S_Movement_1::
	x S_Movement_1_Movement_0
	return


S_Movement_1_Movement_0:
	up
	step_end
)",
            R"(S::
S_Movement_1_Movement_0:
	a
	return


S_Movement_1::
	x S_Movement_1_Movement_0
	return


S_Movement_1_Movement_0:
	up
	step_end
)",
        },
        {
            R"(
movement S_Movement_1 {
	up
}
script S {
	x(moves(down))
	S_Movement_1: a
}
)",
            R"(S_Movement_1:
	up
	step_end

S::
	x S_Movement_0
S_Movement_1:
	a
	return


S_Movement_0:
	down
	step_end
)",
            R"(S_Movement_1:
	up
	step_end

S::
	x S_Movement_0
S_Movement_1:
	a
	return


S_Movement_0:
	down
	step_end
)",
        },
        {
            R"(
mapscripts M {
	T [
		VAR_A, 0 {
			a
		}
	]
}
script S {
	M: a
	M_T: b
	M_T_0: c
	I: d
	U: e
}
mart I {
	ITEM_A
}
script U {
	f
}
)",
            R"(M::
	map_script T, M_T
	.byte 0

M_T:
	map_script_2 VAR_A, 0, M_T_0
	.2byte 0

M_T_0:
	a
	return


S::
M:
	a
M_T:
	b
M_T_0:
	c
I:
	d
U:
	e
	return


	.align 2
I:
	.2byte ITEM_A
	.2byte ITEM_NONE

U::
	f
	return

)",
            R"(M::
	map_script T, M_T
	.byte 0

M_T:
	map_script_2 VAR_A, 0, M_T_0
	.2byte 0

M_T_0:
	a
	return


S::
M:
	a
M_T:
	b
M_T_0:
	c
I:
	d
U:
	e
	return


	.align 2
I:
	.2byte ITEM_A
	.2byte ITEM_NONE

U::
	f
	return

)",
        },
    };
    runEmitTests(tests, "");
}

}  // namespace poryscript
