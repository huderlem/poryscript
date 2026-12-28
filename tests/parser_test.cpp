#include <algorithm>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "doctest.h"

#include "ast.h"
#include "formattext.h"
#include "goutil.h"
#include "lexer.h"
#include "parse_error.h"
#include "parser.h"
#include "token.h"

namespace poryscript {

struct commandArgs {
    std::string name;
    std::vector<std::string> args;
};

struct labelTest {
    int commandIndex = 0;
    std::string name;
    bool isGlobal = false;
};

// parseErrorTest is a row of the tests for bugs that were fixed after the port.
struct parseErrorTest {
    std::string input;
    std::string expectedMessage;
    int expectedLineStart = 0;
    int expectedLineEnd = 0;
    int expectedCharStart = 0;
    int expectedCharEnd = 0;
    int expectedUtf8CharStart = 0;
    int expectedUtf8CharEnd = 0;
};

static bool testScriptStatement(const Statement* s, const std::string& expectedName, const std::vector<commandArgs>& expectedCommandArgs);
static bool testRawStatement(const Statement* s, const std::string& expectedValue);
static void testConditionExpression(const OperatorExpression* expression, const Type& expectedType, const std::string& expectedOperand, const Type& expectedOperator, const std::string& expectedComparisonValue, ComparisonValueType expectedComparisonType);
static void testOperatorExpression(const OperatorExpression* ex, const Type& expectType, const std::string& comparisonValue, const std::string& operand, const Type& op);
static void testSwitchCase(const SwitchCase* sc, const std::string& expectValue, int expectBodyLength);
static void testMovement(const Statement* stmt, const std::string& expectedName, const std::vector<std::string>& expectedCommands);
static void testMart(const Statement* stmt, const std::string& expectedName, const std::vector<std::string>& expectedItems);
static void testNamedMapScript(const MapScript& mapScript, const std::string& expectedName, const std::string& expectedType);
static void testScriptedMapScript(const MapScript& mapScript, const std::string& expectedName, const std::string& expectedType, int expectedNumStatements);
static void testTableMapScript(const TableMapScript& mapScript, const std::string& expectedName, const std::string& expectedType, int expectedNumEntries);
static void testTableMapScriptEntry(const TableMapScriptEntry& mapScriptEntry, const std::string& expectedCondition, const std::string& expectedComparison, const std::string& expectedName);
static void testScriptedTableMapScriptEntry(const TableMapScriptEntry& mapScriptEntry, const std::string& expectedCondition, const std::string& expectedComparison, const std::string& expectedName, int expectedNumStatements);
static void testScope(int i, const Statement* statement, const Type& expectedScope);
static void testConstant(const std::string& expected, const std::string& actual);
static bool testLabels(const Statement* s, const std::vector<labelTest>& expectedLabels);
static std::vector<std::filesystem::directory_entry> readDir(const std::string& dir);
static void runParseErrorFixture(const std::string& dir);
static ParseError parseExpectedError(const std::string& text);
static std::string readFixture(const std::string& dir, const std::string& name);
static void runParseErrorTests(const std::vector<parseErrorTest>& tests, const std::string& defaultFontID);

TEST_CASE("TestScriptStatements")
{
    std::string input = R"(
script MyScript {
	lock
	bufferitemname("Bar", 0, VAR_BUG_CONTEST_PRIZE, ascii"Foo", format(braille"Baz"))
	# this is a comment
	# another comment
	message() waitstate
	somecommand(foo,
		4+   6,,(CONST_FOO) +  1)
}

script MyScript2 {}
script MyScript3 {
		}
)";
    Parser p(Lexer(input), CommandConfig(), "font_config.json", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();
    REQUIRE(program->TopLevelStatements.size() == 3);

    struct test {
        std::string expectedName;
        std::vector<commandArgs> expectedCommands;
    };
    std::vector<test> tests = {
        {"MyScript", {
            {"lock", {}},
            {"bufferitemname", {"MyScript_Text_0", "0", "VAR_BUG_CONTEST_PRIZE", "MyScript_Text_1", "MyScript_Text_2"}},
            {"message", {}},
            {"waitstate", {}},
            {"somecommand", {"foo", "4 + 6", "", "( CONST_FOO ) + 1"}},
        }},
        {"MyScript2", {}},
        {"MyScript3", {}},
    };

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        const Statement* stmt = program->TopLevelStatements[i].get();
        if (!testScriptStatement(stmt, tt.expectedName, tt.expectedCommands)) {
            return;
        }
    }
}

static bool testScriptStatement(const Statement* s, const std::string& expectedName, const std::vector<commandArgs>& expectedCommandArgs)
{
    CHECK(s->TokenLiteral() == "script");
    if (s->TokenLiteral() != "script") {
        return false;
    }

    auto* scriptStmt = dynamic_cast<const ScriptStatement*>(s);
    CHECK(scriptStmt != nullptr);
    if (scriptStmt == nullptr) {
        return false;
    }

    CHECK(scriptStmt->Name.Value == expectedName);
    if (scriptStmt->Name.Value != expectedName) {
        return false;
    }

    CHECK(scriptStmt->Name.TokenLiteral() == expectedName);
    if (scriptStmt->Name.TokenLiteral() != expectedName) {
        return false;
    }

    CHECK_MESSAGE(scriptStmt->Body != nullptr, "scriptStmt.Body was nil");
    if (scriptStmt->Body == nullptr) {
        return false;
    }

    CHECK(scriptStmt->Body->Statements.size() == expectedCommandArgs.size());
    if (scriptStmt->Body->Statements.size() != expectedCommandArgs.size()) {
        return false;
    }

    for (int i = 0; i < int(scriptStmt->Body->Statements.size()); i++) {
        const Statement* stmt = scriptStmt->Body->Statements[i].get();
        CAPTURE(i);
        const commandArgs& expectedCommand = expectedCommandArgs[i];
        CHECK(stmt->TokenLiteral() == expectedCommand.name);
        if (stmt->TokenLiteral() != expectedCommand.name) {
            return false;
        }

        auto* commandStmt = dynamic_cast<const CommandStatement*>(stmt);
        CHECK(commandStmt != nullptr);
        if (commandStmt == nullptr) {
            return false;
        }

        CHECK(commandStmt->Args.size() == expectedCommand.args.size());
        if (commandStmt->Args.size() != expectedCommand.args.size()) {
            return false;
        }

        for (int j = 0; j < int(commandStmt->Args.size()); j++) {
            CAPTURE(j);
            CHECK(commandStmt->Args[j] == expectedCommand.args[j]);
            if (commandStmt->Args[j] != expectedCommand.args[j]) {
                return false;
            }
        }
    }

    return true;
}

TEST_CASE("TestPoryswitchStatements")
{
    std::string input = R"(
script MyScript {
	lock
	poryswitch(GAME_VERSION) {
		RUBY: foo
		SAPPHIRE {
			bar
			poryswitch(LANG) {
				DE {
					de_command
					de_command2
				}
				EN: en_command
				_: fallback
			}
			baz
		}
	}
	release
}

text MyText {
	poryswitch(LANG) {
		DE: ascii"Das ist MAY's Haus."
		_: format("formatted")
		EN {
			"Two\n"
			"Lines"
		}
	}
}

movement MyMovement {
	walk_up
	poryswitch(GAME_VERSION) {
		_: walk_default
		RUBY: walk_ruby * 2
		SAPPHIRE {
			face_up
			poryswitch(LANG) {
				DE: face_de
				_ { face_default * 2  }
			}
			face_down
		}
	}
	walk_down
}

mart MyMart {
	ITEM_FOO
	poryswitch(GAME_VERSION) {
		_: ITEM_FALLBACK
		RUBY: ITEM_RUBY
		SAPPHIRE {
			ITEM_SAPPHIRE
			poryswitch(LANG) {
				DE: ITEM_DE
				_ { ITEM_FALLBACK_LANG }
			}
			ITEM_SAP_END
		}
	}
	ITEM_FINAL
}
)";
    struct scriptTest {
        std::map<std::string, std::string> switches;
        std::vector<std::string> commands;
    };
    std::vector<scriptTest> scriptTests = {
        {{{"GAME_VERSION", "RUBY"}, {"LANG", "FR"}}, {"lock", "foo", "release"}},
        {{{"GAME_VERSION", "SAPPHIRE"}, {"LANG", "DE"}}, {"lock", "bar", "de_command", "de_command2", "baz", "release"}},
        {{{"GAME_VERSION", "SAPPHIRE"}, {"LANG", "BLAH"}}, {"lock", "bar", "fallback", "baz", "release"}},
    };

    for (const scriptTest& tt : scriptTests) {
        Parser p(Lexer(input), CommandConfig(), "font_config.json", "", 0, tt.switches);
        std::unique_ptr<Program> program = p.ParseProgram();
        auto* stmt = dynamic_cast<const ScriptStatement*>(program->TopLevelStatements[0].get());
        REQUIRE(stmt != nullptr);
        REQUIRE(stmt->Body->Statements.size() == tt.commands.size());
        for (int i = 0; i < int(tt.commands.size()); i++) {
            CAPTURE(i);
            std::string command = stmt->Body->Statements[i]->TokenLiteral();
            REQUIRE(tt.commands[i] == command);
        }
    }

    struct textTest {
        std::map<std::string, std::string> switches;
        std::string text;
    };
    std::vector<textTest> textTests = {
        {{{"GAME_VERSION", "RUBY"}, {"LANG", "DE"}}, "Das ist MAY's Haus.\\0"},
        {{{"GAME_VERSION", "SAPPHIRE"}, {"LANG", "EN"}}, "Two\\n\nLines$"},
        {{{"GAME_VERSION", "SAPPHIRE"}, {"LANG", "BLAH"}}, "formatted$"},
    };

    for (int i = 0; i < int(textTests.size()); i++) {
        const textTest& tt = textTests[i];
        CAPTURE(i);
        Parser p(Lexer(input), CommandConfig(), "font_config.json", "", 0, tt.switches);
        std::unique_ptr<Program> program = p.ParseProgram();
        auto* stmt = dynamic_cast<const TextStatement*>(program->TopLevelStatements[1].get());
        REQUIRE(stmt != nullptr);
        std::string text = stmt->Value;
        REQUIRE(tt.text == text);
    }

    struct movementTest {
        std::map<std::string, std::string> switches;
        std::vector<std::string> commands;
    };
    std::vector<movementTest> movementTests = {
        {{{"GAME_VERSION", "RUBY"}, {"LANG", "DE"}}, {"walk_up", "walk_ruby", "walk_ruby", "walk_down"}},
        {{{"GAME_VERSION", "SAPPHIRE"}, {"LANG", "DE"}}, {"walk_up", "face_up", "face_de", "face_down", "walk_down"}},
        {{{"GAME_VERSION", "SAPPHIRE"}, {"LANG", "EN"}}, {"walk_up", "face_up", "face_default", "face_default", "face_down", "walk_down"}},
    };

    for (const movementTest& tt : movementTests) {
        Parser p(Lexer(input), CommandConfig(), "font_config.json", "", 0, tt.switches);
        std::unique_ptr<Program> program = p.ParseProgram();
        auto* stmt = dynamic_cast<const MovementStatement*>(program->TopLevelStatements[2].get());
        REQUIRE(stmt != nullptr);
        REQUIRE(stmt->MovementCommands.size() == tt.commands.size());
        for (int i = 0; i < int(tt.commands.size()); i++) {
            CAPTURE(i);
            const Token& command = stmt->MovementCommands[i];
            REQUIRE(tt.commands[i] == command.Literal);
        }
    }

    struct martTest {
        std::map<std::string, std::string> switches;
        std::vector<std::string> items;
    };
    std::vector<martTest> martTests = {
        {{{"GAME_VERSION", "RUBY"}, {"LANG", "DE"}}, {"ITEM_FOO", "ITEM_RUBY", "ITEM_FINAL"}},
        {{{"GAME_VERSION", "SAPPHIRE"}, {"LANG", "DE"}}, {"ITEM_FOO", "ITEM_SAPPHIRE", "ITEM_DE", "ITEM_SAP_END", "ITEM_FINAL"}},
        {{{"GAME_VERSION", "SAPPHIRE"}, {"LANG", "EN"}}, {"ITEM_FOO", "ITEM_SAPPHIRE", "ITEM_FALLBACK_LANG", "ITEM_SAP_END", "ITEM_FINAL"}},
    };

    for (const martTest& tt : martTests) {
        Parser p(Lexer(input), CommandConfig(), "font_config.json", "", 0, tt.switches);
        std::unique_ptr<Program> program = p.ParseProgram();
        auto* stmt = dynamic_cast<const MartStatement*>(program->TopLevelStatements[3].get());
        REQUIRE(stmt != nullptr);
        REQUIRE(stmt->Items.size() == tt.items.size());
        for (int i = 0; i < int(tt.items.size()); i++) {
            CAPTURE(i);
            std::string item = stmt->Items[i];
            REQUIRE(tt.items[i] == item);
        }
    }
}

TEST_CASE("TestRawStatements")
{
    std::string input = R"(
raw `
	step_up
	step_end
`

raw `
	step_down
`)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();
    REQUIRE(program->TopLevelStatements.size() == 2);

    struct test {
        std::string expectedValue;
    };
    std::vector<test> tests = {
        {R"(
	step_up
	step_end)"},
        {R"(
	step_down)"},
    };

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        const Statement* stmt = program->TopLevelStatements[i].get();
        if (!testRawStatement(stmt, tt.expectedValue)) {
            return;
        }
    }
}

static bool testRawStatement(const Statement* s, const std::string& expectedValue)
{
    CHECK(s->TokenLiteral() == "raw");
    if (s->TokenLiteral() != "raw") {
        return false;
    }

    auto* rawStmt = dynamic_cast<const RawStatement*>(s);
    CHECK(rawStmt != nullptr);
    if (rawStmt == nullptr) {
        return false;
    }

    CHECK(rawStmt->Value == expectedValue);
    if (rawStmt->Value != expectedValue) {
        return false;
    }

    return true;
}

TEST_CASE("TestIfStatements")
{
    std::string input = R"(
script Test {
	if (var(VAR_1) == 1) {
		if (var(VAR_7) != value(0x4000)) {
			message()
		}
		message()
	} elif (var(VAR_2) != 2) {
		blah()
	} elif (var(VAR_3) < 3) {
		blah()
	} elif (var(VAR_4) <= 4) {
		blah()
	} elif (var(VAR_5) > 5) {
		blah()
	} elif (var(VAR_6) >= 6) {
		blah()
	} elif (flag(FLAG_1) == TRUE) {
		blah()
	} elif (flag(FLAG_2 +  BASE) == false) {
		blah()
	} elif (flag(FLAG_3)) {
		blah()
	} elif (!flag(FLAG_4)) {
		blah()
	} elif (var(VAR_1)) {
		blah()	
	} elif (!var(VAR_2)) {
		blah()
	} elif (defeated(TRAINER_GARY)) {
		blah()
	} elif (!defeated(TRAINER_BLUE)) {
		blah()
	} elif (defeated(TRAINER_GERALD) == TRUE) {
		blah()
	} elif (defeated(TRAINER_AXLE) == false) {
		blah()
	} else {
		message()
		lock
		faceplayer
		facepalm
		blah(1, 3, 4)
	}
}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    auto* scriptStmt = dynamic_cast<const ScriptStatement*>(program->TopLevelStatements[0].get());
    REQUIRE(scriptStmt != nullptr);
    auto* ifStmt = dynamic_cast<const IfStatement*>(scriptStmt->Body->Statements[0].get());
    REQUIRE(ifStmt != nullptr);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->Consequence->Expression.get()), VAR, "VAR_1", EQ, "1", NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[0]->Expression.get()), VAR, "VAR_2", NEQ, "2", NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[1]->Expression.get()), VAR, "VAR_3", LT, "3", NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[2]->Expression.get()), VAR, "VAR_4", LTE, "4", NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[3]->Expression.get()), VAR, "VAR_5", GT, "5", NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[4]->Expression.get()), VAR, "VAR_6", GTE, "6", NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[5]->Expression.get()), FLAG, "FLAG_1", EQ, TRUE, NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[6]->Expression.get()), FLAG, "FLAG_2 + BASE", EQ, FALSE, NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[7]->Expression.get()), FLAG, "FLAG_3", EQ, TRUE, NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[8]->Expression.get()), FLAG, "FLAG_4", EQ, FALSE, NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[9]->Expression.get()), VAR, "VAR_1", NEQ, "0", NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[10]->Expression.get()), VAR, "VAR_2", EQ, "0", NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[11]->Expression.get()), DEFEATED, "TRAINER_GARY", EQ, TRUE, NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[12]->Expression.get()), DEFEATED, "TRAINER_BLUE", EQ, FALSE, NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[13]->Expression.get()), DEFEATED, "TRAINER_GERALD", EQ, TRUE, NormalComparison);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(ifStmt->ElifConsequences[14]->Expression.get()), DEFEATED, "TRAINER_AXLE", EQ, FALSE, NormalComparison);
    auto* nested = dynamic_cast<const IfStatement*>(ifStmt->Consequence->Body->Statements[0].get());
    REQUIRE(nested != nullptr);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(nested->Consequence->Expression.get()), VAR, "VAR_7", NEQ, "0x4000", StrictValueComparison);

    CHECK(ifStmt->ElseConsequence->Statements.size() == 5);
}

static void testConditionExpression(const OperatorExpression* expression, const Type& expectedType, const std::string& expectedOperand, const Type& expectedOperator, const std::string& expectedComparisonValue, ComparisonValueType expectedComparisonType)
{
    REQUIRE(expression != nullptr);
    CHECK(expression->Type == expectedType);
    CHECK(expression->Operand.Literal == expectedOperand);
    CHECK(expression->Operator == expectedOperator);
    CHECK(expression->ComparisonValue == expectedComparisonValue);
    CHECK(expression->ComparisonValueType == expectedComparisonType);
}

TEST_CASE("TestWhileStatements")
{
    std::string input = R"(
script Test {
	while (var(VAR_1) < 1) {
		if (var(VAR_7) != 1) {
			continue
		}
		message()
	}
	while (flag(FLAG_1)) {
		message()
		break
	}
	do {
		message()
		break
	} while (var(VAR_1) > value(0x4001 + (4)))
	while {
		message()
	}
}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    auto* scriptStmt = dynamic_cast<const ScriptStatement*>(program->TopLevelStatements[0].get());
    REQUIRE(scriptStmt != nullptr);
    auto* whileStmt = dynamic_cast<const WhileStatement*>(scriptStmt->Body->Statements[0].get());
    REQUIRE(whileStmt != nullptr);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(whileStmt->Consequence->Expression.get()), VAR, "VAR_1", LT, "1", NormalComparison);
    auto* ifStmt = dynamic_cast<const IfStatement*>(whileStmt->Consequence->Body->Statements[0].get());
    REQUIRE(ifStmt != nullptr);
    auto* continueStmt = dynamic_cast<const ContinueStatement*>(ifStmt->Consequence->Body->Statements[0].get());
    REQUIRE(continueStmt != nullptr);
    REQUIRE(continueStmt->LoopStatment == whileStmt);

    whileStmt = dynamic_cast<const WhileStatement*>(scriptStmt->Body->Statements[1].get());
    REQUIRE(whileStmt != nullptr);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(whileStmt->Consequence->Expression.get()), FLAG, "FLAG_1", EQ, "TRUE", NormalComparison);
    auto* breakStmt = dynamic_cast<const BreakStatement*>(whileStmt->Consequence->Body->Statements[1].get());
    REQUIRE(breakStmt != nullptr);
    REQUIRE(breakStmt->ScopeStatment == whileStmt);

    auto* doWhileStmt = dynamic_cast<const DoWhileStatement*>(scriptStmt->Body->Statements[2].get());
    REQUIRE(doWhileStmt != nullptr);
    testConditionExpression(dynamic_cast<const OperatorExpression*>(doWhileStmt->Consequence->Expression.get()), VAR, "VAR_1", GT, "( 0x4001 + ( 4 ) )", StrictValueComparison);
    breakStmt = dynamic_cast<const BreakStatement*>(doWhileStmt->Consequence->Body->Statements[1].get());
    REQUIRE(breakStmt != nullptr);
    REQUIRE(breakStmt->ScopeStatment == doWhileStmt);

    auto* infiniteWhileStmt = dynamic_cast<const WhileStatement*>(scriptStmt->Body->Statements[3].get());
    REQUIRE(infiniteWhileStmt != nullptr);
    CHECK_MESSAGE(infiniteWhileStmt->Consequence->Expression == nullptr, "Expected infinite while statement to have no condition expression");
}

TEST_CASE("TestCompoundBooleanExpressions")
{
    std::string input = R"(
script Test {
	if (var(VAR_1) < value(1) || flag(FLAG_2) == true && var(VAR_3) > value(4)) {
		message()
	}
	if (var(VAR_1) < 1 && flag(FLAG_2) == true || giveitem(ITEM, 1) > 4) {
		message()
	}
	if ((var(VAR_1) == 10 || ((var(VAR_1) == 12))) && !(flag(FLAG_1))) {
		message()
	}
}
)";
    CommandConfig newCommandConfig;
    newCommandConfig.AutoVarCommands = {
        {"giveitem", {"VAR_RESULT", std::nullopt}},
    };
    Parser p(Lexer(input), newCommandConfig, "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    auto* scriptStmt = dynamic_cast<const ScriptStatement*>(program->TopLevelStatements[0].get());
    REQUIRE(scriptStmt != nullptr);
    auto* ifStmt = dynamic_cast<const IfStatement*>(scriptStmt->Body->Statements[0].get());
    REQUIRE(ifStmt != nullptr);
    auto* ex = dynamic_cast<const BinaryExpression*>(ifStmt->Consequence->Expression.get());
    REQUIRE(ex != nullptr);
    REQUIRE(ex->Operator == OR);
    auto* op = dynamic_cast<const OperatorExpression*>(ex->Left.get());
    testOperatorExpression(op, VAR, "1", "VAR_1", LT);
    auto* nested = dynamic_cast<const BinaryExpression*>(ex->Right.get());
    REQUIRE(nested != nullptr);
    op = dynamic_cast<const OperatorExpression*>(nested->Left.get());
    testOperatorExpression(op, FLAG, "TRUE", "FLAG_2", EQ);
    op = dynamic_cast<const OperatorExpression*>(nested->Right.get());
    testOperatorExpression(op, VAR, "4", "VAR_3", GT);

    ifStmt = dynamic_cast<const IfStatement*>(scriptStmt->Body->Statements[1].get());
    REQUIRE(ifStmt != nullptr);
    ex = dynamic_cast<const BinaryExpression*>(ifStmt->Consequence->Expression.get());
    REQUIRE(ex != nullptr);
    REQUIRE(ex->Operator == OR);
    nested = dynamic_cast<const BinaryExpression*>(ex->Left.get());
    REQUIRE(nested != nullptr);
    op = dynamic_cast<const OperatorExpression*>(nested->Left.get());
    testOperatorExpression(op, VAR, "1", "VAR_1", LT);
    op = dynamic_cast<const OperatorExpression*>(nested->Right.get());
    testOperatorExpression(op, FLAG, "TRUE", "FLAG_2", EQ);
    op = dynamic_cast<const OperatorExpression*>(ex->Right.get());
    testOperatorExpression(op, VAR, "4", "VAR_RESULT", GT);

    ifStmt = dynamic_cast<const IfStatement*>(scriptStmt->Body->Statements[2].get());
    REQUIRE(ifStmt != nullptr);
    ex = dynamic_cast<const BinaryExpression*>(ifStmt->Consequence->Expression.get());
    REQUIRE(ex != nullptr);
    REQUIRE(ex->Operator == AND);
    nested = dynamic_cast<const BinaryExpression*>(ex->Left.get());
    REQUIRE(nested != nullptr);
    op = dynamic_cast<const OperatorExpression*>(nested->Left.get());
    testOperatorExpression(op, VAR, "10", "VAR_1", EQ);
    op = dynamic_cast<const OperatorExpression*>(nested->Right.get());
    testOperatorExpression(op, VAR, "12", "VAR_1", EQ);
    op = dynamic_cast<const OperatorExpression*>(ex->Right.get());
    testOperatorExpression(op, FLAG, "TRUE", "FLAG_1", NEQ);
}

static void testOperatorExpression(const OperatorExpression* ex, const Type& expectType, const std::string& comparisonValue, const std::string& operand, const Type& op)
{
    REQUIRE(ex != nullptr);
    REQUIRE(ex->Type == expectType);
    REQUIRE(ex->ComparisonValue == comparisonValue);
    REQUIRE(ex->Operand.Literal == operand);
    REQUIRE(ex->Operator == op);
}

TEST_CASE("TestSwitchStatements")
{
    std::string input = R"(
script Test {
	switch (var(VAR_1)) {
		case 0: message1()
		case 1:
		case 2: case 3:
			message2()
			switch (var(VAR_2)) {
				case 67: message67()
			}
			blah
		default:
			message3()
	}
}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    auto* scriptStmt = dynamic_cast<const ScriptStatement*>(program->TopLevelStatements[0].get());
    REQUIRE(scriptStmt != nullptr);
    auto* switchStmt = dynamic_cast<const SwitchStatement*>(scriptStmt->Body->Statements[0].get());
    REQUIRE(switchStmt != nullptr);
    REQUIRE(switchStmt->Operand.Literal == "VAR_1");
    REQUIRE(switchStmt->Cases.size() == 5);
    REQUIRE_MESSAGE(switchStmt->DefaultCase != nullptr, "switchStmt.DefaultCase == nil");
    testSwitchCase(switchStmt->Cases[0].get(), "0", 1);
    testSwitchCase(switchStmt->Cases[1].get(), "1", 0);
    testSwitchCase(switchStmt->Cases[2].get(), "2", 0);
    testSwitchCase(switchStmt->Cases[3].get(), "3", 3);
    testSwitchCase(switchStmt->DefaultCase.get(), "", 1);
    auto* nested = dynamic_cast<const SwitchStatement*>(switchStmt->Cases[3]->Body->Statements[1].get());
    REQUIRE(nested != nullptr);
    testSwitchCase(nested->Cases[0].get(), "67", 1);
}

static void testSwitchCase(const SwitchCase* sc, const std::string& expectValue, int expectBodyLength)
{
    REQUIRE(sc->Value.Literal == expectValue);
    REQUIRE(int(sc->Body->Statements.size()) == expectBodyLength);
}

TEST_CASE("TestDuplicateTexts")
{
    std::string input = R"(
script Script1 {
	msgbox("Hello$")
	msgbox(braille"Goodbye$")
	msgbox(ascii"StringType$")
	msgbox("Hello\n"
		   "Multiline$")
}

script Script2 {
	msgbox("Test$")
	msgbox(braille"Goodbye$")
	msgbox("Hello$")
	msgbox("StringType$")
	msgbox("Hello\n"
		"Multiline$", MSGBOX_DEFAULT)
}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    REQUIRE(program->Texts.size() == 6);
}

TEST_CASE("TestTextStatements")
{
    std::string input = R"(
script MyScript1 {
	msgbox(ascii"Test$")
	msgbox("Hello$")
}

text MyText1 {
	"Hello$"
}

text MyText2 {
	"Foo"
	"Bar$"
}

script MyScript1 {
	foo()
}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    REQUIRE(program->Texts.size() == 4);
}

TEST_CASE("TestDuplicateMovements")
{
    std::string input = R"(
script Script1 {
	applymovement(moves(walk_left * 2 walk_up face_down))
	applymovement(moves(face_left walk_down walk_down))
	applymovement(moves(walk_left * 2 walk_up face_down))
}

movement Movement1 {
	face_left walk_down walk_down face_right
}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    int numMovementStatements = 0;
    for (const std::unique_ptr<Statement>& v : program->TopLevelStatements) {
        if (dynamic_cast<const MovementStatement*>(v.get()) != nullptr) {
            numMovementStatements++;
        }
    }

    REQUIRE(numMovementStatements == 3);
}

TEST_CASE("TestFormatOperator")
{
    std::string input = R"(
script MyScript1 {
	msgbox(format("Test»{BLAH} and a bunch of extra stuff to overflow the line$"))
}

text MyText {
	format("FooBar and a bunch of extra stuff to overflow the line$", "TEST")
}

text MyText1 {
	format("FooBar and a bunch of extra stuff to overflow the line$", "TEST", 100)
}

text MyText2 {
	format("FooBar and a bunch of extra stuff to overflow the line$", 100, "TEST")
}

text MyText3 {
	format("aaaa aaa aa aaa aa aaa aa aaa aa aaa aa aaa", "1_latin_rse")
}

text MyText4 {
	format("aaaa aaa aa aaa aa aaa aa aaa aa aaa aa aaa", "1_latin_frlg")
}

text MyText5 {
	format("aaaa aaa aa a", numLines=3, maxLineLength=1, cursorOverlapWidth=100, fontId="1_latin_rse")
}
)";
    Parser p(Lexer(input), CommandConfig(), "font_config.json", "1_latin_frlg", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    REQUIRE(program->Texts.size() == 7);
    std::string defaultTest = "Test»{BLAH} and a bunch of extra stuff to\\n\noverflow the line$";
    REQUIRE(program->Texts[0].Value == defaultTest);
    std::string testBlank = "FooBar\\n\nand\\l\na\\l\nbunch\\l\nof\\l\nextra\\l\nstuff\\l\nto\\l\noverflow\\l\nthe\\l\nline$";
    REQUIRE(program->Texts[1].Value == testBlank);
    std::string test100 = "FooBar and\\n\na bunch of\\l\nextra\\l\nstuff to\\l\noverflow\\l\nthe line$";
    REQUIRE(program->Texts[2].Value == test100);
    REQUIRE(program->Texts[3].Value == test100);
    std::string otherFont = "aaaa aaa aa aaa aa aaa aa aaa aa aaa aa\\n\naaa$";
    REQUIRE(program->Texts[4].Value == otherFont);
    std::string defaultFont = "aaaa aaa aa aaa aa aaa aa aaa aa\\n\naaa aa aaa$";
    REQUIRE(program->Texts[5].Value == defaultFont);
    std::string namedParams = "aaaa\\n\naaa\\n\naa\\l\na$";
    REQUIRE(program->Texts[6].Value == namedParams);
}

TEST_CASE("TestMovementStatements")
{
    std::string input = R"(
movement MyMovement {
	walk_up
	walk_down walk_left
	step_end
}

movement MyMovement2 {
}

movement MyMovement3 {
	run_up * 3
	face_down
	delay_16*2
}

script MyScript {
	applymovement(moves(
		walk_up * 4
		face_left, face_down
	))
}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    REQUIRE(program->TopLevelStatements.size() == 5);
    testMovement(program->TopLevelStatements[0].get(), "MyMovement", {"walk_up", "walk_down", "walk_left", "step_end"});
    testMovement(program->TopLevelStatements[1].get(), "MyMovement2", {});
    testMovement(program->TopLevelStatements[2].get(), "MyMovement3", {"run_up", "run_up", "run_up", "face_down", "delay_16", "delay_16"});
    testMovement(program->TopLevelStatements[4].get(), "MyScript_Movement_0", {"walk_up", "walk_up", "walk_up", "walk_up", "face_left", "face_down"});
}

static void testMovement(const Statement* stmt, const std::string& expectedName, const std::vector<std::string>& expectedCommands)
{
    auto* movementStmt = dynamic_cast<const MovementStatement*>(stmt);
    REQUIRE(movementStmt != nullptr);
    CHECK(movementStmt->Name.Value == expectedName);
    REQUIRE(movementStmt->MovementCommands.size() == expectedCommands.size());
    for (int i = 0; i < int(expectedCommands.size()); i++) {
        CAPTURE(i);
        CHECK(movementStmt->MovementCommands[i].Literal == expectedCommands[i]);
    }
}

TEST_CASE("TestMartStatements")
{
    std::string input = R"(
mart NormalMart {
	ITEM_LAVA_COOKIE
	ITEM_MOOMOO_MILK
	ITEM_RARE_CANDY
	ITEM_LEMONADE
	ITEM_BERRY_JUICE
}

mart EmptyMart {
}

mart EarlyTerminatedMart {
	ITEM_LAVA_COOKIE
	ITEM_MOOMOO_MILK
	ITEM_NONE
	ITEM_RARE_CANDY
	ITEM_LEMONADE
	ITEM_BERRY_JUICE
}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    REQUIRE(program->TopLevelStatements.size() == 3);
    testMart(program->TopLevelStatements[0].get(), "NormalMart", {"ITEM_LAVA_COOKIE", "ITEM_MOOMOO_MILK", "ITEM_RARE_CANDY", "ITEM_LEMONADE", "ITEM_BERRY_JUICE"});
    testMart(program->TopLevelStatements[1].get(), "EmptyMart", {});
    // ITEM_NONE only terminates the array early upon emission, not when parsing.
    testMart(program->TopLevelStatements[2].get(), "EarlyTerminatedMart", {"ITEM_LAVA_COOKIE", "ITEM_MOOMOO_MILK", "ITEM_NONE", "ITEM_RARE_CANDY", "ITEM_LEMONADE", "ITEM_BERRY_JUICE"});
}

static void testMart(const Statement* stmt, const std::string& expectedName, const std::vector<std::string>& expectedItems)
{
    auto* martStmt = dynamic_cast<const MartStatement*>(stmt);
    REQUIRE(martStmt != nullptr);
    CHECK(martStmt->Name.Value == expectedName);
    REQUIRE(martStmt->Items.size() == expectedItems.size());
    for (int i = 0; i < int(expectedItems.size()); i++) {
        CAPTURE(i);
        CHECK(martStmt->Items[i] == expectedItems[i]);
    }
}

TEST_CASE("TestMapScriptStatements")
{
    std::string input = R"(
mapscripts MyMap_MapScripts {
	MAP_SCRIPT_ON_TRANSITION: MyMap_OnTransition
	MAP_SCRIPT_ON_RESUME: MyMap_OnResume
	MAP_SCRIPT_ON_TRANSITION {
		lock
		release
	}
	MAP_SCRIPT_ON_FRAME_TABLE [
		VAR_LITTLEROOT_INTRO_STATE, 1: MyMap_OnFrame_FirstThing
		VAR_LITTLEROOT_INTRO_STATE    + 2, 1+ BASE_THING: MyMap_OnFrame_2
		VAR_OTHER, 3 {
			lock
			foo(1, 2)
			release
		}
	]
	MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE [
		VAR_TEMP_1, 0 { foo }
		VAR_TEMP_1, 1 { some more commands }
	]
}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    REQUIRE(program->TopLevelStatements.size() == 1);
    auto* stmt = dynamic_cast<const MapScriptsStatement*>(program->TopLevelStatements[0].get());
    REQUIRE(stmt != nullptr);
    CHECK(stmt->Name.Value == "MyMap_MapScripts");
    REQUIRE(stmt->MapScripts.size() == 3);
    testNamedMapScript(stmt->MapScripts[0], "MyMap_OnTransition", "MAP_SCRIPT_ON_TRANSITION");
    testNamedMapScript(stmt->MapScripts[1], "MyMap_OnResume", "MAP_SCRIPT_ON_RESUME");
    testScriptedMapScript(stmt->MapScripts[2], "MyMap_MapScripts_MAP_SCRIPT_ON_TRANSITION", "MAP_SCRIPT_ON_TRANSITION", 2);

    REQUIRE(stmt->TableMapScripts.size() == 2);
    testTableMapScript(stmt->TableMapScripts[0], "MyMap_MapScripts_MAP_SCRIPT_ON_FRAME_TABLE", "MAP_SCRIPT_ON_FRAME_TABLE", 3);
    testTableMapScriptEntry(stmt->TableMapScripts[0].Entries[0], "VAR_LITTLEROOT_INTRO_STATE", "1", "MyMap_OnFrame_FirstThing");
    testTableMapScriptEntry(stmt->TableMapScripts[0].Entries[1], "VAR_LITTLEROOT_INTRO_STATE + 2", "1 + BASE_THING", "MyMap_OnFrame_2");
    testScriptedTableMapScriptEntry(stmt->TableMapScripts[0].Entries[2], "VAR_OTHER", "3", "MyMap_MapScripts_MAP_SCRIPT_ON_FRAME_TABLE_2", 3);
    testTableMapScript(stmt->TableMapScripts[1], "MyMap_MapScripts_MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE", "MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE", 2);
    testScriptedTableMapScriptEntry(stmt->TableMapScripts[1].Entries[0], "VAR_TEMP_1", "0", "MyMap_MapScripts_MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE_0", 1);
    testScriptedTableMapScriptEntry(stmt->TableMapScripts[1].Entries[1], "VAR_TEMP_1", "1", "MyMap_MapScripts_MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE_1", 3);
}

static void testNamedMapScript(const MapScript& mapScript, const std::string& expectedName, const std::string& expectedType)
{
    CHECK(mapScript.Name == expectedName);
    CHECK(mapScript.Type.Literal == expectedType);
    CHECK_MESSAGE(mapScript.Script == nullptr, "mapScript is supposed to be nil");
}

static void testScriptedMapScript(const MapScript& mapScript, const std::string& expectedName, const std::string& expectedType, int expectedNumStatements)
{
    CHECK(mapScript.Name == expectedName);
    CHECK(mapScript.Type.Literal == expectedType);
    REQUIRE_MESSAGE(mapScript.Script != nullptr, "mapScript.Script is not supposed to be nil");
    CHECK(int(mapScript.Script->Body->Statements.size()) == expectedNumStatements);
}

static void testTableMapScript(const TableMapScript& mapScript, const std::string& expectedName, const std::string& expectedType, int expectedNumEntries)
{
    CHECK(mapScript.Name == expectedName);
    CHECK(mapScript.Type.Literal == expectedType);
    CHECK(int(mapScript.Entries.size()) == expectedNumEntries);
}

static void testTableMapScriptEntry(const TableMapScriptEntry& mapScriptEntry, const std::string& expectedCondition, const std::string& expectedComparison, const std::string& expectedName)
{
    CHECK(mapScriptEntry.Condition.Literal == expectedCondition);
    CHECK(mapScriptEntry.Comparison == expectedComparison);
    CHECK(mapScriptEntry.Name == expectedName);
    CHECK_MESSAGE(mapScriptEntry.Script == nullptr, "mapScriptEntry.Script is supposed to be nil");
}

static void testScriptedTableMapScriptEntry(const TableMapScriptEntry& mapScriptEntry, const std::string& expectedCondition, const std::string& expectedComparison, const std::string& expectedName, int expectedNumStatements)
{
    CHECK(mapScriptEntry.Condition.Literal == expectedCondition);
    CHECK(mapScriptEntry.Comparison == expectedComparison);
    CHECK(mapScriptEntry.Name == expectedName);
    REQUIRE_MESSAGE(mapScriptEntry.Script != nullptr, "mapScriptEntry.Script is supposed to be nil");
    CHECK(int(mapScriptEntry.Script->Body->Statements.size()) == expectedNumStatements);
}

TEST_CASE("TestScopeModifiers")
{
    std::string input = R"(
script Script1 {}
script(local) Script2 {}
script(global) Script3 {}
text Text1 {"test"}
text(local) Text2 {"test"}
text(global) Text3 {"test"}
movement Movement1 {}
movement(local) Movement2 {}
movement(global) Movement3 {}
mapscripts MapScripts1 {}
mapscripts(local) MapScripts2 {}
mapscripts(global) MapScripts3 {}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    REQUIRE(program->TopLevelStatements.size() == 12);
    std::vector<Type> expectedScopes = {
        GLOBAL,
        LOCAL,
        GLOBAL,
        GLOBAL,
        LOCAL,
        GLOBAL,
        LOCAL,
        LOCAL,
        GLOBAL,
        GLOBAL,
        LOCAL,
        GLOBAL,
    };
    for (int i = 0; i < int(expectedScopes.size()); i++) {
        testScope(i, program->TopLevelStatements[i].get(), expectedScopes[i]);
    }
}

static void testScope(int i, const Statement* statement, const Type& expectedScope)
{
    CAPTURE(i);
    if (auto* script = dynamic_cast<const ScriptStatement*>(statement)) {
        CHECK(script->Scope == expectedScope);
    } else if (auto* text = dynamic_cast<const TextStatement*>(statement)) {
        CHECK(text->Scope == expectedScope);
    } else if (auto* movement = dynamic_cast<const MovementStatement*>(statement)) {
        CHECK(movement->Scope == expectedScope);
    } else if (auto* mapscripts = dynamic_cast<const MapScriptsStatement*>(statement)) {
        CHECK(mapscripts->Scope == expectedScope);
    }
}

TEST_CASE("TestConstants")
{
    std::string input = R"(
const FOO = 2
const BAR = FLAG_TEMP_1 +   3
	- FLAG_BASE   const PROF_BIRCH = FOO+1
const PROF_ELM = PROF_BIRCH - 1

script Script1 {
	command1(FOO)
	command2(1, 2 + BAR)
	command3(2, (PROF_ELM) - ((PROF_BIRCH + FOO)))
	if (flag(PROF_ELM)) {}
	if (var(PROF_BIRCH) == PROF_ELM +1) {}
	switch (var(PROF_ELM)) {
		case FOO: commandfood()
		default: command()
	}
}

mapscripts MyMapScript {
	MAP_SCRIPT_ON_FRAME_TABLE [
		PROF_ELM, FOO: MyOnFrameScript
	]
}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    auto* script = dynamic_cast<const ScriptStatement*>(program->TopLevelStatements[0].get());
    REQUIRE(script != nullptr);
    auto* command1 = dynamic_cast<const CommandStatement*>(script->Body->Statements[0].get());
    REQUIRE(command1 != nullptr);
    auto* command2 = dynamic_cast<const CommandStatement*>(script->Body->Statements[1].get());
    REQUIRE(command2 != nullptr);
    auto* command3 = dynamic_cast<const CommandStatement*>(script->Body->Statements[2].get());
    REQUIRE(command3 != nullptr);
    testConstant("2", command1->Args[0]);
    testConstant("2 + FLAG_TEMP_1 + 3 - FLAG_BASE", command2->Args[1]);
    testConstant("( 2 + 1 - 1 ) - ( ( 2 + 1 + 2 ) )", command3->Args[1]);

    auto* if1 = dynamic_cast<const IfStatement*>(script->Body->Statements[3].get());
    REQUIRE(if1 != nullptr);
    auto* op1 = dynamic_cast<const OperatorExpression*>(if1->Consequence->Expression.get());
    REQUIRE(op1 != nullptr);
    testConstant("2 + 1 - 1", op1->Operand.Literal);

    auto* if2 = dynamic_cast<const IfStatement*>(script->Body->Statements[4].get());
    REQUIRE(if2 != nullptr);
    auto* op2 = dynamic_cast<const OperatorExpression*>(if2->Consequence->Expression.get());
    REQUIRE(op2 != nullptr);
    testConstant("2 + 1", op2->Operand.Literal);
    testConstant("2 + 1 - 1 + 1", op2->ComparisonValue);

    auto* sw = dynamic_cast<const SwitchStatement*>(script->Body->Statements[5].get());
    REQUIRE(sw != nullptr);
    testConstant("2 + 1 - 1", sw->Operand.Literal);
    testConstant("2", sw->Cases[0]->Value.Literal);

    auto* ms = dynamic_cast<const MapScriptsStatement*>(program->TopLevelStatements[1].get());
    REQUIRE(ms != nullptr);
    const TableMapScriptEntry& frame = ms->TableMapScripts[0].Entries[0];
    testConstant("2 + 1 - 1", frame.Condition.Literal);
    testConstant("2", frame.Comparison);
}

static void testConstant(const std::string& expected, const std::string& actual)
{
    CHECK(actual == expected);
}

TEST_CASE("TestLabelStatements")
{
    std::string input = R"(
script MyScript {
	lock
MyLabel:
	foo(1, 2)
MyLabel2(global): bar
	release
}

script MyScript2 {MyLabel3:}
)";
    Parser p(Lexer(input), CommandConfig(), "font_config.json", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();
    REQUIRE(program->TopLevelStatements.size() == 2);

    struct test {
        std::vector<labelTest> expectedLabels;
    };
    std::vector<test> tests = {
        {
            {
                {1, "MyLabel", false},
                {3, "MyLabel2", true},
            },
        },
        {
            {
                {0, "MyLabel3", false},
            },
        },
    };

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        const Statement* stmt = program->TopLevelStatements[i].get();
        if (!testLabels(stmt, tt.expectedLabels)) {
            return;
        }
    }
}

static bool testLabels(const Statement* s, const std::vector<labelTest>& expectedLabels)
{
    CHECK(s->TokenLiteral() == "script");
    if (s->TokenLiteral() != "script") {
        return false;
    }

    auto* scriptStmt = dynamic_cast<const ScriptStatement*>(s);
    CHECK(scriptStmt != nullptr);
    if (scriptStmt == nullptr) {
        return false;
    }

    CHECK_MESSAGE(scriptStmt->Body != nullptr, "scriptStmt.Body was nil");
    if (scriptStmt->Body == nullptr) {
        return false;
    }

    for (const labelTest& expectedLabelTest : expectedLabels) {
        const Statement* expectedLabel = scriptStmt->Body->Statements[expectedLabelTest.commandIndex].get();
        auto* labelStmt = dynamic_cast<const LabelStatement*>(expectedLabel);
        CHECK(labelStmt != nullptr);
        if (labelStmt == nullptr) {
            return false;
        }

        CHECK(labelStmt->Name.Value == expectedLabelTest.name);
        if (labelStmt->Name.Value != expectedLabelTest.name) {
            return false;
        }

        CHECK(labelStmt->IsGlobal == expectedLabelTest.isGlobal);
        if (labelStmt->IsGlobal != expectedLabelTest.isGlobal) {
            return false;
        }
    }

    return true;
}

TEST_CASE("TestAutoVarCommandsSwitchStatement")
{
    std::string input = R"(
script Test {
	switch (multichoice(0, 0, MULTI_WHERES_RAYQUAZA, FALSE)) {
		case 2:
			two()
		case 1:
		case 0:
			oneandzero()
	}
	switch (specialvar(VAR_FOO, DoSpecialThing)) {
		case 4:
			four()
		case 5:
		case 6:
			fiveandsix()
	}
}
)";
    CommandConfig newCommandConfig;
    newCommandConfig.AutoVarCommands = {
        {"multichoice", {"VAR_MULTICHOICE_RESULT", std::nullopt}},
        {"specialvar", {"", 0}},
    };
    Parser p(Lexer(input), newCommandConfig, "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    auto* scriptStmt = dynamic_cast<const ScriptStatement*>(program->TopLevelStatements[0].get());
    REQUIRE(scriptStmt != nullptr);
    auto* multichoiceStmt = dynamic_cast<const CommandStatement*>(scriptStmt->Body->Statements[0].get());
    REQUIRE(multichoiceStmt != nullptr);
    REQUIRE(multichoiceStmt->Name.Value == "multichoice");
    REQUIRE(multichoiceStmt->Args.size() == 4);
    auto* switchStmt = dynamic_cast<const SwitchStatement*>(scriptStmt->Body->Statements[1].get());
    REQUIRE(switchStmt != nullptr);
    REQUIRE(switchStmt->Operand.Literal == "VAR_MULTICHOICE_RESULT");
    REQUIRE(switchStmt->Cases.size() == 3);
    REQUIRE_MESSAGE(switchStmt->DefaultCase == nullptr, "switchStmt.DefaultCase is expected to be nil");
    testSwitchCase(switchStmt->Cases[0].get(), "2", 1);
    testSwitchCase(switchStmt->Cases[1].get(), "1", 0);
    testSwitchCase(switchStmt->Cases[2].get(), "0", 1);

    auto* specialvar = dynamic_cast<const CommandStatement*>(scriptStmt->Body->Statements[2].get());
    REQUIRE(specialvar != nullptr);
    REQUIRE(specialvar->Name.Value == "specialvar");
    REQUIRE(specialvar->Args.size() == 2);
    switchStmt = dynamic_cast<const SwitchStatement*>(scriptStmt->Body->Statements[3].get());
    REQUIRE(switchStmt != nullptr);
    REQUIRE(switchStmt->Operand.Literal == "VAR_FOO");
    REQUIRE(switchStmt->Cases.size() == 3);
    REQUIRE_MESSAGE(switchStmt->DefaultCase == nullptr, "switchStmt.DefaultCase is expected to be nil");
    testSwitchCase(switchStmt->Cases[0].get(), "4", 1);
    testSwitchCase(switchStmt->Cases[1].get(), "5", 0);
    testSwitchCase(switchStmt->Cases[2].get(), "6", 1);
}

// The parse error test cases live in tests/fixtures/parse_errors, one
// directory per case. See tests/fixtures/README.md for the layout.
static const std::string parseErrorFixturesDir = "tests/fixtures/parse_errors";

TEST_CASE("TestParseErrorFixtures")
{
    std::vector<std::filesystem::directory_entry> entries = readDir(parseErrorFixturesDir);
    REQUIRE(entries.size() > 0);
    for (const std::filesystem::directory_entry& entry : entries) {
        std::string name = entry.path().filename().string();
        CAPTURE(name);
        bool isDir = entry.symlink_status().type() == std::filesystem::file_type::directory;
        CHECK_MESSAGE(isDir, "every case must be a directory");
        if (!isDir) {
            continue;
        }
        runParseErrorFixture(parseErrorFixturesDir + "/" + name);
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

// runParseErrorFixture parses a case's input.pory and checks that it fails
// with exactly the ParseError described by expected_error.txt.
static void runParseErrorFixture(const std::string& dir)
{
    std::vector<std::filesystem::directory_entry> entries = readDir(dir);
    // A case directory holds exactly these two files.
    std::map<std::string, bool> files;
    for (const std::filesystem::directory_entry& entry : entries) {
        std::string name = entry.path().filename().string();
        REQUIRE_MESSAGE((name == "input.pory" || name == "expected_error.txt"), fmtSprintf("unexpected file %s in case directory", name));
        files[name] = true;
    }
    REQUIRE_MESSAGE(files["input.pory"], "case has no input.pory");
    REQUIRE_MESSAGE(files["expected_error.txt"], "case has no expected_error.txt");

    ParseError expected = parseExpectedError(readFixture(dir, "expected_error.txt"));
    // Every case is parsed with the configuration given in the README.
    CommandConfig newCommandConfig;
    newCommandConfig.AutoVarCommands = {
        {"specialvar", {"", 2}},
    };
    Parser p(Lexer(readFixture(dir, "input.pory")), newCommandConfig, "font_config.json", "", 0, {});
    try {
        p.ParseProgram();
        FAIL_CHECK(fmtSprintf("expected error '%s', but no error occurred", expected.Message));
    } catch (const ParseError& parseErr) {
        std::string expectedText = fmtSprintf("line %d: %s", expected.LineNumberStart, expected.Message);
        CHECK(std::string(parseErr.what()) == expectedText);
        CHECK(parseErr.Message == expected.Message);
        struct positionRow {
            std::string key;
            int expected = 0;
            int got = 0;
        };
        std::vector<positionRow> positions = {
            {"line_start", expected.LineNumberStart, parseErr.LineNumberStart},
            {"line_end", expected.LineNumberEnd, parseErr.LineNumberEnd},
            {"char_start", expected.CharStart, parseErr.CharStart},
            {"char_end", expected.CharEnd, parseErr.CharEnd},
            {"utf8_char_start", expected.Utf8CharStart, parseErr.Utf8CharStart},
            {"utf8_char_end", expected.Utf8CharEnd, parseErr.Utf8CharEnd},
        };
        for (const positionRow& position : positions) {
            CAPTURE(position.key);
            CHECK(position.got == position.expected);
        }
    } catch (const std::exception& e) {
        FAIL_CHECK(fmtSprintf("expected a ParseError, but got '%s'", e.what()));
    }
}

// parseExpectedError reads expected_error.txt, which has one key=value per
// line. It is strict, so that a typo fails the case instead of being ignored.
static ParseError parseExpectedError(const std::string& text)
{
    REQUIRE_MESSAGE(stringsIndex(text, "\r") == -1, "expected_error.txt contains a carriage return; use LF line endings");
    Token tok1;
    Token tok2;
    std::string message;
    struct positionRow {
        std::string key;
        int* value = nullptr;
    };
    std::vector<positionRow> positions = {
        {"line_start", &tok1.LineNumber},
        {"line_end", &tok2.EndLineNumber},
        {"char_start", &tok1.StartCharIndex},
        {"char_end", &tok2.EndCharIndex},
        {"utf8_char_start", &tok1.StartUtf8CharIndex},
        {"utf8_char_end", &tok2.EndUtf8CharIndex},
    };
    std::map<std::string, bool> seen;
    for (const std::string& line : stringsSplit(text, "\n")) {
        if (line == "") {
            continue;
        }
        CAPTURE(line);
        int i = stringsIndex(line, "=");
        REQUIRE_MESSAGE(i != -1, "expected_error.txt: expected key=value");
        std::string key = line.substr(0, i);
        std::string value = line.substr(i + 1);
        REQUIRE_MESSAGE(value != "", "expected_error.txt: expected key=value");
        REQUIRE_MESSAGE(!seen[key], "expected_error.txt: repeated key");
        seen[key] = true;
        if (key == "message") {
            message = value;
            continue;
        }
        bool known = false;
        for (const positionRow& position : positions) {
            if (position.key != key) {
                continue;
            }
            known = true;
            // Digits only, since std::stoi would also accept a sign. The
            // bound is a signed 32-bit int, so the Go and C++ runners agree.
            REQUIRE_MESSAGE(value.find_first_not_of("0123456789") == std::string::npos, "expected_error.txt: expected a non-negative 32-bit integer");
            REQUIRE_NOTHROW_MESSAGE(*position.value = std::stoi(value), "expected_error.txt: expected a non-negative 32-bit integer");
        }
        REQUIRE_MESSAGE(known, "expected_error.txt: unknown key");
    }
    REQUIRE_MESSAGE(seen["message"], "expected_error.txt: missing key 'message'");
    for (const positionRow& position : positions) {
        REQUIRE_MESSAGE(seen[position.key], fmtSprintf("expected_error.txt: missing key '%s'", position.key));
    }
    return NewRangeParseError(tok1, tok2, message);
}

// readFixture returns the exact bytes of a fixture file.
static std::string readFixture(const std::string& dir, const std::string& name)
{
    std::ifstream file(dir + "/" + name, std::ios::binary);
    REQUIRE(file.is_open());
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

TEST_CASE("TestTextLineWidthWarnings")
{
    // Text block with a line that exceeds the max width should produce a warning.
    // Using testFontID ("TEST") where each char is 10px wide and space is 10px.
    // "ABCDEFGHIJK" = 11 chars * 10px = 110px, maxLineLength=100 -> warning
    std::string input = R"(
text MyText {
	"ABCDEFGHIJK"
}
)";
    Parser p = NewLintParser(Lexer(input), CommandConfig(), "font_config.json", testFontID, 100);
    std::unique_ptr<Program> program = p.ParseProgram();
    REQUIRE(program->Warnings.size() != 0);
    CHECK_MESSAGE(stringsIndex(program->Warnings[0].Message, "exceeds maximum width") != -1, fmtSprintf("expected warning message about exceeding width, got: %s", program->Warnings[0].Message));
}

TEST_CASE("TestTextLineWidthNoWarningWhenWithinLimit")
{
    // "ABCDE" = 5 chars * 10px = 50px, maxLineLength=100 -> no warning
    std::string input = R"(
text MyText {
	"ABCDE"
}
)";
    Parser p = NewLintParser(Lexer(input), CommandConfig(), "font_config.json", testFontID, 100);
    std::unique_ptr<Program> program = p.ParseProgram();
    CHECK(program->Warnings.size() == 0);
}

TEST_CASE("TestFormatDoesNotProduceWarnings")
{
    // format() handles its own wrapping, so it should NOT produce line width warnings.
    std::string input = R"(
text MyText {
	format("ABCDEFGHIJKLMNOPQRSTUVWXYZ")
}
)";
    Parser p = NewLintParser(Lexer(input), CommandConfig(), "font_config.json", testFontID, 100);
    std::unique_ptr<Program> program = p.ParseProgram();
    CHECK(program->Warnings.size() == 0);
}

TEST_CASE("TestCommandInlineStringWarning")
{
    // Command with inline string that's too long should produce a warning.
    std::string input = R"(
script MyScript {
	msgbox("ABCDEFGHIJK")
}
)";
    Parser p = NewLintParser(Lexer(input), CommandConfig(), "font_config.json", testFontID, 100);
    std::unique_ptr<Program> program = p.ParseProgram();
    REQUIRE(program->Warnings.size() != 0);
}

TEST_CASE("TestAutoStringWarningLineNumbers")
{
    // AUTOSTRING with a too-long line should report the correct source line number
    // and character range.
    // Line 1: (empty)
    // Line 2: text MyText {
    // Line 3:     "Short
    // Line 4:     ABCDEFGHIJK
    // Line 5:     End"
    // Line 6: }
    // The second logical line (ABCDEFGHIJK, 11 chars * 10px = 110px) exceeds maxWidth=100
    // and should report line 4 as the source line.
    // "ABCDEFGHIJK" starts at column 4 (0-indexed) after 4 spaces of indentation,
    // and ends at column 15 (exclusive).
    std::string input = R"(
text MyText {
    "Short
    ABCDEFGHIJK
    End"
}
)";
    Parser p = NewLintParser(Lexer(input), CommandConfig(), "font_config.json", testFontID, 100);
    std::unique_ptr<Program> program = p.ParseProgram();
    REQUIRE(program->Warnings.size() != 0);
    Warning w = program->Warnings[0];
    CHECK(w.LineNumberStart == 4);
    CHECK(w.Utf8CharStart == 4);
    CHECK(w.OverflowUtf8CharStart == 14);
    CHECK(w.Utf8CharEnd == 15);
}

TEST_CASE("TestManualLineBreakSubSegmentWarning")
{
    // Single-line STRING with a manual \n line break.
    // "Short\nABCDEFGHIJK" — the first segment "Short" is fine,
    // the second "ABCDEFGHIJK" (11*10=110px) exceeds maxWidth=100.
    // The warning's char range should cover only the "ABCDEFGHIJK" segment.
    //
    // Layout (0-indexed columns):
    //   Line 0:  (empty)
    //   Line 1:  text MyText {
    //   Line 2:  \t"Short\nABCDEFGHIJK"
    //
    // The opening quote is at col 1 (after tab). Content starts at col 2.
    // "Short\n" = 7 chars, so "ABCDEFGHIJK" starts at col 2+7=9.
    // "ABCDEFGHIJK" is 11 chars, ending at col 9+11=20.
    std::string input = "\ntext MyText {\n\t\"Short\\nABCDEFGHIJK\"\n}\n";
    Parser p = NewLintParser(Lexer(input), CommandConfig(), "font_config.json", testFontID, 100);
    std::unique_ptr<Program> program = p.ParseProgram();
    REQUIRE(program->Warnings.size() == 1);
    Warning w = program->Warnings[0];
    CHECK(w.Utf8CharStart == 9);
    CHECK(w.OverflowUtf8CharStart == 19);
    CHECK(w.Utf8CharEnd == 20);
}

TEST_CASE("TestLineTooLongWarningWithTextReplacements")
{
    // Widths are validated on the replaced text, but warning positions must
    // point at the original source. Each input is on its own line after a
    // tab, so the string's content starts at column 2. TEST font glyphs are
    // 10px and control codes are 100px, so with maxWidth=100 the 11th glyph
    // overflows.
    struct test {
        std::string source;
        int utf8CharStart = 0;
        int overflowUtf8CharStart = 0;
        int utf8CharEnd = 0;
        int charStart = 0;
        int overflowCharStart = 0;
        int charEnd = 0;
    };
    std::vector<test> tests = {
        // "\e" -> "é" shrinks the text. Overflow is at "G" (11th glyph).
        {R"(\e\e\e\eABCDEFGHIJK)", 2, 16, 21, 2, 16, 21},
        // "\au" -> "{UP_ARROW}" grows the text. Overflow is at "\au".
        {R"(Hi\auABCDEFG)", 2, 4, 14, 2, 4, 14},
        // Multi-byte source characters mixed with replacements. Overflow is
        // at "I" (11th glyph).
        {R"(é\eABCDEFGHIJ)", 2, 13, 15, 2, 14, 16},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.source);
        std::string input = "text MyText {\n\t\"" + tt.source + "\"\n}\n";
        Parser p = NewLintParser(Lexer(input), CommandConfig(), "font_config.json", testFontID, 100);
        std::unique_ptr<Program> program = p.ParseProgram();
        REQUIRE(program->Warnings.size() == 1);
        Warning w = program->Warnings[0];
        CHECK(w.LineNumberStart == 2);
        CHECK(w.LineNumberEnd == 2);
        CHECK(w.Utf8CharStart == tt.utf8CharStart);
        CHECK(w.OverflowUtf8CharStart == tt.overflowUtf8CharStart);
        CHECK(w.Utf8CharEnd == tt.utf8CharEnd);
        CHECK(w.CharStart == tt.charStart);
        CHECK(w.OverflowCharStart == tt.overflowCharStart);
        CHECK(w.CharEnd == tt.charEnd);
    }
}

TEST_CASE("TestLineTooLongWarningWithNewlineTextReplacement")
{
    // A replacement that inserts a real newline splits one source line into
    // two logical lines. The second one must still map back to its source
    // position.
    std::string input = "text MyText {\n\t\"Hi\\zABCDEFGHIJK\"\n}\n";
    Parser p = NewLintParser(Lexer(input), CommandConfig(), "font_config.json", testFontID, 100);
    FontConfig fc;
    fc.TextReplacements = {{R"(\z)", "\n", false}};
    fc.compileReplacements();
    p.fonts = fc;
    std::unique_ptr<Program> program = p.ParseProgram();
    REQUIRE(program->Warnings.size() == 1);
    Warning w = program->Warnings[0];
    CHECK(w.LineNumberStart == 2);
    CHECK(w.Utf8CharStart == 6);
    CHECK(w.OverflowUtf8CharStart == 16);
    CHECK(w.Utf8CharEnd == 17);
}

TEST_CASE("TestNoFontConfigNoWarnings")
{
    // When no font config is provided, validation should be silently skipped.
    std::string input = R"(
text MyText {
	"ABCDEFGHIJKLMNOPQRSTUVWXYZ"
}
)";
    Parser p = NewLintParser(Lexer(input), CommandConfig(), "", "", 0);
    std::unique_ptr<Program> program = p.ParseProgram();
    CHECK(program->Warnings.size() == 0);
}

TEST_CASE("TestTextReplacementsIntegration")
{
    std::string input = R"(text MyText {
	"Hello \m and \f"
}
script MyScript {
	msgbox("Wait \h30 \qohi\qc")
})";

    Parser p(Lexer(input), CommandConfig(), "font_config.json", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    REQUIRE(program->Texts.size() >= 2);

    std::string inlineTextValue = program->Texts[0].Value;
    std::string expectedInline = "Wait {PAUSE_30} “hi”$";
    CHECK(inlineTextValue == expectedInline);

    std::string textValue = program->Texts[1].Value;
    std::string expectedText = "Hello ♂ and ♀$";
    CHECK(textValue == expectedText);
}

TEST_CASE("TestTextReplacementsNoConfigFile")
{
    std::string input = R"(
text MyText {
	"Blah blah \m"
}
)";
    Parser p(Lexer(input), CommandConfig(), "", "", 0, {});
    std::unique_ptr<Program> program = p.ParseProgram();

    REQUIRE(program->Texts.size() >= 1);
    std::string textValue = program->Texts[0].Value;
    CHECK(textValue == R"(Blah blah \m$)");
}

// Go 3.6.1 has a bug in each of the cases from here on, and gives other results.
static void runParseErrorTests(const std::vector<parseErrorTest>& tests, const std::string& defaultFontID)
{
    for (const parseErrorTest& tt : tests) {
        CAPTURE(tt.input);
        Parser p(Lexer(tt.input), CommandConfig(), "font_config.json", defaultFontID, 0, {});
        try {
            p.ParseProgram();
            FAIL_CHECK(fmtSprintf("expected error '%s', but no error occurred", tt.expectedMessage));
        } catch (const ParseError& e) {
            CHECK(e.Message == tt.expectedMessage);
            CHECK(std::string(e.what()) == fmtSprintf("line %d: %s", tt.expectedLineStart, tt.expectedMessage));
            CHECK(e.LineNumberStart == tt.expectedLineStart);
            CHECK(e.LineNumberEnd == tt.expectedLineEnd);
            CHECK(e.CharStart == tt.expectedCharStart);
            CHECK(e.CharEnd == tt.expectedCharEnd);
            CHECK(e.Utf8CharStart == tt.expectedUtf8CharStart);
            CHECK(e.Utf8CharEnd == tt.expectedUtf8CharEnd);
        }
    }
}

// Go lets an "||" that follows "A && B && C" or "A && (B)" bind tighter than the "&&".
TEST_CASE("AndOrPrecedence")
{
    struct test {
        std::string expression;
        std::string expected;
    };
    std::vector<test> tests = {
        {"flag(A) && flag(B) && flag(C) || flag(D)", "(((FLAG(A) == TRUE) && (FLAG(B) == TRUE)) && (FLAG(C) == TRUE)) || (FLAG(D) == TRUE)"},
        {"flag(A) && (flag(B)) || flag(C)", "((FLAG(A) == TRUE) && (FLAG(B) == TRUE)) || (FLAG(C) == TRUE)"},
        {"flag(A) && flag(B) && flag(C) && flag(D) || flag(E)", "(((FLAG(A) == TRUE) && (FLAG(B) == TRUE)) && ((FLAG(C) == TRUE) && (FLAG(D) == TRUE))) || (FLAG(E) == TRUE)"},
        {"flag(A) && flag(B) && flag(C) || flag(D) && flag(E)", "(((FLAG(A) == TRUE) && (FLAG(B) == TRUE)) && (FLAG(C) == TRUE)) || ((FLAG(D) == TRUE) && (FLAG(E) == TRUE))"},
        {"flag(A) || flag(B) && flag(C) && flag(D) || flag(E)", "(FLAG(A) == TRUE) || ((((FLAG(B) == TRUE) && (FLAG(C) == TRUE)) && (FLAG(D) == TRUE)) || (FLAG(E) == TRUE))"},
        {"flag(A) && (flag(B)) && flag(C) || flag(D)", "((FLAG(A) == TRUE) && ((FLAG(B) == TRUE) && (FLAG(C) == TRUE))) || (FLAG(D) == TRUE)"},
        {"flag(A) && flag(B) && (flag(C)) || flag(D)", "(((FLAG(A) == TRUE) && (FLAG(B) == TRUE)) && (FLAG(C) == TRUE)) || (FLAG(D) == TRUE)"},
        {"flag(A) && (flag(B) || flag(C)) || flag(D)", "((FLAG(A) == TRUE) && ((FLAG(B) == TRUE) || (FLAG(C) == TRUE))) || (FLAG(D) == TRUE)"},
        {"flag(A) && (flag(B) || flag(C)) && flag(D) || flag(E)", "((FLAG(A) == TRUE) && (((FLAG(B) == TRUE) || (FLAG(C) == TRUE)) && (FLAG(D) == TRUE))) || (FLAG(E) == TRUE)"},
        {"(flag(A) && flag(B) && flag(C) || flag(D)) && flag(E)", "((((FLAG(A) == TRUE) && (FLAG(B) == TRUE)) && (FLAG(C) == TRUE)) || (FLAG(D) == TRUE)) && (FLAG(E) == TRUE)"},
        {"!(flag(A) && flag(B) && flag(C) || flag(D))", "(((FLAG(A) != TRUE) || (FLAG(B) != TRUE)) || (FLAG(C) != TRUE)) && (FLAG(D) != TRUE)"},
        {"flag(A) && !(flag(B) && flag(C) && flag(D) || flag(E))", "(FLAG(A) == TRUE) && ((((FLAG(B) != TRUE) || (FLAG(C) != TRUE)) || (FLAG(D) != TRUE)) && (FLAG(E) != TRUE))"},
        {"flag(A) && !(flag(B)) || flag(C)", "((FLAG(A) == TRUE) && (FLAG(B) != TRUE)) || (FLAG(C) == TRUE)"},
        {"!(flag(A) && !(flag(B)) || flag(C))", "((FLAG(A) != TRUE) || (FLAG(B) == TRUE)) && (FLAG(C) != TRUE)"},
        {"!(flag(A) && flag(B) && flag(C) && flag(D) || flag(E))", "(((FLAG(A) != TRUE) || (FLAG(B) != TRUE)) || ((FLAG(C) != TRUE) || (FLAG(D) != TRUE))) && (FLAG(E) != TRUE)"},
        // Go parses these correctly, and their trees must stay the same.
        {"flag(A) && flag(B) || flag(C)", "((FLAG(A) == TRUE) && (FLAG(B) == TRUE)) || (FLAG(C) == TRUE)"},
        {"flag(A) && flag(B) || flag(C) && flag(D)", "((FLAG(A) == TRUE) && (FLAG(B) == TRUE)) || ((FLAG(C) == TRUE) && (FLAG(D) == TRUE))"},
        {"(flag(A)) && flag(B) || flag(C)", "((FLAG(A) == TRUE) && (FLAG(B) == TRUE)) || (FLAG(C) == TRUE)"},
        {"flag(A) || flag(B) && flag(C)", "(FLAG(A) == TRUE) || ((FLAG(B) == TRUE) && (FLAG(C) == TRUE))"},
        {"flag(A) && flag(B) && flag(C) && flag(D)", "((FLAG(A) == TRUE) && (FLAG(B) == TRUE)) && ((FLAG(C) == TRUE) && (FLAG(D) == TRUE))"},
        {"flag(A) && (flag(B)) && flag(C)", "(FLAG(A) == TRUE) && ((FLAG(B) == TRUE) && (FLAG(C) == TRUE))"},
        {"flag(A) || flag(B) || flag(C)", "(FLAG(A) == TRUE) || ((FLAG(B) == TRUE) || (FLAG(C) == TRUE))"},
        {"flag(A) && (flag(B) || flag(C)) && flag(D)", "(FLAG(A) == TRUE) && (((FLAG(B) == TRUE) || (FLAG(C) == TRUE)) && (FLAG(D) == TRUE))"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.expression);
        std::string input = "script S { if (" + tt.expression + ") { a } while (" + tt.expression + ") { b } do { c } while (" + tt.expression + ") }";
        std::unique_ptr<Program> program = Parser(Lexer(input), CommandConfig(), "", "", 0, {}).ParseProgram();
        auto* scriptStmt = dynamic_cast<const ScriptStatement*>(program->TopLevelStatements[0].get());
        REQUIRE(scriptStmt != nullptr);
        REQUIRE(scriptStmt->Body->Statements.size() == 3);
        auto* ifStmt = dynamic_cast<const IfStatement*>(scriptStmt->Body->Statements[0].get());
        REQUIRE(ifStmt != nullptr);
        CHECK(ifStmt->Consequence->Expression->String() == tt.expected);
        auto* whileStmt = dynamic_cast<const WhileStatement*>(scriptStmt->Body->Statements[1].get());
        REQUIRE(whileStmt != nullptr);
        CHECK(whileStmt->Consequence->Expression->String() == tt.expected);
        auto* doWhileStmt = dynamic_cast<const DoWhileStatement*>(scriptStmt->Body->Statements[2].get());
        REQUIRE(doWhileStmt != nullptr);
        CHECK(doWhileStmt->Consequence->Expression->String() == tt.expected);
    }
}

// Go leaves StringType empty when the '_' case is used.
TEST_CASE("TextPoryswitchFallbackStringType")
{
    struct test {
        std::string cases;
        std::string expectedValue;
        std::string expectedStringType;
    };
    std::vector<test> tests = {
        {R"(B: "x" _: ascii"foo")", "foo\\0", "ascii"},
        {R"(_ { custom"foo" } B: ascii"x")", "foo", "custom"},
        {R"(B: ascii"x" _: "foo")", "foo$", ""},
        {R"(A: "foo" _: ascii"x")", "foo$", ""},
        {R"(A: braille"foo" _: ascii"x")", "foo$", "braille"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.cases);
        std::string input = "text T { poryswitch(V) { " + tt.cases + " } }";
        std::unique_ptr<Program> program = Parser(Lexer(input), CommandConfig(), "", "", 0, {{"V", "A"}}).ParseProgram();
        REQUIRE(program->Texts.size() == 1);
        CHECK(program->Texts[0].Value == tt.expectedValue);
        CHECK(program->Texts[0].StringType == tt.expectedStringType);
    }
}

// Go accepts any token in place of these parentheses.
TEST_CASE("MissingClosingParenthesis")
{
    std::vector<parseErrorTest> tests = {
        {
            R"(
script S {
	if (flag(é) && flag(B) foo flag(C)) {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got 'foo' instead", 3, 3, 25, 28, 24, 27,
        },
        {
            R"(
script S {
	if (flag(A) && flag(B) foo {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got 'foo' instead", 3, 3, 24, 27, 24, 27,
        },
        {
            R"(
script S {
	if (flag(A) && flag(B) && flag(C) | flag(D)) {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got '|' instead", 3, 3, 35, 36, 35, 36,
        },
        {
            R"(
script S {
	if (flag(X) || flag(A) && flag(B) | flag(C)) {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got '|' instead", 3, 3, 35, 36, 35, 36,
        },
        {
            R"(
script S {
	if (flag(X) && (flag(A) && flag(B) foo flag(C))) {
		a
	}
}
)",
            "missing closing ')' for nested boolean expression", 3, 3, 16, 39, 16, 39,
        },
        {
            R"(
script S {
	if (flag(A) foo {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got 'foo' instead", 3, 3, 13, 16, 13, 16,
        },
        {
            R"(
script S {
	if (!(flag(A)) foo {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got 'foo' instead", 3, 3, 16, 19, 16, 19,
        },
        {
            R"(
script S {
	if (flag(A)) {
		a
	} elif (flag(A)
		&& flag(B) foo {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got 'foo' instead", 6, 6, 13, 16, 13, 16,
        },
        {
            R"PORY(
script S {
	while (flag(A) == true ")" {
		a
	}
}
)PORY",
            "expected ')', '&&', or '||' after boolean expression, but got ')' instead", 3, 3, 24, 27, 24, 27,
        },
        {
            R"(
script S {
	do {
		a
	} while (flag(A) foo
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got 'foo' instead", 5, 5, 18, 21, 18, 21,
        },
        {
            R"(
script S {
	é switch (var(X) foo {
		case 1: a
	}
}
)",
            "missing closing parenthesis of switch statement value. Got 'foo' instead", 3, 3, 19, 22, 18, 21,
        },
        {
            R"(
script S {
	switch (var(X) {
		case 1: a
	}
}
)",
            "missing closing parenthesis of switch statement value. Got '{' instead", 3, 3, 16, 17, 16, 17,
        },
        {
            R"(
script S {
	if (flag(A)
		&& flag(B)
		&& flag(é) flag(D)) {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got 'flag' instead", 5, 5, 14, 18, 13, 17,
        },
        {
            R"(
script S {
	if (!var(A) == 1) {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got '==' instead", 3, 3, 13, 15, 13, 15,
        },
        {
            R"(
script S {
	if (flag(A) = TRUE) {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got '=' instead", 3, 3, 13, 14, 13, 14,
        },
        {
            R"(
script S {
	if ((var(A)) == 1) {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got '==' instead", 3, 3, 14, 16, 14, 16,
        },
        {
            R"(
script S {
	if (flag(A) {
		a
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got '{' instead", 3, 3, 13, 14, 13, 14,
        },
        {
            R"(
script S {
	do {
		a
	} while (flag(A)
	}
}
)",
            "expected ')', '&&', or '||' after boolean expression, but got '}' instead", 6, 6, 1, 2, 1, 2,
        },
        {
            R"(
script S {
	switch (var(X)
		foo {
		case 1: a
	}
}
)",
            "missing closing parenthesis of switch statement value. Got 'foo' instead", 4, 4, 2, 5, 2, 5,
        },
    };
    runParseErrorTests(tests, "");
}

// Go doesn't notice that the second unnamed parameter is given again by name.
TEST_CASE("DuplicateUnnamedFormatParameter")
{
    std::vector<parseErrorTest> tests = {
        {
            R"(
text T {
	format("é", 100, "TEST", fontId="TEST")
}
)",
            "duplicate parameter 'fontId'", 3, 3, 27, 33, 26, 32,
        },
        {
            R"(
text T {
	format("a", "TEST", 100, maxLineLength=50)
}
)",
            "duplicate parameter 'maxLineLength'", 3, 3, 26, 39, 26, 39,
        },
        {
            R"(
text T {
	format("a", 100, "TEST", numLines=2, maxLineLength=50)
}
)",
            "duplicate parameter 'maxLineLength'", 3, 3, 38, 51, 38, 51,
        },
        {
            R"(
text T {
	format("a", "TEST", 100, numLines=2, fontId="TEST")
}
)",
            "duplicate parameter 'fontId'", 3, 3, 38, 44, 38, 44,
        },
    };
    runParseErrorTests(tests, "");
}

// Go reports an unknown default font at line 0.
TEST_CASE("UnknownDefaultFontPosition")
{
    std::vector<parseErrorTest> tests = {
        {
            R"(
text T {
	format("a")
}
)",
            "unknown fontID 'nope' used in format(). List of valid fontIDs are '[1_latin_frlg 1_latin_rse]'", 3, 3, 1, 7, 1, 7,
        },
        {
            R"(
script S {
	msgbox("é", format("a",
		numLines=2))
}
)",
            "unknown fontID 'nope' used in format(). List of valid fontIDs are '[1_latin_frlg 1_latin_rse]'", 3, 3, 14, 20, 13, 19,
        },
        {
            R"(
text T {
	format("a", "nope")
}
)",
            "unknown fontID 'nope' used in format(). List of valid fontIDs are '[1_latin_frlg 1_latin_rse]'", 3, 3, 13, 19, 13, 19,
        },
    };
    runParseErrorTests(tests, "nope");
}

// Go fails with "expected movement command, but got '}' instead".
TEST_CASE("PoryswitchBracesInMoves")
{
    struct test {
        std::string movements;
        std::vector<std::string> expected;
    };
    std::vector<test> tests = {
        {"poryswitch(V) { A { up } }", {"up"}},
        {"a poryswitch(V) { B { x } A { up * 2, down } _ { y } } b", {"a", "up", "up", "down", "b"}},
        {"poryswitch(V) { B { x } _ { } } b", {"b"}},
        {"poryswitch(V) { A { up poryswitch(V) { A { left } } poryswitch(V) { A: right } down } B: x }", {"up", "left", "right", "down"}},
        {"poryswitch(V) { A: poryswitch(V) { A { up down } } B { x } }", {"up", "down"}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.movements);
        // The same movements must also work in a movement statement, as they do in Go.
        std::string input = "script S { applymovement(1, moves(" + tt.movements + "), 2) } movement M { " + tt.movements + " }";
        std::unique_ptr<Program> program = Parser(Lexer(input), CommandConfig(), "", "", 0, {{"V", "A"}}).ParseProgram();
        REQUIRE(program->TopLevelStatements.size() == 3);
        testMovement(program->TopLevelStatements[1].get(), "M", tt.expected);
        testMovement(program->TopLevelStatements[2].get(), "S_Movement_0", tt.expected);
    }
}

// Nothing in the Go tests checks these messages.
TEST_CASE("PoryswitchErrors")
{
    struct test {
        std::string input;
        std::string want;
    };
    std::vector<test> tests = {
        {"script S { poryswitch 5 }", "line 1: expected opening parenthesis for poryswitch value. Got '5' instead"},
        {"script S { poryswitch(5) }", "line 1: expected poryswitch identifier value. Got '5' instead"},
        {"script S { poryswitch(X) }", "line 1: no poryswitch for 'X' was specified with the '-s' option"},
        {"script S { poryswitch(V 5) }", "line 1: expected closing parenthesis for poryswitch value. Got '5' instead"},
        {"script S { poryswitch(V) 5 }", "line 1: expected opening curly brace for poryswitch statement. Got '5' instead"},
        {R"(text T { poryswitch(V) { "a" } })", "line 1: invalid poryswitch case 'a'. Expected a simple identifier"},
        {R"(text T { poryswitch(V) { A { "a" "b" ascii } } })", "line 1: missing closing curly brace for poryswitch case 'A'"},
        {R"(text T { poryswitch(V) { A "a" } })", "line 1: invalid token 'a' after poryswitch case 'A'. Expected ':' or '{'"},
        {R"(text T { poryswitch(V) { B: "a" } })", "line 1: no poryswitch case found for 'V=A', which was specified with the '-s' option"},
        {"mart M { poryswitch(V) { B: X } }", "line 1: no poryswitch case found for 'V=A', which was specified with the '-s' option"},
        {"mart M { poryswitch(V) { , } }", "line 1: invalid poryswitch case ','. Expected a simple identifier"},
        {"movement M { poryswitch(V) { A x } }", "line 1: invalid token 'x' after poryswitch case 'A'. Expected ':' or '{'"},
        {"script S { poryswitch(V) { B: lock } }", "line 1: no poryswitch case found for 'V=A', which was specified with the '-s' option"},
        {"script S { poryswitch(V) { , } }", "line 1: invalid poryswitch case ','. Expected a simple identifier"},
        {"script S { poryswitch(V) { A lock } }", "line 1: invalid token 'lock' after poryswitch case 'A'. Expected ':' or '{'"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.input);
        Parser p(Lexer(tt.input), CommandConfig(), "", "", 0, {{"V", "A"}});
        CHECK_THROWS_WITH_AS(p.ParseProgram(), tt.want.c_str(), ParseError);
    }
}

// An invalid regex in the font config is always an error. Anything else wrong with it isn't.
TEST_CASE("InvalidFontConfig")
{
    std::string text = R"(text T { "xx xx xx" })";
    std::string formatText = R"(text T { format("xx xx xx") })";

    // Plain text does without the font config, and format() uses what is valid in it.
    std::vector<std::string> filepaths = {"missing.json", "tests/fixtures/font_configs/invalid_field.json"};
    for (const std::string& filepath : filepaths) {
        CAPTURE(filepath);
        std::unique_ptr<Program> program = NewLintParser(Lexer(text), CommandConfig(), filepath, "", 0).ParseProgram();
        CHECK(program->Texts.at(0).Value == "xx xx xx$");
        CHECK(program->Warnings.size() == 0);
    }
    std::unique_ptr<Program> program = NewLintParser(Lexer(formatText), CommandConfig(), "tests/fixtures/font_configs/invalid_field.json", "", 0).ParseProgram();
    CHECK(program->Texts.at(0).Value == "xx\\n\nxx\\l\nxx$");

    std::vector<std::string> inputs = {text, formatText};
    for (const std::string& input : inputs) {
        CAPTURE(input);
        std::string err;
        try {
            NewLintParser(Lexer(input), CommandConfig(), "tests/fixtures/font_configs/invalid_regex.json", "", 0).ParseProgram();
        } catch (const std::runtime_error& e) {
            err = e.what();
        }
        CHECK(stringsIndex(err, "invalid regex pattern in font config's textReplacements[0]: ") == 0);
    }
}

}  // namespace poryscript
