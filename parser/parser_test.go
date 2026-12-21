package parser

import (
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"testing"

	"github.com/huderlem/poryscript/token"

	"github.com/huderlem/poryscript/ast"
	"github.com/huderlem/poryscript/lexer"
)

type commandArgs struct {
	name string
	args []string
}

func TestScriptStatements(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "../font_config.json", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}
	if len(program.TopLevelStatements) != 3 {
		t.Fatalf("program.TopLevelStatements does not contain 3 statements. got=%d", len(program.TopLevelStatements))
	}

	tests := []struct {
		expectedName     string
		expectedCommands []commandArgs
	}{
		{"MyScript", []commandArgs{
			{"lock", []string{}},
			{"bufferitemname", []string{"MyScript_Text_0", "0", "VAR_BUG_CONTEST_PRIZE", "MyScript_Text_1", "MyScript_Text_2"}},
			{"message", []string{}},
			{"waitstate", []string{}},
			{"somecommand", []string{"foo", "4 + 6", "", "( CONST_FOO ) + 1"}},
		}},
		{"MyScript2", []commandArgs{}},
		{"MyScript3", []commandArgs{}},
	}

	for i, tt := range tests {
		stmt := program.TopLevelStatements[i]
		if !testScriptStatement(t, stmt, tt.expectedName, tt.expectedCommands) {
			return
		}
	}
}

func testScriptStatement(t *testing.T, s ast.Statement, expectedName string, expectedCommandArgs []commandArgs) bool {
	if s.TokenLiteral() != "script" {
		t.Errorf("s.TokenLiteral not 'script'. got=%q", s.TokenLiteral())
		return false
	}

	scriptStmt, ok := s.(*ast.ScriptStatement)
	if !ok {
		t.Errorf("s not %T. got=%T", &ast.ScriptStatement{}, s)
		return false
	}

	if scriptStmt.Name.Value != expectedName {
		t.Errorf("scriptStmt.Name.Value not '%s'. got=%s", expectedName, scriptStmt.Name.Value)
		return false
	}

	if scriptStmt.Name.TokenLiteral() != expectedName {
		t.Errorf("scriptStmt.Name not '%s'. got=%s", expectedName, scriptStmt.Name.TokenLiteral())
		return false
	}

	if scriptStmt.Body == nil {
		t.Errorf("scriptStmt.Body was nil")
		return false
	}

	if len(scriptStmt.Body.Statements) != len(expectedCommandArgs) {
		t.Errorf("scriptStmt.Body statements size not %d. got=%d", len(expectedCommandArgs), len(scriptStmt.Body.Statements))
		return false
	}

	for i, stmt := range scriptStmt.Body.Statements {
		expectedCommand := expectedCommandArgs[i]
		if stmt.TokenLiteral() != expectedCommand.name {
			t.Errorf("scriptStmt.Body statement %d not '%s'. got=%s", i, expectedCommand, stmt.TokenLiteral())
			return false
		}

		commandStmt, ok := stmt.(*ast.CommandStatement)
		if !ok {
			t.Errorf("s not %T. got=%T", &ast.CommandStatement{}, s)
			return false
		}

		if len(commandStmt.Args) != len(expectedCommand.args) {
			t.Errorf("commandStmt.Args size not %d. got=%d", len(expectedCommand.args), len(commandStmt.Args))
			return false
		}

		for j, arg := range commandStmt.Args {
			if arg != expectedCommand.args[j] {
				t.Errorf("Command statement %d of body statement %d not '%s'. got='%s'", j, i, expectedCommand.args[j], arg)
				return false
			}
		}
	}

	return true
}

func TestPoryswitchStatements(t *testing.T) {
	input := `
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
`
	scriptTests := []struct {
		switches map[string]string
		commands []string
	}{
		{map[string]string{"GAME_VERSION": "RUBY", "LANG": "FR"}, []string{"lock", "foo", "release"}},
		{map[string]string{"GAME_VERSION": "SAPPHIRE", "LANG": "DE"}, []string{"lock", "bar", "de_command", "de_command2", "baz", "release"}},
		{map[string]string{"GAME_VERSION": "SAPPHIRE", "LANG": "BLAH"}, []string{"lock", "bar", "fallback", "baz", "release"}},
	}

	for _, tt := range scriptTests {
		l := lexer.New(input)
		p := New(l, CommandConfig{}, "../font_config.json", "", 0, tt.switches)
		program, err := p.ParseProgram()
		if err != nil {
			t.Fatalf(err.Error())
		}
		stmt := program.TopLevelStatements[0].(*ast.ScriptStatement)
		if len(stmt.Body.Statements) != len(tt.commands) {
			t.Fatalf("Incorrect number of statements. Expected %d, got %d", len(tt.commands), len(stmt.Body.Statements))
		}
		for i, expectedCommand := range tt.commands {
			command := stmt.Body.Statements[i].TokenLiteral()
			if expectedCommand != command {
				t.Fatalf("Incorrect statement %d. Expected %s, got %s", i, expectedCommand, command)
			}
		}
	}

	textTests := []struct {
		switches map[string]string
		text     string
	}{
		{map[string]string{"GAME_VERSION": "RUBY", "LANG": "DE"}, "Das ist MAY's Haus.\\0"},
		{map[string]string{"GAME_VERSION": "SAPPHIRE", "LANG": "EN"}, "Two\\n\nLines$"},
		{map[string]string{"GAME_VERSION": "SAPPHIRE", "LANG": "BLAH"}, "formatted$"},
	}

	for i, tt := range textTests {
		l := lexer.New(input)
		p := New(l, CommandConfig{}, "../font_config.json", "", 0, tt.switches)
		program, err := p.ParseProgram()
		if err != nil {
			t.Fatalf(err.Error())
		}
		stmt := program.TopLevelStatements[1].(*ast.TextStatement)
		text := stmt.Value
		if tt.text != text {
			t.Fatalf("Incorrect text %d. Expected %s, got %s", i, tt.text, text)
		}
	}

	movementTests := []struct {
		switches map[string]string
		commands []string
	}{
		{map[string]string{"GAME_VERSION": "RUBY", "LANG": "DE"}, []string{"walk_up", "walk_ruby", "walk_ruby", "walk_down"}},
		{map[string]string{"GAME_VERSION": "SAPPHIRE", "LANG": "DE"}, []string{"walk_up", "face_up", "face_de", "face_down", "walk_down"}},
		{map[string]string{"GAME_VERSION": "SAPPHIRE", "LANG": "EN"}, []string{"walk_up", "face_up", "face_default", "face_default", "face_down", "walk_down"}},
	}

	for _, tt := range movementTests {
		l := lexer.New(input)
		p := New(l, CommandConfig{}, "../font_config.json", "", 0, tt.switches)
		program, err := p.ParseProgram()
		if err != nil {
			t.Fatalf(err.Error())
		}
		stmt := program.TopLevelStatements[2].(*ast.MovementStatement)
		if len(stmt.MovementCommands) != len(tt.commands) {
			t.Fatalf("Incorrect number of movement commands. Expected %d, got %d", len(tt.commands), len(stmt.MovementCommands))
		}
		for i, expectedCommand := range tt.commands {
			command := stmt.MovementCommands[i]
			if expectedCommand != command.Literal {
				t.Fatalf("Incorrect movement command %d. Expected %s, got %s", i, expectedCommand, command.Literal)
			}
		}
	}

	martTests := []struct {
		switches map[string]string
		items    []string
	}{
		{map[string]string{"GAME_VERSION": "RUBY", "LANG": "DE"}, []string{"ITEM_FOO", "ITEM_RUBY", "ITEM_FINAL"}},
		{map[string]string{"GAME_VERSION": "SAPPHIRE", "LANG": "DE"}, []string{"ITEM_FOO", "ITEM_SAPPHIRE", "ITEM_DE", "ITEM_SAP_END", "ITEM_FINAL"}},
		{map[string]string{"GAME_VERSION": "SAPPHIRE", "LANG": "EN"}, []string{"ITEM_FOO", "ITEM_SAPPHIRE", "ITEM_FALLBACK_LANG", "ITEM_SAP_END", "ITEM_FINAL"}},
	}

	for _, tt := range martTests {
		l := lexer.New(input)
		p := New(l, CommandConfig{}, "../font_config.json", "", 0, tt.switches)
		program, err := p.ParseProgram()
		if err != nil {
			t.Fatalf(err.Error())
		}
		stmt := program.TopLevelStatements[3].(*ast.MartStatement)
		if len(stmt.Items) != len(tt.items) {
			t.Fatalf("Incorrect number of mart items. Expected %d, got %d", len(tt.items), len(stmt.Items))
		}
		for i, expectedItem := range tt.items {
			item := stmt.Items[i]
			if expectedItem != item {
				t.Fatalf("Incorrect mart item %d. Expected %s, got %s", i, expectedItem, item)
			}
		}
	}
}

func TestRawStatements(t *testing.T) {
	input := `
raw ` + "`" + `
	step_up
	step_end
` + "`" + `

raw ` + "`" + `
	step_down
` + "`"
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}
	if len(program.TopLevelStatements) != 2 {
		t.Fatalf("program.TopLevelStatements does not contain 2 statements. got=%d", len(program.TopLevelStatements))
	}

	tests := []struct {
		expectedValue string
	}{
		{`
	step_up
	step_end`},
		{`
	step_down`},
	}

	for i, tt := range tests {
		stmt := program.TopLevelStatements[i]
		if !testRawStatement(t, stmt, tt.expectedValue) {
			return
		}
	}
}

func testRawStatement(t *testing.T, s ast.Statement, expectedValue string) bool {
	if s.TokenLiteral() != "raw" {
		t.Errorf("s.TokenLiteral not 'raw'. got=%q", s.TokenLiteral())
		return false
	}

	rawStmt, ok := s.(*ast.RawStatement)
	if !ok {
		t.Errorf("s not %T. got=%T", &ast.RawStatement{}, s)
		return false
	}

	if rawStmt.Value != expectedValue {
		t.Errorf("rawStmt.Value not '%s'. got=%s", expectedValue, rawStmt.Value)
		return false
	}

	return true
}

func TestIfStatements(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	scriptStmt := program.TopLevelStatements[0].(*ast.ScriptStatement)
	ifStmt := scriptStmt.Body.Statements[0].(*ast.IfStatement)
	testConditionExpression(t, ifStmt.Consequence.Expression.(*ast.OperatorExpression), token.VAR, "VAR_1", token.EQ, "1", ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[0].Expression.(*ast.OperatorExpression), token.VAR, "VAR_2", token.NEQ, "2", ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[1].Expression.(*ast.OperatorExpression), token.VAR, "VAR_3", token.LT, "3", ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[2].Expression.(*ast.OperatorExpression), token.VAR, "VAR_4", token.LTE, "4", ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[3].Expression.(*ast.OperatorExpression), token.VAR, "VAR_5", token.GT, "5", ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[4].Expression.(*ast.OperatorExpression), token.VAR, "VAR_6", token.GTE, "6", ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[5].Expression.(*ast.OperatorExpression), token.FLAG, "FLAG_1", token.EQ, token.TRUE, ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[6].Expression.(*ast.OperatorExpression), token.FLAG, "FLAG_2 + BASE", token.EQ, token.FALSE, ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[7].Expression.(*ast.OperatorExpression), token.FLAG, "FLAG_3", token.EQ, token.TRUE, ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[8].Expression.(*ast.OperatorExpression), token.FLAG, "FLAG_4", token.EQ, token.FALSE, ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[9].Expression.(*ast.OperatorExpression), token.VAR, "VAR_1", token.NEQ, "0", ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[10].Expression.(*ast.OperatorExpression), token.VAR, "VAR_2", token.EQ, "0", ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[11].Expression.(*ast.OperatorExpression), token.DEFEATED, "TRAINER_GARY", token.EQ, token.TRUE, ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[12].Expression.(*ast.OperatorExpression), token.DEFEATED, "TRAINER_BLUE", token.EQ, token.FALSE, ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[13].Expression.(*ast.OperatorExpression), token.DEFEATED, "TRAINER_GERALD", token.EQ, token.TRUE, ast.NormalComparison)
	testConditionExpression(t, ifStmt.ElifConsequences[14].Expression.(*ast.OperatorExpression), token.DEFEATED, "TRAINER_AXLE", token.EQ, token.FALSE, ast.NormalComparison)
	nested := ifStmt.Consequence.Body.Statements[0].(*ast.IfStatement)
	testConditionExpression(t, nested.Consequence.Expression.(*ast.OperatorExpression), token.VAR, "VAR_7", token.NEQ, "0x4000", ast.StrictValueComparison)

	if len(ifStmt.ElseConsequence.Statements) != 5 {
		t.Errorf("len(ifStmt.ElseConsequences) should be '%d'. got=%d", 5, len(ifStmt.ElseConsequence.Statements))
	}
}

func testConditionExpression(t *testing.T, expression *ast.OperatorExpression, expectedType token.Type, expectedOperand string, expectedOperator token.Type, expectedComparisonValue string, expectedComparisonType ast.ComparisonValueType) {
	if expression.Type != expectedType {
		t.Errorf("expression.Type not '%s'. got=%s", expectedType, expression.Type)
	}
	if expression.Operand.Literal != expectedOperand {
		t.Errorf("expression.Operand not '%s'. got=%s", expectedOperand, expression.Operand.Literal)
	}
	if expression.Operator != expectedOperator {
		t.Errorf("expression.Operator not '%s'. got=%s", expectedOperator, expression.Operator)
	}
	if expression.ComparisonValue != expectedComparisonValue {
		t.Errorf("expression.ComparisonValue not '%s'. got=%s", expectedComparisonValue, expression.ComparisonValue)
	}
	if expression.ComparisonValueType != expectedComparisonType {
		t.Errorf("expression.ComparisonValueType not '%d'. got=%d", expectedComparisonType, expression.ComparisonValueType)
	}
}

func TestWhileStatements(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	scriptStmt := program.TopLevelStatements[0].(*ast.ScriptStatement)
	whileStmt := scriptStmt.Body.Statements[0].(*ast.WhileStatement)
	testConditionExpression(t, whileStmt.Consequence.Expression.(*ast.OperatorExpression), token.VAR, "VAR_1", token.LT, "1", ast.NormalComparison)
	ifStmt := whileStmt.Consequence.Body.Statements[0].(*ast.IfStatement)
	continueStmt := ifStmt.Consequence.Body.Statements[0].(*ast.ContinueStatement)
	if continueStmt.LoopStatment != whileStmt {
		t.Fatalf("continueStmt != whileStmt")
	}

	whileStmt = scriptStmt.Body.Statements[1].(*ast.WhileStatement)
	testConditionExpression(t, whileStmt.Consequence.Expression.(*ast.OperatorExpression), token.FLAG, "FLAG_1", token.EQ, "TRUE", ast.NormalComparison)
	breakStmt := whileStmt.Consequence.Body.Statements[1].(*ast.BreakStatement)
	if breakStmt.ScopeStatment != whileStmt {
		t.Fatalf("breakStmt != whileStmt")
	}

	doWhileStmt := scriptStmt.Body.Statements[2].(*ast.DoWhileStatement)
	testConditionExpression(t, doWhileStmt.Consequence.Expression.(*ast.OperatorExpression), token.VAR, "VAR_1", token.GT, "( 0x4001 + ( 4 ) )", ast.StrictValueComparison)
	breakStmt = doWhileStmt.Consequence.Body.Statements[1].(*ast.BreakStatement)
	if breakStmt.ScopeStatment != doWhileStmt {
		t.Fatalf("breakStmt != doWhileStmt")
	}

	infiniteWhileStmt := scriptStmt.Body.Statements[3].(*ast.WhileStatement)
	if infiniteWhileStmt.Consequence.Expression != nil {
		t.Errorf("Expected infinite while statement to have no condition expression")
	}
}

func TestCompoundBooleanExpressions(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{
		AutoVarCommands: map[string]AutoVarCommand{
			"giveitem": {VarName: "VAR_RESULT"},
		},
	}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	scriptStmt := program.TopLevelStatements[0].(*ast.ScriptStatement)
	ifStmt := scriptStmt.Body.Statements[0].(*ast.IfStatement)
	ex := ifStmt.Consequence.Expression.(*ast.BinaryExpression)
	if ex.Operator != token.OR {
		t.Fatalf("ex.Operator != token.OR. Got '%s' instead.", ex.Operator)
	}
	op := ex.Left.(*ast.OperatorExpression)
	testOperatorExpression(t, op, token.VAR, "1", "VAR_1", token.LT)
	op = (ex.Right.(*ast.BinaryExpression)).Left.(*ast.OperatorExpression)
	testOperatorExpression(t, op, token.FLAG, "TRUE", "FLAG_2", token.EQ)
	op = (ex.Right.(*ast.BinaryExpression)).Right.(*ast.OperatorExpression)
	testOperatorExpression(t, op, token.VAR, "4", "VAR_3", token.GT)

	ifStmt = scriptStmt.Body.Statements[1].(*ast.IfStatement)
	ex = ifStmt.Consequence.Expression.(*ast.BinaryExpression)
	if ex.Operator != token.OR {
		t.Fatalf("ex.Operator != token.OR Got '%s' instead.", ex.Operator)
	}
	op = (ex.Left.(*ast.BinaryExpression)).Left.(*ast.OperatorExpression)
	testOperatorExpression(t, op, token.VAR, "1", "VAR_1", token.LT)
	op = (ex.Left.(*ast.BinaryExpression)).Right.(*ast.OperatorExpression)
	testOperatorExpression(t, op, token.FLAG, "TRUE", "FLAG_2", token.EQ)
	op = ex.Right.(*ast.OperatorExpression)
	testOperatorExpression(t, op, token.VAR, "4", "VAR_RESULT", token.GT)

	ifStmt = scriptStmt.Body.Statements[2].(*ast.IfStatement)
	ex = ifStmt.Consequence.Expression.(*ast.BinaryExpression)
	if ex.Operator != token.AND {
		t.Fatalf("ex.Operator != token.AND Got '%s' instead.", ex.Operator)
	}
	op = (ex.Left.(*ast.BinaryExpression)).Left.(*ast.OperatorExpression)
	testOperatorExpression(t, op, token.VAR, "10", "VAR_1", token.EQ)
	op = (ex.Left.(*ast.BinaryExpression)).Right.(*ast.OperatorExpression)
	testOperatorExpression(t, op, token.VAR, "12", "VAR_1", token.EQ)
	op = ex.Right.(*ast.OperatorExpression)
	testOperatorExpression(t, op, token.FLAG, "TRUE", "FLAG_1", token.NEQ)
}

func testOperatorExpression(t *testing.T, ex *ast.OperatorExpression, expectType token.Type, comparisonValue string, operand string, operator token.Type) {
	if ex.Type != expectType {
		t.Fatalf("ex.Type != %s. Got '%s' instead.", expectType, ex.Type)
	}
	if ex.ComparisonValue != comparisonValue {
		t.Fatalf("ex.ComparisonValue != %s. Got '%s' instead.", comparisonValue, ex.ComparisonValue)
	}
	if ex.Operand.Literal != operand {
		t.Fatalf("ex.Operand != %s. Got '%s' instead.", operand, ex.Operand.Literal)
	}
	if ex.Operator != operator {
		t.Fatalf("ex.Operator != %s. Got '%s' instead.", operator, ex.Operator)
	}
}

func TestSwitchStatements(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	scriptStmt := program.TopLevelStatements[0].(*ast.ScriptStatement)
	switchStmt, ok := scriptStmt.Body.Statements[0].(*ast.SwitchStatement)
	if !ok {
		t.Fatalf("not a switch statement\n")
	}
	if switchStmt.Operand.Literal != "VAR_1" {
		t.Fatalf("switchStmt.Operand != VAR_1. Got '%s' instead.", switchStmt.Operand.Literal)
	}
	if len(switchStmt.Cases) != 5 {
		t.Fatalf("len(switchStmt.Cases) != 5. Got '%d' instead.", len(switchStmt.Cases))
	}
	if switchStmt.DefaultCase == nil {
		t.Fatalf("switchStmt.DefaultCase == nil")
	}
	testSwitchCase(t, switchStmt.Cases[0], "0", 1)
	testSwitchCase(t, switchStmt.Cases[1], "1", 0)
	testSwitchCase(t, switchStmt.Cases[2], "2", 0)
	testSwitchCase(t, switchStmt.Cases[3], "3", 3)
	testSwitchCase(t, switchStmt.DefaultCase, "", 1)
	testSwitchCase(t, (switchStmt.Cases[3].Body.Statements[1].(*ast.SwitchStatement)).Cases[0], "67", 1)
}

func testSwitchCase(t *testing.T, sc *ast.SwitchCase, expectValue string, expectBodyLength int) {
	if sc.Value.Literal != expectValue {
		t.Fatalf("sc.Value != %s. Got '%s' instead.", expectValue, sc.Value.Literal)
	}
	if len(sc.Body.Statements) != expectBodyLength {
		t.Fatalf("len(sc.Body.Statements) != %d. Got '%d' instead.", expectBodyLength, len(sc.Body.Statements))
	}
}

func TestDuplicateTexts(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	if len(program.Texts) != 6 {
		t.Fatalf("len(program.Texts) != 6. Got '%d' instead.", len(program.Texts))
	}
}

func TestTextStatements(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	if len(program.Texts) != 4 {
		t.Fatalf("len(program.Texts) != 4. Got '%d' instead.", len(program.Texts))
	}
}

func TestDuplicateMovements(t *testing.T) {
	input := `
script Script1 {
	applymovement(moves(walk_left * 2 walk_up face_down))
	applymovement(moves(face_left walk_down walk_down))
	applymovement(moves(walk_left * 2 walk_up face_down))
}

movement Movement1 {
	face_left walk_down walk_down face_right
}
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	numMovementStatements := 0
	for _, v := range program.TopLevelStatements {
		if _, ok := v.(*ast.MovementStatement); ok {
			numMovementStatements++
		}
	}

	if numMovementStatements != 3 {
		t.Fatalf("numMovementStatements != 3. Got '%d' instead.", numMovementStatements)
	}
}

func TestFormatOperator(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "../font_config.json", "1_latin_frlg", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	if len(program.Texts) != 7 {
		t.Fatalf("len(program.Texts) != 7. Got '%d' instead.", len(program.Texts))
	}
	defaultTest := "Test»{BLAH} and a bunch of extra stuff to\\n\noverflow the line$"
	if program.Texts[0].Value != defaultTest {
		t.Fatalf("Incorrect format() evaluation. Got '%s' instead of '%s'", program.Texts[0].Value, defaultTest)
	}
	testBlank := "FooBar\\n\nand\\l\na\\l\nbunch\\l\nof\\l\nextra\\l\nstuff\\l\nto\\l\noverflow\\l\nthe\\l\nline$"
	if program.Texts[1].Value != testBlank {
		t.Fatalf("Incorrect format() evaluation. Got '%s' instead of '%s'", program.Texts[1].Value, testBlank)
	}
	test100 := "FooBar and\\n\na bunch of\\l\nextra\\l\nstuff to\\l\noverflow\\l\nthe line$"
	if program.Texts[2].Value != test100 {
		t.Fatalf("Incorrect format() evaluation. Got '%s' instead of '%s'", program.Texts[2].Value, test100)
	}
	if program.Texts[3].Value != test100 {
		t.Fatalf("Incorrect format() evaluation. Got '%s' instead of '%s'", program.Texts[3].Value, test100)
	}
	otherFont := "aaaa aaa aa aaa aa aaa aa aaa aa aaa aa\\n\naaa$"
	if program.Texts[4].Value != otherFont {
		t.Fatalf("Incorrect format() evaluation. Got '%s' instead of '%s'", program.Texts[4].Value, otherFont)
	}
	defaultFont := "aaaa aaa aa aaa aa aaa aa aaa aa\\n\naaa aa aaa$"
	if program.Texts[5].Value != defaultFont {
		t.Fatalf("Incorrect format() evaluation. Got '%s' instead of '%s'", program.Texts[5].Value, defaultFont)
	}
	namedParams := "aaaa\\n\naaa\\n\naa\\l\na$"
	if program.Texts[6].Value != namedParams {
		t.Fatalf("Incorrect format() evaluation. Got '%s' instead of '%s'", program.Texts[6].Value, namedParams)
	}

}

func TestMovementStatements(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	if len(program.TopLevelStatements) != 5 {
		t.Fatalf("len(program.TopLevelStatements) != 5. Got '%d' instead.", len(program.TopLevelStatements))
	}
	testMovement(t, program.TopLevelStatements[0], "MyMovement", []string{"walk_up", "walk_down", "walk_left", "step_end"})
	testMovement(t, program.TopLevelStatements[1], "MyMovement2", []string{})
	testMovement(t, program.TopLevelStatements[2], "MyMovement3", []string{"run_up", "run_up", "run_up", "face_down", "delay_16", "delay_16"})
	testMovement(t, program.TopLevelStatements[4], "MyScript_Movement_0", []string{"walk_up", "walk_up", "walk_up", "walk_up", "face_left", "face_down"})
}

func testMovement(t *testing.T, stmt ast.Statement, expectedName string, expectedCommands []string) {
	movementStmt := stmt.(*ast.MovementStatement)
	if movementStmt.Name.Value != expectedName {
		t.Errorf("Incorrect movement name. Got '%s' instead of '%s'", movementStmt.Name.Value, expectedName)
	}
	if len(movementStmt.MovementCommands) != len(expectedCommands) {
		t.Fatalf("Incorrect number of movement commands. Got %d commands instead of %d", len(movementStmt.MovementCommands), len(expectedCommands))
	}
	for i, cmd := range expectedCommands {
		if movementStmt.MovementCommands[i].Literal != cmd {
			t.Errorf("Incorrect movement command at index %d. Got '%s' instead of '%s'", i, movementStmt.MovementCommands[i].Literal, cmd)
		}
	}
}

func TestMartStatements(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	if len(program.TopLevelStatements) != 3 {
		t.Fatalf("len(program.TopLevelStatements) != 3. Got '%d' instead.", len(program.TopLevelStatements))
	}
	testMart(t, program.TopLevelStatements[0], "NormalMart", []string{"ITEM_LAVA_COOKIE", "ITEM_MOOMOO_MILK", "ITEM_RARE_CANDY", "ITEM_LEMONADE", "ITEM_BERRY_JUICE"})
	testMart(t, program.TopLevelStatements[1], "EmptyMart", []string{})
	// ITEM_NONE only terminates the array early upon emission, not when parsing.
	testMart(t, program.TopLevelStatements[2], "EarlyTerminatedMart", []string{"ITEM_LAVA_COOKIE", "ITEM_MOOMOO_MILK", "ITEM_NONE", "ITEM_RARE_CANDY", "ITEM_LEMONADE", "ITEM_BERRY_JUICE"})
}

func testMart(t *testing.T, stmt ast.Statement, expectedName string, expectedItems []string) {
	martStmt := stmt.(*ast.MartStatement)
	if martStmt.Name.Value != expectedName {
		t.Errorf("Incorrect mart name. Got '%s' instead of '%s'", martStmt.Name.Value, expectedName)
	}
	if len(martStmt.Items) != len(expectedItems) {
		t.Fatalf("Incorrect number of mart items. Got %d commands instead of %d", len(martStmt.Items), len(expectedItems))
	}
	for i, cmd := range expectedItems {
		if martStmt.Items[i] != cmd {
			t.Errorf("Incorrect movement command at index %d. Got '%s' instead of '%s'", i, martStmt.Items[i], cmd)
		}
	}
}

func TestMapScriptStatements(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	if len(program.TopLevelStatements) != 1 {
		t.Fatalf("len(program.TopLevelStatements) != 1. Got '%d' instead.", len(program.TopLevelStatements))
	}
	stmt := program.TopLevelStatements[0].(*ast.MapScriptsStatement)
	if stmt.Name.Value != "MyMap_MapScripts" {
		t.Errorf("Incorrect mapscripts name. Got '%s' instead of '%s'", stmt.Name.Value, "MyMap_MapScripts")
	}
	if len(stmt.MapScripts) != 3 {
		t.Fatalf("Incorrect length of MapScripts. Got '%d' instead of '%d'", len(stmt.MapScripts), 3)
	}
	testNamedMapScript(t, stmt.MapScripts[0], "MyMap_OnTransition", "MAP_SCRIPT_ON_TRANSITION")
	testNamedMapScript(t, stmt.MapScripts[1], "MyMap_OnResume", "MAP_SCRIPT_ON_RESUME")
	testScriptedMapScript(t, stmt.MapScripts[2], "MyMap_MapScripts_MAP_SCRIPT_ON_TRANSITION", "MAP_SCRIPT_ON_TRANSITION", 2)

	if len(stmt.TableMapScripts) != 2 {
		t.Fatalf("Incorrect length of TableMapScripts. Got '%d' instead of '%d'", len(stmt.TableMapScripts), 1)
	}
	testTableMapScript(t, stmt.TableMapScripts[0], "MyMap_MapScripts_MAP_SCRIPT_ON_FRAME_TABLE", "MAP_SCRIPT_ON_FRAME_TABLE", 3)
	testTableMapScriptEntry(t, stmt.TableMapScripts[0].Entries[0], "VAR_LITTLEROOT_INTRO_STATE", "1", "MyMap_OnFrame_FirstThing")
	testTableMapScriptEntry(t, stmt.TableMapScripts[0].Entries[1], "VAR_LITTLEROOT_INTRO_STATE + 2", "1 + BASE_THING", "MyMap_OnFrame_2")
	testScriptedTableMapScriptEntry(t, stmt.TableMapScripts[0].Entries[2], "VAR_OTHER", "3", "MyMap_MapScripts_MAP_SCRIPT_ON_FRAME_TABLE_2", 3)
	testTableMapScript(t, stmt.TableMapScripts[1], "MyMap_MapScripts_MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE", "MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE", 2)
	testScriptedTableMapScriptEntry(t, stmt.TableMapScripts[1].Entries[0], "VAR_TEMP_1", "0", "MyMap_MapScripts_MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE_0", 1)
	testScriptedTableMapScriptEntry(t, stmt.TableMapScripts[1].Entries[1], "VAR_TEMP_1", "1", "MyMap_MapScripts_MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE_1", 3)
}

func testNamedMapScript(t *testing.T, mapScript ast.MapScript, expectedName string, expectedType string) {
	if mapScript.Name != expectedName {
		t.Errorf("Incorrect mapScript name. Got '%s' instead of '%s'", mapScript.Name, expectedName)
	}
	if mapScript.Type.Literal != expectedType {
		t.Errorf("Incorrect mapScript type. Got '%s' instead of '%s'", mapScript.Type.Literal, expectedType)
	}
	if mapScript.Script != nil {
		t.Errorf("mapScript is supposed to be nil")
	}
}

func testScriptedMapScript(t *testing.T, mapScript ast.MapScript, expectedName string, expectedType string, expectedNumStatements int) {
	if mapScript.Name != expectedName {
		t.Errorf("Incorrect scripted mapScript name. Got '%s' instead of '%s'", mapScript.Name, expectedName)
	}
	if mapScript.Type.Literal != expectedType {
		t.Errorf("Incorrect scripted mapScript type. Got '%s' instead of '%s'", mapScript.Type.Literal, expectedType)
	}
	if mapScript.Script == nil {
		t.Errorf("mapScript.Script is not supposed to be nil")
	}
	if len(mapScript.Script.Body.Statements) != expectedNumStatements {
		t.Errorf("Incorrect scripted mapScript number of statements. Got '%d' instead of '%d'", len(mapScript.Script.Body.Statements), expectedNumStatements)
	}
}

func testTableMapScript(t *testing.T, mapScript ast.TableMapScript, expectedName string, expectedType string, expectedNumEntries int) {
	if mapScript.Name != expectedName {
		t.Errorf("Incorrect table mapScript name. Got '%s' instead of '%s'", mapScript.Name, expectedName)
	}
	if mapScript.Type.Literal != expectedType {
		t.Errorf("Incorrect table mapScript type. Got '%s' instead of '%s'", mapScript.Type.Literal, expectedType)
	}
	if len(mapScript.Entries) != expectedNumEntries {
		t.Errorf("Incorrect table mapScript number of entries. Got '%d' instead of '%d'", len(mapScript.Entries), expectedNumEntries)
	}
}

func testTableMapScriptEntry(t *testing.T, mapScriptEntry ast.TableMapScriptEntry, expectedCondition, expectedComparison, expectedName string) {
	if mapScriptEntry.Condition.Literal != expectedCondition {
		t.Errorf("Incorrect table mapScript entry condition. Got '%s' instead of '%s'", mapScriptEntry.Condition.Literal, expectedCondition)
	}
	if mapScriptEntry.Comparison != expectedComparison {
		t.Errorf("Incorrect table mapScript entry comparison. Got '%s' instead of '%s'", mapScriptEntry.Comparison, expectedComparison)
	}
	if mapScriptEntry.Name != expectedName {
		t.Errorf("Incorrect table mapScript entry name. Got '%s' instead of '%s'", mapScriptEntry.Name, expectedName)
	}
	if mapScriptEntry.Script != nil {
		t.Errorf("mapScriptEntry.Script is supposed to be nil")
	}
}

func testScriptedTableMapScriptEntry(t *testing.T, mapScriptEntry ast.TableMapScriptEntry, expectedCondition, expectedComparison, expectedName string, expectedNumStatements int) {
	if mapScriptEntry.Condition.Literal != expectedCondition {
		t.Errorf("Incorrect table mapScript entry condition. Got '%s' instead of '%s'", mapScriptEntry.Condition.Literal, expectedCondition)
	}
	if mapScriptEntry.Comparison != expectedComparison {
		t.Errorf("Incorrect table mapScript entry comparison. Got '%s' instead of '%s'", mapScriptEntry.Comparison, expectedComparison)
	}
	if mapScriptEntry.Name != expectedName {
		t.Errorf("Incorrect table mapScript entry name. Got '%s' instead of '%s'", mapScriptEntry.Name, expectedName)
	}
	if mapScriptEntry.Script == nil {
		t.Errorf("mapScriptEntry.Script is supposed to be nil")
	}
	if len(mapScriptEntry.Script.Body.Statements) != expectedNumStatements {
		t.Errorf("Incorrect scripted mapScriptEntry number of statements. Got '%d' instead of '%d'", len(mapScriptEntry.Script.Body.Statements), expectedNumStatements)
	}
}

func TestScopeModifiers(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	if len(program.TopLevelStatements) != 12 {
		t.Fatalf("len(program.TopLevelStatements) != 12. Got '%d' instead.", len(program.TopLevelStatements))
	}
	expectedScopes := []token.Type{
		token.GLOBAL,
		token.LOCAL,
		token.GLOBAL,
		token.GLOBAL,
		token.LOCAL,
		token.GLOBAL,
		token.LOCAL,
		token.LOCAL,
		token.GLOBAL,
		token.GLOBAL,
		token.LOCAL,
		token.GLOBAL,
	}
	for i, expectedScope := range expectedScopes {
		testScope(t, i, program.TopLevelStatements[i], expectedScope)
	}
}

func testScope(t *testing.T, i int, statement ast.Statement, expectedScope token.Type) {
	if script, ok := statement.(*ast.ScriptStatement); ok {
		if script.Scope != expectedScope {
			t.Errorf("%d: Expected script scope %s, but got %s", i, expectedScope, script.Scope)
		}
	} else if text, ok := statement.(*ast.TextStatement); ok {
		if text.Scope != expectedScope {
			t.Errorf("%d: Expected text scope %s, but got %s", i, expectedScope, text.Scope)
		}
	} else if movement, ok := statement.(*ast.MovementStatement); ok {
		if movement.Scope != expectedScope {
			t.Errorf("%d: Expected movement scope %s, but got %s", i, expectedScope, movement.Scope)
		}
	} else if mapscripts, ok := statement.(*ast.MapScriptsStatement); ok {
		if mapscripts.Scope != expectedScope {
			t.Errorf("%d: Expected mapscripts scope %s, but got %s", i, expectedScope, mapscripts.Scope)
		}
	}
}

func TestConstants(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	script := program.TopLevelStatements[0].(*ast.ScriptStatement)
	command1 := script.Body.Statements[0].(*ast.CommandStatement)
	command2 := script.Body.Statements[1].(*ast.CommandStatement)
	command3 := script.Body.Statements[2].(*ast.CommandStatement)
	testConstant(t, "2", command1.Args[0])
	testConstant(t, "2 + FLAG_TEMP_1 + 3 - FLAG_BASE", command2.Args[1])
	testConstant(t, "( 2 + 1 - 1 ) - ( ( 2 + 1 + 2 ) )", command3.Args[1])

	if1 := script.Body.Statements[3].(*ast.IfStatement)
	op1 := if1.Consequence.Expression.(*ast.OperatorExpression)
	testConstant(t, "2 + 1 - 1", op1.Operand.Literal)

	if2 := script.Body.Statements[4].(*ast.IfStatement)
	op2 := if2.Consequence.Expression.(*ast.OperatorExpression)
	testConstant(t, "2 + 1", op2.Operand.Literal)
	testConstant(t, "2 + 1 - 1 + 1", op2.ComparisonValue)

	sw := script.Body.Statements[5].(*ast.SwitchStatement)
	testConstant(t, "2 + 1 - 1", sw.Operand.Literal)
	testConstant(t, "2", sw.Cases[0].Value.Literal)

	ms := program.TopLevelStatements[1].(*ast.MapScriptsStatement)
	frame := ms.TableMapScripts[0].Entries[0]
	testConstant(t, "2 + 1 - 1", frame.Condition.Literal)
	testConstant(t, "2", frame.Comparison)
}

func testConstant(t *testing.T, expected, actual string) {
	if actual != expected {
		t.Errorf("Expected '%s', but got '%s'", expected, actual)
	}
}

type labelTest struct {
	commandIndex int
	name         string
	isGlobal     bool
}

func TestLabelStatements(t *testing.T) {
	input := `
script MyScript {
	lock
MyLabel:
	foo(1, 2)
MyLabel2(global): bar
	release
}

script MyScript2 {MyLabel3:}
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "../font_config.json", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}
	if len(program.TopLevelStatements) != 2 {
		t.Fatalf("program.TopLevelStatements does not contain 2 statements. got=%d", len(program.TopLevelStatements))
	}

	tests := []struct {
		expectedLabels []labelTest
	}{
		{
			[]labelTest{
				{
					commandIndex: 1,
					name:         "MyLabel",
					isGlobal:     false,
				},
				{
					commandIndex: 3,
					name:         "MyLabel2",
					isGlobal:     true,
				},
			},
		},
		{
			[]labelTest{
				{
					commandIndex: 0,
					name:         "MyLabel3",
					isGlobal:     false,
				},
			},
		},
	}

	for i, tt := range tests {
		stmt := program.TopLevelStatements[i]
		if !testLabels(t, stmt, tt.expectedLabels) {
			return
		}
	}
}

func testLabels(t *testing.T, s ast.Statement, expectedLabels []labelTest) bool {
	if s.TokenLiteral() != "script" {
		t.Errorf("s.TokenLiteral not 'script'. got=%q", s.TokenLiteral())
		return false
	}

	scriptStmt, ok := s.(*ast.ScriptStatement)
	if !ok {
		t.Errorf("s not %T. got=%T", &ast.ScriptStatement{}, s)
		return false
	}

	if scriptStmt.Body == nil {
		t.Errorf("scriptStmt.Body was nil")
		return false
	}

	for _, expectedLabelTest := range expectedLabels {
		expectedLabel := scriptStmt.Body.Statements[expectedLabelTest.commandIndex]
		labelStmt, ok := expectedLabel.(*ast.LabelStatement)
		if !ok {
			t.Errorf("s not %T. got=%T", &ast.LabelStatement{}, s)
			return false
		}

		if labelStmt.Name.Value != expectedLabelTest.name {
			t.Errorf("labelStmt.Name.Value not '%s'. got=%s", expectedLabelTest.name, labelStmt.Name.Value)
			return false
		}

		if labelStmt.IsGlobal != expectedLabelTest.isGlobal {
			t.Errorf("labelStmt.IsGlobal not '%t'. got=%t", expectedLabelTest.isGlobal, labelStmt.IsGlobal)
			return false
		}
	}

	return true
}

var zero = 0

func TestAutoVarCommandsSwitchStatement(t *testing.T) {
	input := `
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
`
	l := lexer.New(input)
	p := New(l, CommandConfig{
		AutoVarCommands: map[string]AutoVarCommand{
			"multichoice": {VarName: "VAR_MULTICHOICE_RESULT"},
			"specialvar":  {VarNameArgPosition: &zero},
		},
	}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf(err.Error())
	}

	scriptStmt := program.TopLevelStatements[0].(*ast.ScriptStatement)
	multichoiceStmt, ok := scriptStmt.Body.Statements[0].(*ast.CommandStatement)
	if !ok {
		t.Fatalf("not a command statement\n")
	}
	if multichoiceStmt.Name.Value != "multichoice" {
		t.Fatalf("autovar switch command != 'multichoice'. Got '%s' instead.", multichoiceStmt.Name.Value)
	}
	if len(multichoiceStmt.Args) != 4 {
		t.Fatalf("autovar switch multichoice should have 4 args. Got '%d' instead.", len(multichoiceStmt.Args))
	}
	switchStmt, ok := scriptStmt.Body.Statements[1].(*ast.SwitchStatement)
	if !ok {
		t.Fatalf("not a switch statement\n")
	}
	if switchStmt.Operand.Literal != "VAR_MULTICHOICE_RESULT" {
		t.Fatalf("autovar switchStmt.Operand != VAR_MULTICHOICE_RESULT. Got '%s' instead.", switchStmt.Operand.Literal)
	}
	if len(switchStmt.Cases) != 3 {
		t.Fatalf("len(switchStmt.Cases) != 3. Got '%d' instead.", len(switchStmt.Cases))
	}
	if switchStmt.DefaultCase != nil {
		t.Fatalf("switchStmt.DefaultCase is expected to be nil")
	}
	testSwitchCase(t, switchStmt.Cases[0], "2", 1)
	testSwitchCase(t, switchStmt.Cases[1], "1", 0)
	testSwitchCase(t, switchStmt.Cases[2], "0", 1)

	specialvar, ok := scriptStmt.Body.Statements[2].(*ast.CommandStatement)
	if !ok {
		t.Fatalf("not a command statement\n")
	}
	if specialvar.Name.Value != "specialvar" {
		t.Fatalf("autovar switch command != 'specialvar'. Got '%s' instead.", specialvar.Name.Value)
	}
	if len(specialvar.Args) != 2 {
		t.Fatalf("autovar switch specialvar should have 2 args. Got '%d' instead.", len(specialvar.Args))
	}
	switchStmt, ok = scriptStmt.Body.Statements[3].(*ast.SwitchStatement)
	if !ok {
		t.Fatalf("not a switch statement\n")
	}
	if switchStmt.Operand.Literal != "VAR_FOO" {
		t.Fatalf("autovar switchStmt.Operand != VAR_FOO. Got '%s' instead.", switchStmt.Operand.Literal)
	}
	if len(switchStmt.Cases) != 3 {
		t.Fatalf("len(switchStmt.Cases) != 3. Got '%d' instead.", len(switchStmt.Cases))
	}
	if switchStmt.DefaultCase != nil {
		t.Fatalf("switchStmt.DefaultCase is expected to be nil")
	}
	testSwitchCase(t, switchStmt.Cases[0], "4", 1)
	testSwitchCase(t, switchStmt.Cases[1], "5", 0)
	testSwitchCase(t, switchStmt.Cases[2], "6", 1)
}

// The unknown fontID error is tested here rather than in
// tests/fixtures/parse_errors because its message lists the valid font IDs in
// Go map order, which is random, so the message can only match a regex.
func TestUnknownFontIDError(t *testing.T) {
	input := `
text Foo {
	format("Hi", "invalidFontID")
}`
	l := lexer.New(input)
	p := New(l, CommandConfig{
		AutoVarCommands: map[string]AutoVarCommand{
			"specialvar": {VarNameArgPosition: &two},
		},
	}, "../font_config.json", "", 0, nil)
	_, err := p.ParseProgram()
	if err == nil {
		t.Fatal("expected an unknown fontID error, but no error occurred")
	}
	parseErr, ok := err.(ParseError)
	if !ok {
		t.Fatalf("expected a ParseError, but got %T '%s'", err, err.Error())
	}
	got := []int{parseErr.LineNumberStart, parseErr.LineNumberEnd, parseErr.CharStart, parseErr.CharEnd, parseErr.Utf8CharStart, parseErr.Utf8CharEnd}
	expected := []int{3, 3, 14, 29, 14, 29}
	if fmt.Sprint(got) != fmt.Sprint(expected) {
		t.Errorf("line_start, line_end, char_start, char_end, utf8_char_start, utf8_char_end: expected %v, got %v", expected, got)
	}
	// font_config.json has two fonts, so there are two possible orders.
	pattern := `^unknown fontID 'invalidFontID' used in format\(\)\. List of valid fontIDs are '\[(1_latin_rse 1_latin_frlg|1_latin_frlg 1_latin_rse)\]'$`
	if matched, _ := regexp.MatchString(pattern, parseErr.Message); !matched {
		t.Errorf("message: expected to match %s, got '%s'", pattern, parseErr.Message)
	}
}

// The parse error test cases live in tests/fixtures/parse_errors, one
// directory per case, so that the Go and C++ implementations are checked
// against the same files. See tests/fixtures/README.md for the layout.
const parseErrorFixturesDir = "../tests/fixtures/parse_errors"

// two exists because VarNameArgPosition takes a pointer.
var two = 2

func TestParseErrorFixtures(t *testing.T) {
	entries, err := os.ReadDir(parseErrorFixturesDir)
	if err != nil {
		t.Fatal(err)
	}
	if len(entries) == 0 {
		t.Fatalf("no test cases found in %s", parseErrorFixturesDir)
	}
	for _, entry := range entries {
		if !entry.IsDir() {
			t.Errorf("unexpected file %s in %s; every case must be a directory", entry.Name(), parseErrorFixturesDir)
			continue
		}
		t.Run(entry.Name(), func(t *testing.T) {
			runParseErrorFixture(t, filepath.Join(parseErrorFixturesDir, entry.Name()))
		})
	}
}

// runParseErrorFixture parses a case's input.pory and checks that it fails
// with exactly the ParseError described by expected_error.txt.
func runParseErrorFixture(t *testing.T, dir string) {
	entries, err := os.ReadDir(dir)
	if err != nil {
		t.Fatal(err)
	}
	// A case directory holds exactly these two files.
	files := map[string]bool{}
	for _, entry := range entries {
		if entry.Name() != "input.pory" && entry.Name() != "expected_error.txt" {
			t.Fatalf("unexpected file %s in case directory", entry.Name())
		}
		files[entry.Name()] = true
	}
	if !files["input.pory"] {
		t.Fatal("case has no input.pory")
	}
	if !files["expected_error.txt"] {
		t.Fatal("case has no expected_error.txt")
	}

	expected := parseExpectedError(t, readFixture(t, dir, "expected_error.txt"))
	// Every case is parsed with the configuration given in the README.
	l := lexer.New(readFixture(t, dir, "input.pory"))
	p := New(l, CommandConfig{
		AutoVarCommands: map[string]AutoVarCommand{
			"specialvar": {VarNameArgPosition: &two},
		},
	}, "../font_config.json", "", 0, nil)
	_, err = p.ParseProgram()
	if err == nil {
		t.Fatalf("expected error '%s', but no error occurred", expected.Message)
	}
	parseErr, ok := err.(ParseError)
	if !ok {
		t.Fatalf("expected a ParseError, but got %T '%s'", err, err.Error())
	}
	expectedText := fmt.Sprintf("line %d: %s", expected.LineNumberStart, expected.Message)
	if err.Error() != expectedText {
		t.Errorf("error text: expected '%s', got '%s'", expectedText, err.Error())
	}
	if parseErr.Message != expected.Message {
		t.Errorf("message: expected '%s', got '%s'", expected.Message, parseErr.Message)
	}
	positions := []struct {
		key           string
		expected, got int
	}{
		{"line_start", expected.LineNumberStart, parseErr.LineNumberStart},
		{"line_end", expected.LineNumberEnd, parseErr.LineNumberEnd},
		{"char_start", expected.CharStart, parseErr.CharStart},
		{"char_end", expected.CharEnd, parseErr.CharEnd},
		{"utf8_char_start", expected.Utf8CharStart, parseErr.Utf8CharStart},
		{"utf8_char_end", expected.Utf8CharEnd, parseErr.Utf8CharEnd},
	}
	for _, position := range positions {
		if position.got != position.expected {
			t.Errorf("%s: expected %d, got %d", position.key, position.expected, position.got)
		}
	}
}

// parseExpectedError reads expected_error.txt, which has one key=value per
// line. It is strict, so that a typo fails the case instead of being ignored.
func parseExpectedError(t *testing.T, text string) ParseError {
	if strings.Contains(text, "\r") {
		t.Fatal("expected_error.txt contains a carriage return; use LF line endings")
	}
	var e ParseError
	positions := []struct {
		key   string
		value *int
	}{
		{"line_start", &e.LineNumberStart},
		{"line_end", &e.LineNumberEnd},
		{"char_start", &e.CharStart},
		{"char_end", &e.CharEnd},
		{"utf8_char_start", &e.Utf8CharStart},
		{"utf8_char_end", &e.Utf8CharEnd},
	}
	seen := map[string]bool{}
	for _, line := range strings.Split(text, "\n") {
		if line == "" {
			continue
		}
		key, value, found := strings.Cut(line, "=")
		if !found || value == "" {
			t.Fatalf("expected_error.txt: expected key=value, got '%s'", line)
		}
		if seen[key] {
			t.Fatalf("expected_error.txt: repeated key '%s'", line)
		}
		seen[key] = true
		if key == "message" {
			e.Message = value
			continue
		}
		known := false
		for _, position := range positions {
			if position.key != key {
				continue
			}
			known = true
			// Digits only, since ParseInt would also accept a sign. The
			// bound is a signed 32-bit int, so the Go and C++ runners agree.
			n, err := strconv.ParseInt(value, 10, 32)
			if strings.Trim(value, "0123456789") != "" || err != nil {
				t.Fatalf("expected_error.txt: expected a non-negative 32-bit integer, got '%s'", line)
			}
			*position.value = int(n)
		}
		if !known {
			t.Fatalf("expected_error.txt: unknown key '%s'", line)
		}
	}
	if !seen["message"] {
		t.Fatal("expected_error.txt: missing key 'message'")
	}
	for _, position := range positions {
		if !seen[position.key] {
			t.Fatalf("expected_error.txt: missing key '%s'", position.key)
		}
	}
	return e
}

// readFixture returns the exact bytes of a fixture file.
func readFixture(t *testing.T, dir, name string) string {
	bytes, err := os.ReadFile(filepath.Join(dir, name))
	if err != nil {
		t.Fatal(err)
	}
	return string(bytes)
}

func TestTextLineWidthWarnings(t *testing.T) {
	// Text block with a line that exceeds the max width should produce a warning.
	// Using testFontID ("TEST") where each char is 10px wide and space is 10px.
	// "ABCDEFGHIJK" = 11 chars * 10px = 110px, maxLineLength=100 -> warning
	input := `
text MyText {
	"ABCDEFGHIJK"
}
`
	l := lexer.New(input)
	p := NewLintParser(l, CommandConfig{}, "../font_config.json", testFontID, 100)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf("unexpected parse error: %s", err.Error())
	}
	if len(program.Warnings) == 0 {
		t.Fatalf("expected at least 1 warning for text exceeding line width, got 0")
	}
	matched, _ := regexp.MatchString(`exceeds maximum width`, program.Warnings[0].Message)
	if !matched {
		t.Errorf("expected warning message about exceeding width, got: %s", program.Warnings[0].Message)
	}
}

func TestTextLineWidthNoWarningWhenWithinLimit(t *testing.T) {
	// "ABCDE" = 5 chars * 10px = 50px, maxLineLength=100 -> no warning
	input := `
text MyText {
	"ABCDE"
}
`
	l := lexer.New(input)
	p := NewLintParser(l, CommandConfig{}, "../font_config.json", testFontID, 100)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf("unexpected parse error: %s", err.Error())
	}
	if len(program.Warnings) != 0 {
		t.Errorf("expected no warnings, got %d: %s", len(program.Warnings), program.Warnings[0].Message)
	}
}

func TestFormatDoesNotProduceWarnings(t *testing.T) {
	// format() handles its own wrapping, so it should NOT produce line width warnings.
	input := `
text MyText {
	format("ABCDEFGHIJKLMNOPQRSTUVWXYZ")
}
`
	l := lexer.New(input)
	p := NewLintParser(l, CommandConfig{}, "../font_config.json", testFontID, 100)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf("unexpected parse error: %s", err.Error())
	}
	if len(program.Warnings) != 0 {
		t.Errorf("expected no warnings for format(), got %d: %s", len(program.Warnings), program.Warnings[0].Message)
	}
}

func TestCommandInlineStringWarning(t *testing.T) {
	// Command with inline string that's too long should produce a warning.
	input := `
script MyScript {
	msgbox("ABCDEFGHIJK")
}
`
	l := lexer.New(input)
	p := NewLintParser(l, CommandConfig{}, "../font_config.json", testFontID, 100)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf("unexpected parse error: %s", err.Error())
	}
	if len(program.Warnings) == 0 {
		t.Fatalf("expected at least 1 warning for inline string exceeding line width, got 0")
	}
}

func TestAutoStringWarningLineNumbers(t *testing.T) {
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
	input := `
text MyText {
    "Short
    ABCDEFGHIJK
    End"
}
`
	l := lexer.New(input)
	p := NewLintParser(l, CommandConfig{}, "../font_config.json", testFontID, 100)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf("unexpected parse error: %s", err.Error())
	}
	if len(program.Warnings) == 0 {
		t.Fatalf("expected at least 1 warning for AUTOSTRING line exceeding width, got 0")
	}
	w := program.Warnings[0]
	if w.LineNumberStart != 4 {
		t.Errorf("expected warning on source line 4, got line %d", w.LineNumberStart)
	}
	if w.Utf8CharStart != 4 {
		t.Errorf("expected Utf8CharStart 4, got %d", w.Utf8CharStart)
	}
	if w.OverflowUtf8CharStart != 14 {
		t.Errorf("expected overflow UTF-8 character start 14, got %d", w.OverflowUtf8CharStart)
	}
	if w.Utf8CharEnd != 15 {
		t.Errorf("expected Utf8CharEnd 15, got %d", w.Utf8CharEnd)
	}
}

func TestManualLineBreakSubSegmentWarning(t *testing.T) {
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
	input := "\ntext MyText {\n\t\"Short\\nABCDEFGHIJK\"\n}\n"
	l := lexer.New(input)
	p := NewLintParser(l, CommandConfig{}, "../font_config.json", testFontID, 100)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf("unexpected parse error: %s", err.Error())
	}
	if len(program.Warnings) != 1 {
		t.Fatalf("expected 1 warning, got %d", len(program.Warnings))
	}
	w := program.Warnings[0]
	if w.Utf8CharStart != 9 {
		t.Errorf("expected Utf8CharStart 9, got %d", w.Utf8CharStart)
	}
	if w.OverflowUtf8CharStart != 19 {
		t.Errorf("expected overflow UTF-8 character start 19, got %d", w.OverflowUtf8CharStart)
	}
	if w.Utf8CharEnd != 20 {
		t.Errorf("expected Utf8CharEnd 20, got %d", w.Utf8CharEnd)
	}
}

func TestLineTooLongWarningWithTextReplacements(t *testing.T) {
	// Widths are validated on the replaced text, but warning positions must
	// point at the original source. Each input is on its own line after a
	// tab, so the string's content starts at column 2. TEST font glyphs are
	// 10px and control codes are 100px, so with maxWidth=100 the 11th glyph
	// overflows.
	tests := []struct {
		source                string
		utf8CharStart         int
		overflowUtf8CharStart int
		utf8CharEnd           int
		charStart             int
		overflowCharStart     int
		charEnd               int
	}{
		// "\e" -> "é" shrinks the text. Overflow is at "G" (11th glyph).
		{`\e\e\e\eABCDEFGHIJK`, 2, 16, 21, 2, 16, 21},
		// "\au" -> "{UP_ARROW}" grows the text. Overflow is at "\au".
		{`Hi\auABCDEFG`, 2, 4, 14, 2, 4, 14},
		// Multi-byte source characters mixed with replacements. Overflow is
		// at "I" (11th glyph).
		{`é\eABCDEFGHIJ`, 2, 13, 15, 2, 14, 16},
	}
	for _, tt := range tests {
		input := "text MyText {\n\t\"" + tt.source + "\"\n}\n"
		p := NewLintParser(lexer.New(input), CommandConfig{}, "../font_config.json", testFontID, 100)
		program, err := p.ParseProgram()
		if err != nil {
			t.Fatalf("%s: unexpected parse error: %s", tt.source, err.Error())
		}
		if len(program.Warnings) != 1 {
			t.Fatalf("%s: expected 1 warning, got %d", tt.source, len(program.Warnings))
		}
		w := program.Warnings[0]
		if w.LineNumberStart != 2 || w.LineNumberEnd != 2 {
			t.Errorf("%s: expected warning on line 2, got lines %d-%d", tt.source, w.LineNumberStart, w.LineNumberEnd)
		}
		if w.Utf8CharStart != tt.utf8CharStart || w.OverflowUtf8CharStart != tt.overflowUtf8CharStart || w.Utf8CharEnd != tt.utf8CharEnd {
			t.Errorf("%s: expected UTF-8 chars start=%d overflow=%d end=%d, got start=%d overflow=%d end=%d", tt.source, tt.utf8CharStart, tt.overflowUtf8CharStart, tt.utf8CharEnd, w.Utf8CharStart, w.OverflowUtf8CharStart, w.Utf8CharEnd)
		}
		if w.CharStart != tt.charStart || w.OverflowCharStart != tt.overflowCharStart || w.CharEnd != tt.charEnd {
			t.Errorf("%s: expected chars start=%d overflow=%d end=%d, got start=%d overflow=%d end=%d", tt.source, tt.charStart, tt.overflowCharStart, tt.charEnd, w.CharStart, w.OverflowCharStart, w.CharEnd)
		}
	}
}

func TestLineTooLongWarningWithNewlineTextReplacement(t *testing.T) {
	// A replacement that inserts a real newline splits one source line into
	// two logical lines. The second one must still map back to its source
	// position.
	input := "text MyText {\n\t\"Hi\\zABCDEFGHIJK\"\n}\n"
	p := NewLintParser(lexer.New(input), CommandConfig{}, "../font_config.json", testFontID, 100)
	fc := FontConfig{TextReplacements: []TextReplacement{{Pattern: `\z`, Replacement: "\n"}}}
	if err := fc.compileReplacements(); err != nil {
		t.Fatalf("compileReplacements failed: %s", err)
	}
	p.fonts = &fc
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf("unexpected parse error: %s", err.Error())
	}
	if len(program.Warnings) != 1 {
		t.Fatalf("expected 1 warning, got %d", len(program.Warnings))
	}
	w := program.Warnings[0]
	if w.LineNumberStart != 2 {
		t.Errorf("expected warning on source line 2, got line %d", w.LineNumberStart)
	}
	if w.Utf8CharStart != 6 {
		t.Errorf("expected Utf8CharStart 6, got %d", w.Utf8CharStart)
	}
	if w.OverflowUtf8CharStart != 16 {
		t.Errorf("expected OverflowUtf8CharStart 16, got %d", w.OverflowUtf8CharStart)
	}
	if w.Utf8CharEnd != 17 {
		t.Errorf("expected Utf8CharEnd 17, got %d", w.Utf8CharEnd)
	}
}

func TestNoFontConfigNoWarnings(t *testing.T) {
	// When no font config is provided, validation should be silently skipped.
	input := `
text MyText {
	"ABCDEFGHIJKLMNOPQRSTUVWXYZ"
}
`
	l := lexer.New(input)
	p := NewLintParser(l, CommandConfig{}, "", "", 0)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf("unexpected parse error: %s", err.Error())
	}
	if len(program.Warnings) != 0 {
		t.Errorf("expected no warnings when no font config, got %d", len(program.Warnings))
	}
}

func TestTextReplacementsIntegration(t *testing.T) {
	input := `text MyText {
	"Hello \m and \f"
}
script MyScript {
	msgbox("Wait \h30 \qohi\qc")
}`

	l := lexer.New(input)
	p := New(l, CommandConfig{}, "../font_config.json", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf("unexpected parse error: %s", err.Error())
	}

	if len(program.Texts) < 2 {
		t.Fatalf("expected at least 2 texts, got %d", len(program.Texts))
	}

	inlineTextValue := program.Texts[0].Value
	expectedInline := "Wait {PAUSE_30} “hi”$"
	if inlineTextValue != expectedInline {
		t.Errorf("text replacement in command arg: expected %q, got %q", expectedInline, inlineTextValue)
	}

	textValue := program.Texts[1].Value
	expectedText := "Hello ♂ and ♀$"
	if textValue != expectedText {
		t.Errorf("text replacement in text{}: expected %q, got %q", expectedText, textValue)
	}
}

func TestTextReplacementsNoConfigFile(t *testing.T) {
	input := `
text MyText {
	"Blah blah \m"
}
`
	l := lexer.New(input)
	p := New(l, CommandConfig{}, "", "", 0, nil)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatalf("unexpected parse error: %s", err.Error())
	}

	if len(program.Texts) < 1 {
		t.Fatalf("expected at least 1 text, got %d", len(program.Texts))
	}
	textValue := program.Texts[0].Value
	if textValue != `Blah blah \m$` {
		t.Errorf("expected no replacements without config, got %q", textValue)
	}
}
