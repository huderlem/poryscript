#pragma once

#include <memory>
#include <string>
#include <vector>

#include "token.h"

namespace poryscript {

// Node is an interface that represents a node in a Poryscript AST.
struct Node {
    virtual ~Node() = default;
    virtual std::string TokenLiteral() const = 0;
};

// Statement is an interface that represents a statement node in a Poryscript AST.
struct Statement : Node {
    virtual ~Statement() = default;
    virtual std::vector<const Statement*> AllChildren() const = 0;
};

// Text holds a label and value for some script text.
struct Text {
    std::string Name;
    std::string Value;
    std::string StringType;
    bool IsGlobal = false;
    poryscript::Token Token;
};

// WarningType identifies the category of a warning.
using WarningType = std::string;

static const WarningType WarningLineTooLong = "line_too_long";

// Warning represents a non-fatal diagnostic produced during parsing.
struct Warning {
    WarningType Type;
    int LineNumberStart = 0;
    int LineNumberEnd = 0;
    int CharStart = 0;
    int Utf8CharStart = 0;
    int OverflowCharStart = 0;
    int OverflowUtf8CharStart = 0;
    int CharEnd = 0;
    int Utf8CharEnd = 0;
    std::string Message;
};

// Program represents the root-level Node in any Poryscript AST.
struct Program : Node {
    std::vector<std::unique_ptr<Statement>> TopLevelStatements;
    std::vector<Text> Texts;
    std::vector<Warning> Warnings;

    // TokenLiteral returns a string representation of the Program node.
    std::string TokenLiteral() const override;
};

// BlockStatement is a Poryscript block, which can hold many statements and blocks inside.
// It is defined by curly braces.
struct BlockStatement : Statement {
    poryscript::Token Token;
    std::vector<std::unique_ptr<Statement>> Statements;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the block statement.
    std::string TokenLiteral() const override;
};

// Identifier represents a Poryscript identifier.
struct Identifier : Node {
    poryscript::Token Token;
    std::string Value;

    // TokenLiteral returns a string representation of the identifier.
    std::string TokenLiteral() const override;
};

// ScriptStatement is a Poryscript script statement. Script statements define
// the block of a script's execution.
struct ScriptStatement : Statement {
    poryscript::Token Token;
    Identifier Name;
    std::unique_ptr<BlockStatement> Body;
    Type Scope = ILLEGAL;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the script statement.
    std::string TokenLiteral() const override;
};

// CommandStatement is a Poryscript command statement. Command statements map directly to
// original engine script commands.
struct CommandStatement : Statement {
    poryscript::Token Token;
    Identifier Name;
    std::vector<std::string> Args;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the command statement.
    std::string TokenLiteral() const override;
};

// LabelStatement is a Poryscript label statement. A label statement marks
// an indepedently addressable label inside a script, very similar to labels
// used in C's goto statements.
struct LabelStatement : Statement {
    poryscript::Token Token;
    Identifier Name;
    bool IsGlobal = false;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the label statement.
    std::string TokenLiteral() const override;
};

// RawStatement is a Poryscript raw statement. Raw statements are directly
// included into the target bytecode script.
struct RawStatement : Statement {
    poryscript::Token Token;
    std::string Value;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the raw statement.
    std::string TokenLiteral() const override;
};

// TextStatement is a Poryscript text statement. Text statements are included
// into the target bytecode script as native text, and can be auto-formatted.
struct TextStatement : Statement {
    poryscript::Token Token;
    Identifier Name;
    std::string Value;
    std::string StringType;
    Type Scope = ILLEGAL;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the text statement.
    std::string TokenLiteral() const override;
};

// MovementStatement is a Poryscript movement statement. Movement statements represent
// data for the applymovement command.
struct MovementStatement : Statement {
    poryscript::Token Token;
    Identifier Name;
    std::vector<poryscript::Token> MovementCommands;
    Type Scope = ILLEGAL;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the movement statement.
    std::string TokenLiteral() const override;
};

// MartStatement is a Poryscript mart statement.
// Mart statements represent item data for the pokemart command.
struct MartStatement : Statement {
    poryscript::Token Token;
    Identifier Name;
    std::vector<poryscript::Token> TokenItems;
    std::vector<std::string> Items;
    Type Scope = ILLEGAL;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the mart statement.
    std::string TokenLiteral() const override;
};

// BooleanExpression is a part of a boolean expression.
struct BooleanExpression {
    virtual ~BooleanExpression() = default;
    virtual std::string String() const = 0;
};

// BinaryExpression is a binary boolean expression.
struct BinaryExpression : BooleanExpression {
    std::unique_ptr<BooleanExpression> Left;
    Type Operator = ILLEGAL;
    std::unique_ptr<BooleanExpression> Right;

    std::string String() const override;
};

// ComparisonValueType denotes whether or not a comparison value is a numeric value,
// or if it can be interpreted as something other than a raw numeric value. (e.g. the
// gen 3 decomps' "compare" script command treats values as "vars" if the value is in
// the range 0x4000 <= x <= 0x40FF).
enum ComparisonValueType { NormalComparison, StrictValueComparison };

// OperatorExpression represents a built-in operator, like flag(FLAG_1) and var(VAR_1).
struct OperatorExpression : BooleanExpression {
    Token Operand;
    poryscript::Type Operator = ILLEGAL;
    std::string ComparisonValue;
    poryscript::ComparisonValueType ComparisonValueType = NormalComparison;
    poryscript::Type Type = ILLEGAL;
    std::unique_ptr<CommandStatement> PreambleStatement;

    std::string String() const override;
};

// ConditionExpression is the expression for a condition, and the resulting body of statements
// when the expression evaluates to true.
struct ConditionExpression {
    std::unique_ptr<BooleanExpression> Expression;
    std::unique_ptr<BlockStatement> Body;
};

// IfStatement is an if statement in Poryscript.
struct IfStatement : Statement {
    poryscript::Token Token;
    std::unique_ptr<ConditionExpression> Consequence;
    std::vector<std::unique_ptr<ConditionExpression>> ElifConsequences;
    std::unique_ptr<BlockStatement> ElseConsequence;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the if statement.
    std::string TokenLiteral() const override;
};

// WhileStatement is a while statement in Poryscript.
struct WhileStatement : Statement {
    poryscript::Token Token;
    std::unique_ptr<ConditionExpression> Consequence;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the while statement.
    std::string TokenLiteral() const override;
};

// DoWhileStatement is a do-while statement in Poryscript.
struct DoWhileStatement : Statement {
    poryscript::Token Token;
    std::unique_ptr<ConditionExpression> Consequence;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the do...while statement.
    std::string TokenLiteral() const override;
};

// BreakStatement is a break statement in Poryscript.
struct BreakStatement : Statement {
    poryscript::Token Token;
    const Statement* ScopeStatment = nullptr;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the break statement.
    std::string TokenLiteral() const override;
};

// ContinueStatement is a continue statement in Poryscript.
struct ContinueStatement : Statement {
    poryscript::Token Token;
    const Statement* LoopStatment = nullptr;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the continue statement.
    std::string TokenLiteral() const override;
};

// SwitchCase is a single case in a switch statement.
struct SwitchCase {
    Token Value;
    std::shared_ptr<BlockStatement> Body;
    bool IsDefault = false;
};

// SwitchStatement is a switch statement in Poryscript.
struct SwitchStatement : Statement {
    poryscript::Token Token;
    poryscript::Token Operand;
    std::vector<std::unique_ptr<SwitchCase>> Cases;
    std::unique_ptr<SwitchCase> DefaultCase;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the switch statement.
    std::string TokenLiteral() const override;
};

// MapScript is a single map script with either an inline script implementation or a symbol.
struct MapScript {
    Token Type;
    std::string Name;
    std::unique_ptr<ScriptStatement> Script;
};

// TableMapScriptEntry is a single map script entry in a table-based map script.
struct TableMapScriptEntry {
    Token Condition;
    std::string Comparison;
    std::string Name;
    std::unique_ptr<ScriptStatement> Script;
};

// TableMapScript is a table of map scripts that correspond to variable states.
struct TableMapScript {
    Token Type;
    std::string Name;
    std::vector<TableMapScriptEntry> Entries;
};

// MapScriptsStatement is a Poryscript mapscripts statement. It facilitates
// various map scripts.
struct MapScriptsStatement : Statement {
    poryscript::Token Token;
    Identifier Name;
    std::vector<MapScript> MapScripts;
    std::vector<TableMapScript> TableMapScripts;
    Type Scope = ILLEGAL;

    std::vector<const Statement*> AllChildren() const override;

    // TokenLiteral returns a string representation of the mapscripts statement.
    std::string TokenLiteral() const override;
};

}  // namespace poryscript
