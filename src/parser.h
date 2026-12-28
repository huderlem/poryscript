#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "json11.hpp"

#include "ast.h"
#include "formattext.h"
#include "lexer.h"
#include "parse_error.h"
#include "token.h"

namespace poryscript {

struct impMovement {
    CommandStatement* command = nullptr;
    int argPos = 0;
    std::vector<Token> movements;
    std::string scriptName;
};

struct impText {
    CommandStatement* command = nullptr;
    int argPos = 0;
    Token text;
    std::string stringType;
    std::string scriptName;
};

struct impData {
    std::vector<impText> texts;
    std::vector<impMovement> movements;

    void add(const impData& other);
};

// textValue is the text of a string or a format() operator, and its string type.
struct textValue {
    std::string value;
    std::string stringType;
};

using textKey = std::pair<std::string, std::string>;  // value, strType

struct AutoVarCommand {
    std::string VarName;
    std::optional<int> VarNameArgPosition;
};

struct CommandConfig {
    std::map<std::string, AutoVarCommand> AutoVarCommands;
};

// CommandConfigFromJson builds a CommandConfig from its JSON object. Throws a
// std::runtime_error if a field is invalid.
CommandConfig CommandConfigFromJson(const json11::Json& json);

struct Parser;

using poryswitchListValueParser = std::function<std::vector<Token>(Parser* p, bool allowMultiple)>;

// Parser is a Poryscript AST parser.
struct Parser {
    Lexer l;
    Token curToken;
    Token peekToken;
    Token peek2Token;
    Token peek3Token;
    Token peek4Token;
    impData implicitData;
    std::vector<Text> inlineTexts;
    std::map<textKey, std::string> inlineTextsSet;
    std::map<std::string, int> inlineTextCounts;
    std::vector<std::unique_ptr<MovementStatement>> inlineMovements;
    std::map<std::string, std::string> inlineMovementsSet;
    std::map<std::string, int> inlineMovementCounts;
    std::vector<const TextStatement*> textStatements;
    std::vector<const Statement*> breakStack;
    std::vector<const Statement*> continueStack;
    CommandConfig commandConfig;
    std::string fontConfigFilepath;
    std::string defaultFontID;
    std::optional<FontConfig> fonts;
    int maxLineLength = 0;
    std::map<std::string, std::string> compileSwitches;
    std::map<std::string, std::string> constants;
    bool enableEnvironmentErrors = false;
    bool enableDiagnosticWarnings = false;
    std::vector<Warning> warnings;

    // New creates a new Poryscript AST Parser.
    Parser(Lexer l, const CommandConfig& commandConfig, const std::string& fontConfigFilepath, const std::string& defaultFontID, int maxLineLength, const std::map<std::string, std::string>& compileSwitches);

    // loadFonts loads the font config, if it isn't loaded yet, and returns whether
    // there is one. If it can't be read, format() warns and goes on with whatever
    // could be, and everything else does without it. An invalid regex in it is
    // always an error.
    bool loadFonts(bool forFormat);

    void validateTextLineWidth(const Token& tok);

    // applyTextReplacements applies any configured text substitution rules from
    // the font config to the given string. Returns the string unchanged if no
    // font config is available.
    std::string applyTextReplacements(const std::string& text);

    void pushBreakStack(const Statement* statement);
    void popBreakStack();
    const Statement* peekBreakStack() const;
    void pushContinueStack(const Statement* statement);
    void popContinueStack();
    const Statement* peekContinueStack() const;
    void nextToken();
    bool peekTokenIs(const Type& expectedType) const;
    bool peek2TokenIs(const Type& expectedType) const;
    bool peek3TokenIs(const Type& expectedType) const;
    bool peek4TokenIs(const Type& expectedType) const;
    std::optional<ParseError> expectPeek(const Type& expectedType);
    std::tuple<std::optional<std::string>, std::unique_ptr<CommandStatement>, impData> expectPeekVarOrAutoVar(const std::string& scriptName);
    bool peekTokenIsAutoVar() const;

    // ParseProgram parses a Poryscript file into an AST.
    std::unique_ptr<Program> ParseProgram();

    std::unique_ptr<Statement> parseTopLevelStatement();
    void addImplicitData(const impData& implicitData);
    void addImplicitTexts(const std::vector<impText>& texts);
    void addImplicitMovements(const std::vector<impMovement>& movements);
    Type parseScopeModifier(const Type& defaultScope);
    std::tuple<std::unique_ptr<ScriptStatement>, impData> parseScriptStatement();
    std::tuple<std::unique_ptr<BlockStatement>, impData> parseBlockStatement(const std::string& scriptName, const Token& startToken);
    std::tuple<std::shared_ptr<BlockStatement>, impData> parseSwitchBlockStatement(const std::string& scriptName, const Token& startToken);
    std::tuple<std::vector<std::unique_ptr<Statement>>, impData> parseStatement(const std::string& scriptName);
    std::tuple<std::unique_ptr<CommandStatement>, impData> parseCommandStatement(const std::string& scriptName);
    std::unique_ptr<LabelStatement> tryParseLabelStatement();
    std::unique_ptr<RawStatement> parseRawStatement();
    std::unique_ptr<TextStatement> parseTextStatement();
    textValue parseTextValue();
    std::tuple<std::string, std::string> parsePoryswitchHeader();
    std::map<std::string, textValue> parsePoryswitchTextCases();
    textValue parsePoryswitchTextStatement();
    std::unique_ptr<MovementStatement> parseMovementStatement();
    std::vector<Token> parsePoryswitchListStatement(const poryswitchListValueParser& parseFunc);
    std::map<std::string, std::vector<Token>> parsePoryswitchListCases(const poryswitchListValueParser& parseFunc);
    std::unique_ptr<MartStatement> parseMartStatement();
    std::tuple<std::unique_ptr<MapScriptsStatement>, impData> parseMapscriptsStatement();
    std::vector<Token> parseMovesOperator();
    std::tuple<Token, textValue> parseFormatStringOperator();
    std::tuple<std::unique_ptr<IfStatement>, impData> parseIfStatement(const std::string& scriptName);
    std::tuple<std::unique_ptr<WhileStatement>, impData> parseWhileStatement(const std::string& scriptName);
    std::tuple<std::unique_ptr<DoWhileStatement>, impData> parseDoWhileStatement(const std::string& scriptName);
    std::unique_ptr<BreakStatement> parseBreakStatement(const std::string& scriptName);
    std::unique_ptr<ContinueStatement> parseContinueStatement(const std::string& scriptName);
    std::tuple<std::unique_ptr<SwitchStatement>, std::unique_ptr<CommandStatement>, impData> parseSwitchStatement(const std::string& scriptName);
    std::tuple<std::unique_ptr<ConditionExpression>, impData> parseConditionExpression(const std::string& scriptName, bool requireExpression);
    std::tuple<std::unique_ptr<BooleanExpression>, impData> parseBooleanExpression(bool single, bool negated, const std::string& scriptName);
    std::tuple<std::unique_ptr<BooleanExpression>, impData> parseRightSideExpression(std::unique_ptr<BooleanExpression> left, bool single, bool negated, const std::string& scriptName);
    std::tuple<std::unique_ptr<OperatorExpression>, impData> parseLeafBooleanExpression(const std::string& scriptName);
    void parseConditionVarOperator(OperatorExpression* expression);
    void parseConditionFlagLikeOperator(OperatorExpression* expression, const std::string& operatorName);

    // Automatically adds a terminator character to the text, if it doesn't already have one.
    std::string formatTextTerminator(std::string text, const std::string& strType) const;

    std::tuple<std::vector<std::unique_ptr<Statement>>, impData> parsePoryswitchStatement(const std::string& scriptName);
    std::map<std::string, std::tuple<std::vector<std::unique_ptr<Statement>>, impData>> parsePoryswitchStatementCases(const std::string& scriptName);
    std::tuple<std::vector<std::unique_ptr<Statement>>, impData> parsePoryswitchStatements(const std::string& scriptName, bool allowMultiple);
    void parseConstant();
    std::string tryReplaceWithConstant(const std::string& value) const;
};

// NewLintParser creates a new Poryscript AST Parser for linting purposes.
Parser NewLintParser(Lexer l, const CommandConfig& commandConfig, const std::string& fontConfigFilepath, const std::string& defaultFontID, int maxLineLength);

}  // namespace poryscript
