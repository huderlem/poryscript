#include "parser.h"

#include <cstdint>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "json11.hpp"

#include "ast.h"
#include "formattext.h"
#include "goutil.h"
#include "lexer.h"
#include "parse_error.h"
#include "token.h"

namespace poryscript {

static std::tuple<AutoVarCommand, std::string> AutoVarCommandFromJson(const json11::Json& json);
static std::tuple<int, int, int> literalSourcePosition(const Token& tok, int offset, bool isEnd);
static std::string getImplicitTextLabel(const std::string& scriptName, int i);
static std::string getImplicitMovementLabel(const std::string& scriptName, int i);
static std::string getMovementsKey(const std::vector<Token>& movements);
static std::vector<Token> parseMovementValue(Parser* p, bool allowMultiple, const Type& closingToken);
static std::vector<Token> parseMartValue(Parser* p, bool allowMultiple);
static Type getNegatedBooleanOperator(const Type& op);

static const std::map<Type, bool> topLevelTokens = {
    {SCRIPT, true},
    {RAW, true},
    {TEXT, true},
    {MOVEMENT, true},
    {MART, true},
    {MAPSCRIPTS, true},
    {CONST, true},
};

void impData::add(const impData& other)
{
    texts.insert(texts.end(), other.texts.begin(), other.texts.end());
    movements.insert(movements.end(), other.movements.begin(), other.movements.end());
}

std::tuple<CommandConfig, std::string> CommandConfigFromJson(const json11::Json& json)
{
    CommandConfig config;
    std::string err;
    jsonCheckType(json, json11::Json::OBJECT, "command config", err);
    json11::Json autoVarCommands = jsonField(json, "autovar_commands");
    jsonCheckType(autoVarCommands, json11::Json::OBJECT, "autovar_commands", err);
    for (const auto& [name, value] : autoVarCommands.object_items()) {
        auto [cmd, cmdErr] = AutoVarCommandFromJson(value);
        config.AutoVarCommands[name] = cmd;
        if (err.empty()) {
            err = cmdErr;
        }
    }
    return {config, err};
}

// AutoVarCommandFromJson builds an AutoVarCommand from its JSON object.
static std::tuple<AutoVarCommand, std::string> AutoVarCommandFromJson(const json11::Json& json)
{
    AutoVarCommand cmd;
    std::string err;
    jsonCheckType(json, json11::Json::OBJECT, "autovar_commands", err);
    json11::Json varName = jsonField(json, "var_name");
    jsonCheckType(varName, json11::Json::STRING, "var_name", err);
    cmd.VarName = varName.string_value();
    json11::Json varNameArgPosition = jsonField(json, "var_name_arg_position");
    if (!varNameArgPosition.is_null()) {
        cmd.VarNameArgPosition = jsonInt(varNameArgPosition, "var_name_arg_position", err);
    }
    return {cmd, err};
}

Parser::Parser(Lexer l, const CommandConfig& commandConfig, const std::string& fontConfigFilepath, const std::string& defaultFontID, int maxLineLength, const std::map<std::string, std::string>& compileSwitches)
    : l(std::move(l)),
      commandConfig(commandConfig),
      fontConfigFilepath(fontConfigFilepath),
      defaultFontID(defaultFontID),
      maxLineLength(maxLineLength),
      compileSwitches(compileSwitches),
      enableEnvironmentErrors(true),
      enableDiagnosticWarnings(false)
{
    // Read five tokens, so curToken, peekToken, peek2Token, peek3Token, and peek4Token are all set.
    nextToken();
    nextToken();
    nextToken();
    nextToken();
    nextToken();
}

Parser NewLintParser(Lexer l, const CommandConfig& commandConfig, const std::string& fontConfigFilepath, const std::string& defaultFontID, int maxLineLength)
{
    Parser p(std::move(l), commandConfig, fontConfigFilepath, defaultFontID, maxLineLength, {});
    p.enableEnvironmentErrors = false;
    p.enableDiagnosticWarnings = true;
    return p;
}

void Parser::validateTextLineWidth(const Token& tok)
{
    if (!enableDiagnosticWarnings || fontConfigFilepath.empty()) {
        return;
    }
    if (!fonts.has_value()) {
        auto [fc, err] = LoadFontConfig(fontConfigFilepath);
        if (!err.empty()) {
            return;
        }
        fonts = fc;
    }

    std::string fontID = defaultFontID;
    if (fontID.empty()) {
        fontID = fonts->DefaultFontID;
    }
    Fonts font;
    if (auto it = fonts->Fonts.find(fontID); it != fonts->Fonts.end()) {
        font = it->second;
    }

    int maxWidth = maxLineLength;
    if (maxWidth <= 0) {
        maxWidth = font.MaxLineLength;
    }

    // Text replacement commands are a little tricky, since they get expanded.
    // Width validation runs on the replaced text, so keep track of where each
    // byte of it came from in order to report positions in the source text.
    auto [text, offsets] = fonts->ApplyTextReplacementsWithOffsets(tok.Literal);
    int cursorOverlapWidth = font.CursorOverlapWidth;
    std::vector<LineTooLongError> lineErrors = fonts->ValidateLineWidths(text, fontID, maxWidth, cursorOverlapWidth);
    if (lineErrors.empty()) {
        return;
    }
    std::vector<int> lineStarts;
    int lineStart = 0;
    for (const std::string& line : stringsSplit(text, "\n")) {
        lineStarts.push_back(lineStart);
        lineStart += int(line.size()) + 1;
    }
    for (const LineTooLongError& le : lineErrors) {
        int start = lineStarts[le.LineIndex] + le.CharOffset;
        int overflow = lineStarts[le.LineIndex] + le.OverflowCharOffset;
        int end = start + le.CharLength;
        auto [lineNumberStart, charStart, utf8CharStart] = literalSourcePosition(tok, offsets[start], false);
        int overflowCharStart = 0;
        int overflowUtf8CharStart = 0;
        std::tie(std::ignore, overflowCharStart, overflowUtf8CharStart) = literalSourcePosition(tok, offsets[overflow], false);
        auto [lineNumberEnd, charEnd, utf8CharEnd] = literalSourcePosition(tok, offsets[end], true);
        Warning newWarning;
        newWarning.Type = WarningLineTooLong;
        newWarning.LineNumberStart = lineNumberStart;
        newWarning.LineNumberEnd = lineNumberEnd;
        newWarning.CharStart = charStart;
        newWarning.Utf8CharStart = utf8CharStart;
        newWarning.OverflowCharStart = overflowCharStart;
        newWarning.OverflowUtf8CharStart = overflowUtf8CharStart;
        newWarning.CharEnd = charEnd;
        newWarning.Utf8CharEnd = utf8CharEnd;
        newWarning.Message = fmtSprintf("line of text exceeds maximum width (%d > %d pixels): \"%s\"", le.PixelWidth, le.MaxWidth, le.LineText.c_str());
        warnings.push_back(newWarning);
    }
}

static std::tuple<int, int, int> literalSourcePosition(const Token& tok, int offset, bool isEnd)
{
    int lineStart = 0;
    std::vector<std::string> lines = stringsSplit(tok.Literal, "\n");
    for (int i = 0; i < int(lines.size()); i++) {
        const std::string& text = lines[i];
        if (offset <= lineStart + int(text.size())) {
            if (i >= int(tok.OriginalLines.size())) {
                break;
            }
            const SourceLinePosition& src = tok.OriginalLines[i];
            int col = offset - lineStart;
            return {src.Line, src.StartChar + col, src.StartUtf8Char + utf8RuneCountInString(text.substr(0, col))};
        }
        lineStart += int(text.size()) + 1;
    }
    if (isEnd) {
        return {tok.EndLineNumber, tok.EndCharIndex, tok.EndUtf8CharIndex};
    }
    return {tok.LineNumber, tok.StartCharIndex, tok.StartUtf8CharIndex};
}

std::string Parser::applyTextReplacements(const std::string& text)
{
    if (fontConfigFilepath.empty()) {
        return text;
    }
    if (!fonts.has_value()) {
        auto [fc, err] = LoadFontConfig(fontConfigFilepath);
        if (!err.empty()) {
            return text;
        }
        fonts = fc;
    }
    return fonts->ApplyTextReplacements(text);
}

void Parser::pushBreakStack(const Statement* statement)
{
    breakStack.push_back(statement);
}

void Parser::popBreakStack()
{
    breakStack.pop_back();
}

const Statement* Parser::peekBreakStack() const
{
    if (breakStack.empty()) {
        return nullptr;
    }
    return breakStack[int(breakStack.size()) - 1];
}

void Parser::pushContinueStack(const Statement* statement)
{
    continueStack.push_back(statement);
}

void Parser::popContinueStack()
{
    continueStack.pop_back();
}

const Statement* Parser::peekContinueStack() const
{
    if (continueStack.empty()) {
        return nullptr;
    }
    return continueStack[int(continueStack.size()) - 1];
}

void Parser::nextToken()
{
    curToken = peekToken;
    peekToken = peek2Token;
    peek2Token = peek3Token;
    peek3Token = peek4Token;
    peek4Token = l.NextToken();
}

bool Parser::peekTokenIs(const Type& expectedType) const
{
    return peekToken.Type == expectedType;
}

bool Parser::peek2TokenIs(const Type& expectedType) const
{
    return peek2Token.Type == expectedType;
}

bool Parser::peek3TokenIs(const Type& expectedType) const
{
    return peek3Token.Type == expectedType;
}

bool Parser::peek4TokenIs(const Type& expectedType) const
{
    return peek4Token.Type == expectedType;
}

std::optional<ParseError> Parser::expectPeek(const Type& expectedType)
{
    if (peekTokenIs(expectedType)) {
        nextToken();
        return std::nullopt;
    }

    return NewParseError(peekToken, fmtSprintf("expected next token to be '%s', got '%s' instead", expectedType.c_str(), peekToken.Literal.c_str()));
}

std::tuple<std::optional<std::string>, std::unique_ptr<CommandStatement>, impData> Parser::expectPeekVarOrAutoVar(const std::string& scriptName)
{
    if (peekTokenIs(VAR)) {
        nextToken();
        if (std::optional<ParseError> err = expectPeek(LPAREN)) {
            throw NewRangeParseError(curToken, peekToken, fmtSprintf("missing '(' after var operator. Got '%s' instead", peekToken.Literal.c_str()));
        }
        return {std::nullopt, nullptr, impData()};
    }
    std::string cmdName = peekToken.Literal;
    if (auto it = commandConfig.AutoVarCommands.find(peekToken.Literal); it != commandConfig.AutoVarCommands.end()) {
        const AutoVarCommand& cmd = it->second;
        nextToken();
        Token commandToken = curToken;
        auto [commandStmt, resultImpData] = parseCommandStatement(scriptName);
        std::string varName = cmd.VarName;
        if (cmd.VarNameArgPosition.has_value()) {
            if (*cmd.VarNameArgPosition > int(commandStmt->Args.size()) - 1) {
                throw NewRangeParseError(commandToken, curToken, fmtSprintf("auto-var command %s has an arg position of %d, but only %d arguments were provided", cmdName.c_str(), *cmd.VarNameArgPosition, int(commandStmt->Args.size())));
            }
            varName = commandStmt->Args.at(*cmd.VarNameArgPosition);
        }
        return {varName, std::move(commandStmt), resultImpData};
    }

    throw NewParseError(peekToken, fmtSprintf("expected next token to be '%s' or auto-var command, got '%s' instead", VAR.c_str(), peekToken.Literal.c_str()));
}

bool Parser::peekTokenIsAutoVar() const
{
    if (peekToken.Type != IDENT) {
        return false;
    }
    return commandConfig.AutoVarCommands.count(peekToken.Literal) > 0;
}

static std::string getImplicitTextLabel(const std::string& scriptName, int i)
{
    return fmtSprintf("%s_Text_%d", scriptName.c_str(), i);
}

static std::string getImplicitMovementLabel(const std::string& scriptName, int i)
{
    return fmtSprintf("%s_Movement_%d", scriptName.c_str(), i);
}

std::unique_ptr<Program> Parser::ParseProgram()
{
    inlineTexts.clear();
    inlineTextsSet.clear();
    inlineMovements.clear();
    inlineMovementsSet.clear();
    textStatements.clear();
    auto program = std::make_unique<Program>();

    while (curToken.Type != EOF_TOKEN) {
        std::unique_ptr<Statement> statement = parseTopLevelStatement();
        if (statement != nullptr) {
            program->TopLevelStatements.push_back(std::move(statement));
        }
        nextToken();
    }

    // Build list of Texts from both inline and explicit texts.
    // Generate error if there are any name clashes.
    program->Texts.insert(program->Texts.end(), inlineTexts.begin(), inlineTexts.end());
    for (const TextStatement* textStmt : textStatements) {
        Text newText;
        newText.Value = textStmt->Value;
        newText.StringType = textStmt->StringType;
        newText.Name = textStmt->Name.Value;
        newText.IsGlobal = textStmt->Scope == GLOBAL;
        newText.Token = textStmt->Token;
        program->Texts.push_back(newText);
    }
    std::set<std::string> names;
    for (const Text& text : program->Texts) {
        if (names.count(text.Name) > 0) {
            throw NewParseError(text.Token, fmtSprintf("duplicate text label '%s'. Choose a unique label that won't clash with the auto-generated text labels", text.Name.c_str()));
        }
        names.insert(text.Name);
    }

    // Build list of Movements from both inline and explicit movements.
    // Generate error if there are any name clashes.
    for (std::unique_ptr<MovementStatement>& m : inlineMovements) {
        program->TopLevelStatements.push_back(std::move(m));
    }
    std::map<std::string, const MovementStatement*> movementNames;
    for (const std::unique_ptr<Statement>& stmt : program->TopLevelStatements) {
        // TODO: checking for token.MOVEMENT is a hack--it's just used to differentiate explicit vs. implicit movement statements
        // that exists as the program's top level statements.
        if (auto* movementStmt = dynamic_cast<const MovementStatement*>(stmt.get())) {
            std::string movementName = movementStmt->Name.Value;
            if (auto it = movementNames.find(movementName); it != movementNames.end()) {
                const MovementStatement* existingStmt = it->second;
                throw NewParseError(existingStmt->Token, fmtSprintf("duplicate movement label '%s'. Choose a unique label that won't clash with the auto-generated movement labels", movementName.c_str()));
            }
            movementNames[movementName] = movementStmt;
        }
    }

    program->Warnings = warnings;
    return program;
}

std::unique_ptr<Statement> Parser::parseTopLevelStatement()
{
    if (curToken.Type == SCRIPT) {
        auto [statement, resultImpData] = parseScriptStatement();
        addImplicitData(resultImpData);
        return std::move(statement);
    } else if (curToken.Type == RAW) {
        std::unique_ptr<RawStatement> statement = parseRawStatement();
        return statement;
    } else if (curToken.Type == TEXT) {
        std::unique_ptr<TextStatement> statement = parseTextStatement();
        return statement;
    } else if (curToken.Type == MOVEMENT) {
        std::unique_ptr<MovementStatement> statement = parseMovementStatement();
        return statement;
    } else if (curToken.Type == MART) {
        std::unique_ptr<MartStatement> statement = parseMartStatement();
        return statement;
    } else if (curToken.Type == MAPSCRIPTS) {
        auto [statement, resultImpData] = parseMapscriptsStatement();
        addImplicitData(resultImpData);
        return std::move(statement);
    } else if (curToken.Type == CONST) {
        parseConstant();
        return nullptr;
    }

    throw NewParseError(curToken, fmtSprintf("could not parse top-level statement for '%s'", curToken.Literal.c_str()));
}

void Parser::addImplicitData(const impData& implicitData)
{
    addImplicitTexts(implicitData.texts);
    addImplicitMovements(implicitData.movements);
}

void Parser::addImplicitTexts(const std::vector<impText>& texts)
{
    for (const impText& t : texts) {
        textKey key = {t.text.Literal, t.stringType};
        if (auto it = inlineTextsSet.find(key); it != inlineTextsSet.end()) {
            t.command->Args[t.argPos] = it->second;
        } else {
            std::string textLabel = getImplicitTextLabel(t.scriptName, inlineTextCounts[t.scriptName]);
            t.command->Args[t.argPos] = textLabel;
            inlineTextCounts[t.scriptName]++;
            inlineTextsSet[key] = textLabel;
            Text newText;
            newText.Name = textLabel;
            newText.Value = t.text.Literal;
            newText.Token = t.text;
            newText.StringType = t.stringType;
            newText.IsGlobal = false;
            inlineTexts.push_back(newText);
        }
    }
}

static std::string getMovementsKey(const std::vector<Token>& movements)
{
    std::string sb;
    for (const Token& m : movements) {
        sb += fmtSprintf("%s:", m.Literal.c_str());
    }
    return sb;
}

void Parser::addImplicitMovements(const std::vector<impMovement>& movements)
{
    for (const impMovement& m : movements) {
        std::string key = getMovementsKey(m.movements);
        if (auto it = inlineMovementsSet.find(key); it != inlineMovementsSet.end()) {
            m.command->Args[m.argPos] = it->second;
        } else {
            std::string label = getImplicitMovementLabel(m.scriptName, inlineMovementCounts[m.scriptName]);
            m.command->Args[m.argPos] = label;
            inlineMovementCounts[m.scriptName]++;
            inlineMovementsSet[key] = label;
            auto newMovementStatement = std::make_unique<MovementStatement>();
            newMovementStatement->Token = m.command->Token;
            newMovementStatement->Name.Value = label;
            newMovementStatement->MovementCommands = m.movements;
            newMovementStatement->Scope = LOCAL;
            inlineMovements.push_back(std::move(newMovementStatement));
        }
    }
}

Type Parser::parseScopeModifier(const Type& defaultScope)
{
    Type scope = defaultScope;
    if (!peekTokenIs(LPAREN)) {
        return scope;
    }
    nextToken();
    if (!peekTokenIs(GLOBAL) && !peekTokenIs(LOCAL)) {
        throw NewParseError(peekToken, fmtSprintf("scope modifier must be 'global' or 'local', but got '%s' instead", peekToken.Literal.c_str()));
    }
    nextToken();
    if (!peekTokenIs(RPAREN)) {
        throw NewParseError(curToken, fmtSprintf("missing ')' after scope modifier. Got '%s' instead", peekToken.Literal.c_str()));
    }
    scope = curToken.Type;
    nextToken();
    return scope;
}

std::tuple<std::unique_ptr<ScriptStatement>, impData> Parser::parseScriptStatement()
{
    auto statement = std::make_unique<ScriptStatement>();
    statement->Token = curToken;
    Type scope = parseScopeModifier(GLOBAL);
    statement->Scope = scope;
    if (std::optional<ParseError> err = expectPeek(IDENT)) {
        throw NewRangeParseError(curToken, peekToken, "missing name for script");
    }

    statement->Name.Token = curToken;
    statement->Name.Value = curToken.Literal;

    if (std::optional<ParseError> err = expectPeek(LBRACE)) {
        throw NewRangeParseError(statement->Token, peekToken, fmtSprintf("missing opening curly brace for script '%s'", statement->Name.Value.c_str()));
    }

    Token braceToken = curToken;
    nextToken();

    auto [blockStmt, resultImpData] = parseBlockStatement(statement->Name.Value, braceToken);
    statement->Body = std::move(blockStmt);
    return {std::move(statement), resultImpData};
}

std::tuple<std::unique_ptr<BlockStatement>, impData> Parser::parseBlockStatement(const std::string& scriptName, const Token& startToken)
{
    auto block = std::make_unique<BlockStatement>();
    block->Token = curToken;
    impData resultImpData;

    while (curToken.Type != RBRACE) {
        if (curToken.Type == EOF_TOKEN) {
            throw NewParseError(startToken, "missing closing curly brace for block statement");
        }

        auto [statements, stmtImpData] = parseStatement(scriptName);
        resultImpData.add(stmtImpData);

        for (std::unique_ptr<Statement>& statement : statements) {
            block->Statements.push_back(std::move(statement));
        }
        nextToken();
    }

    return {std::move(block), resultImpData};
}

std::tuple<std::shared_ptr<BlockStatement>, impData> Parser::parseSwitchBlockStatement(const std::string& scriptName, const Token& startToken)
{
    auto block = std::make_shared<BlockStatement>();
    block->Token = curToken;
    impData resultImpData;

    while (curToken.Type != RBRACE && curToken.Type != CASE && curToken.Type != DEFAULT) {
        if (curToken.Type == EOF_TOKEN) {
            throw NewRangeParseError(startToken, curToken, "missing end for switch case body");
        }

        auto [statements, stmtImpData] = parseStatement(scriptName);

        resultImpData.add(stmtImpData);
        for (std::unique_ptr<Statement>& statement : statements) {
            block->Statements.push_back(std::move(statement));
        }
        nextToken();
    }

    return {block, resultImpData};
}

std::tuple<std::vector<std::unique_ptr<Statement>>, impData> Parser::parseStatement(const std::string& scriptName)
{
    std::vector<std::unique_ptr<Statement>> statements;
    impData resultImpData;
    std::unique_ptr<Statement> statement;
    std::unique_ptr<CommandStatement> preambleStatement;
    if (curToken.Type == IDENT) {
        std::unique_ptr<LabelStatement> label = tryParseLabelStatement();
        if (label != nullptr) {
            statements.push_back(std::move(label));
        } else {
            std::tie(statement, resultImpData) = parseCommandStatement(scriptName);
            statements.push_back(std::move(statement));
        }
    } else if (curToken.Type == IF) {
        std::tie(statement, resultImpData) = parseIfStatement(scriptName);
        statements.push_back(std::move(statement));
    } else if (curToken.Type == WHILE) {
        std::tie(statement, resultImpData) = parseWhileStatement(scriptName);
        statements.push_back(std::move(statement));
    } else if (curToken.Type == DO) {
        std::tie(statement, resultImpData) = parseDoWhileStatement(scriptName);
        statements.push_back(std::move(statement));
    } else if (curToken.Type == BREAK) {
        statement = parseBreakStatement(scriptName);
        statements.push_back(std::move(statement));
    } else if (curToken.Type == CONTINUE) {
        statement = parseContinueStatement(scriptName);
        statements.push_back(std::move(statement));
    } else if (curToken.Type == SWITCH) {
        std::tie(statement, preambleStatement, resultImpData) = parseSwitchStatement(scriptName);
        if (preambleStatement != nullptr) {
            statements.push_back(std::move(preambleStatement));
        }
        statements.push_back(std::move(statement));
    } else if (curToken.Type == PORYSWITCH) {
        std::vector<std::unique_ptr<Statement>> stmts;
        std::tie(stmts, resultImpData) = parsePoryswitchStatement(scriptName);
        for (std::unique_ptr<Statement>& stmt : stmts) {
            statements.push_back(std::move(stmt));
        }
    } else {
        throw NewParseError(curToken, fmtSprintf("could not parse statement for '%s'", curToken.Literal.c_str()));
    }

    return {std::move(statements), resultImpData};
}

std::tuple<std::unique_ptr<CommandStatement>, impData> Parser::parseCommandStatement(const std::string& scriptName)
{
    auto command = std::make_unique<CommandStatement>();
    command->Token = curToken;
    command->Name.Token = curToken;
    command->Name.Value = curToken.Literal;

    impData resultImpData;

    if (peekTokenIs(LPAREN)) {
        nextToken();
        nextToken();
        std::vector<std::string> argParts;
        int numOpenParens = 0;
        while (!(curToken.Type == RPAREN && numOpenParens == 0)) {
            if (curToken.Type == EOF_TOKEN) {
                throw NewParseError(command->Token, fmtSprintf("missing closing parenthesis for command '%s'", command->Name.TokenLiteral().c_str()));
            }

            if (curToken.Type == COMMA) {
                std::string arg = stringsJoin(argParts, " ");
                command->Args.push_back(arg);
                argParts.clear();
            } else if (curToken.Type == LPAREN) {
                numOpenParens++;
                argParts.push_back(curToken.Literal);
            } else if (curToken.Type == RPAREN) {
                numOpenParens--;
                argParts.push_back(curToken.Literal);
            } else if (curToken.Type == FORMAT) {
                auto [strToken, strValue, strType] = parseFormatStringOperator();
                strToken.Literal = formatTextTerminator(strValue, strType);
                impText newImpText;
                newImpText.command = command.get();
                newImpText.argPos = int(command->Args.size());
                newImpText.text = strToken;
                newImpText.stringType = strType;
                newImpText.scriptName = scriptName;
                resultImpData.texts.push_back(newImpText);
                argParts.push_back("");
            } else if (IsStringLikeToken(curToken.Type)) {
                std::string literal = applyTextReplacements(curToken.Literal);
                validateTextLineWidth(curToken);
                Token strToken = curToken;
                strToken.Literal = formatTextTerminator(literal, "");
                impText newImpText;
                newImpText.command = command.get();
                newImpText.argPos = int(command->Args.size());
                newImpText.text = strToken;
                newImpText.scriptName = scriptName;
                resultImpData.texts.push_back(newImpText);
                argParts.push_back("");
            } else if (curToken.Type == STRINGTYPE) {
                std::string stringType = curToken.Literal;
                nextToken();
                if (!IsStringLikeToken(curToken.Type)) {
                    throw NewParseError(curToken, fmtSprintf("expected a string literal after string type '%s'. Got '%s' instead", stringType.c_str(), curToken.Literal.c_str()));
                }
                std::string literal = applyTextReplacements(curToken.Literal);
                validateTextLineWidth(curToken);
                Token strToken = curToken;
                strToken.Literal = formatTextTerminator(literal, stringType);
                impText newImpText;
                newImpText.command = command.get();
                newImpText.argPos = int(command->Args.size());
                newImpText.text = strToken;
                newImpText.stringType = stringType;
                newImpText.scriptName = scriptName;
                resultImpData.texts.push_back(newImpText);
                argParts.push_back("");
            } else if (curToken.Type == MOVES) {
                std::vector<Token> movements = parseMovesOperator();
                impMovement newImpMovement;
                newImpMovement.command = command.get();
                newImpMovement.argPos = int(command->Args.size());
                newImpMovement.movements = movements;
                newImpMovement.scriptName = scriptName;
                resultImpData.movements.push_back(newImpMovement);
                argParts.push_back("");
            } else {
                argParts.push_back(tryReplaceWithConstant(curToken.Literal));
            }

            nextToken();
        }

        if (!argParts.empty()) {
            std::string arg = stringsJoin(argParts, " ");
            command->Args.push_back(arg);
        }
    }

    return {std::move(command), resultImpData};
}

std::unique_ptr<LabelStatement> Parser::tryParseLabelStatement()
{
    // From a parsing perspective, label statements are similar
    // to command statements because they can either be simple identifiers
    // or include scope syntax, which involves parentheses.
    if (peekTokenIs(COLON)) {
        auto label = std::make_unique<LabelStatement>();
        label->Token = curToken;
        label->Name.Token = curToken;
        label->Name.Value = curToken.Literal;
        label->IsGlobal = false;
        nextToken();
        return label;
    } else if (peekTokenIs(LPAREN) && (peek2TokenIs(GLOBAL) || peek2TokenIs(LOCAL)) && peek3TokenIs(RPAREN) && peek4TokenIs(COLON)) {
        auto label = std::make_unique<LabelStatement>();
        label->Token = curToken;
        label->Name.Token = curToken;
        label->Name.Value = curToken.Literal;
        label->IsGlobal = peek2TokenIs(GLOBAL);
        nextToken();
        nextToken();
        nextToken();
        nextToken();
        return label;
    }

    return nullptr;
}

std::unique_ptr<RawStatement> Parser::parseRawStatement()
{
    auto statement = std::make_unique<RawStatement>();
    statement->Token = curToken;

    if (std::optional<ParseError> err = expectPeek(RAWSTRING)) {
        throw NewRangeParseError(curToken, peekToken, "raw statement must begin with a backtick character '`'");
    }

    statement->Value = curToken.Literal;
    return statement;
}

std::unique_ptr<TextStatement> Parser::parseTextStatement()
{
    auto statement = std::make_unique<TextStatement>();
    statement->Token = curToken;
    Type scope = parseScopeModifier(GLOBAL);
    statement->Scope = scope;
    if (std::optional<ParseError> err = expectPeek(IDENT)) {
        throw NewRangeParseError(statement->Token, peekToken, "missing name for text statement");
    }

    statement->Name.Token = curToken;
    statement->Name.Value = curToken.Literal;

    if (std::optional<ParseError> err = expectPeek(LBRACE)) {
        throw NewRangeParseError(statement->Token, peekToken, fmtSprintf("missing opening curly brace for text '%s'", statement->Name.Value.c_str()));
    }
    nextToken();

    std::string strValue;
    std::string strType;
    if (curToken.Type == PORYSWITCH) {
        std::tie(strValue, strType) = parsePoryswitchTextStatement();
    } else {
        std::tie(strValue, strType) = parseTextValue();
    }

    statement->Value = strValue;
    statement->StringType = strType;
    textStatements.push_back(statement.get());
    if (std::optional<ParseError> err = expectPeek(RBRACE)) {
        throw NewParseError(peekToken, fmtSprintf("expected closing curly brace for text. Got '%s' instead", peekToken.Literal.c_str()));
    }
    return statement;
}

std::tuple<std::string, std::string> Parser::parseTextValue()
{
    if (curToken.Type == FORMAT) {
        std::string strValue;
        std::string stringType;
        std::tie(std::ignore, strValue, stringType) = parseFormatStringOperator();
        return {formatTextTerminator(strValue, stringType), stringType};
    } else if (IsStringLikeToken(curToken.Type)) {
        std::string literal = applyTextReplacements(curToken.Literal);
        validateTextLineWidth(curToken);
        return {formatTextTerminator(literal, ""), ""};
    } else if (curToken.Type == STRINGTYPE) {
        std::string stringType = curToken.Literal;
        nextToken();
        if (!IsStringLikeToken(curToken.Type)) {
            throw NewParseError(curToken, fmtSprintf("expected a string literal after string type '%s'. Got '%s' instead", stringType.c_str(), curToken.Literal.c_str()));
        }
        std::string literal = applyTextReplacements(curToken.Literal);
        validateTextLineWidth(curToken);
        return {formatTextTerminator(literal, stringType), stringType};
    } else {
        throw NewParseError(curToken, fmtSprintf("body of text statement must be a string or formatted string. Got '%s' instead", curToken.Literal.c_str()));
    }
}

std::tuple<std::string, std::string> Parser::parsePoryswitchHeader()
{
    if (compileSwitches.empty() && enableEnvironmentErrors) {
        throw NewParseError(curToken, "poryswitch used, but no compile switches were specified with the '-s' option");
    }
    if (std::optional<ParseError> err = expectPeek(LPAREN)) {
        throw NewParseError(peekToken, fmtSprintf("expected opening parenthesis for poryswitch value. Got '%s' instead", peekToken.Literal.c_str()));
    }
    if (std::optional<ParseError> err = expectPeek(IDENT)) {
        throw NewParseError(peekToken, fmtSprintf("expected poryswitch identifier value. Got '%s' instead", peekToken.Literal.c_str()));
    }
    std::string switchCase = curToken.Literal;
    std::string switchValue;
    if (auto it = compileSwitches.find(switchCase); it != compileSwitches.end()) {
        switchValue = it->second;
    } else if (enableEnvironmentErrors) {
        throw NewParseError(curToken, fmtSprintf("no poryswitch for '%s' was specified with the '-s' option", switchCase.c_str()));
    }

    if (std::optional<ParseError> err = expectPeek(RPAREN)) {
        throw NewParseError(peekToken, fmtSprintf("expected closing parenthesis for poryswitch value. Got '%s' instead", peekToken.Literal.c_str()));
    }
    if (std::optional<ParseError> err = expectPeek(LBRACE)) {
        throw NewParseError(peekToken, fmtSprintf("expected opening curly brace for poryswitch statement. Got '%s' instead", peekToken.Literal.c_str()));
    }
    nextToken();
    return {switchCase, switchValue};
}

std::tuple<std::map<std::string, std::string>, std::map<std::string, std::string>> Parser::parsePoryswitchTextCases()
{
    std::map<std::string, std::string> textCases;
    std::map<std::string, std::string> textStringTypeCases;
    Token startToken = curToken;
    while (curToken.Type != RBRACE) {
        if (curToken.Type == EOF_TOKEN) {
            throw NewParseError(startToken, "missing closing curly brace for poryswitch statement");
        }
        if (curToken.Type != IDENT && curToken.Type != INT) {
            throw NewParseError(curToken, fmtSprintf("invalid poryswitch case '%s'. Expected a simple identifier", curToken.Literal.c_str()));
        }
        std::string caseValue = curToken.Literal;
        nextToken();
        if (curToken.Type == COLON || curToken.Type == LBRACE) {
            bool usedBrace = curToken.Type == LBRACE;
            nextToken();
            auto [strValue, strType] = parseTextValue();
            textCases[caseValue] = strValue;
            textStringTypeCases[caseValue] = strType;
            nextToken();
            if (usedBrace) {
                if (curToken.Type != RBRACE) {
                    throw NewParseError(startToken, fmtSprintf("missing closing curly brace for poryswitch case '%s'", caseValue.c_str()));
                }
                nextToken();
            }
        } else {
            throw NewParseError(curToken, fmtSprintf("invalid token '%s' after poryswitch case '%s'. Expected ':' or '{'", curToken.Literal.c_str(), caseValue.c_str()));
        }
    }
    return {textCases, textStringTypeCases};
}

std::tuple<std::string, std::string> Parser::parsePoryswitchTextStatement()
{
    Token startToken = curToken;
    auto [switchCase, switchValue] = parsePoryswitchHeader();
    auto [cases, strTypeCases] = parsePoryswitchTextCases();
    std::string strTypeValue;
    std::string strValue;
    auto it = cases.find(switchValue);
    if (it == cases.end()) {
        it = cases.find("_");
        if (it == cases.end() && enableEnvironmentErrors) {
            throw NewParseError(startToken, fmtSprintf("no poryswitch case found for '%s=%s', which was specified with the '-s' option", switchCase.c_str(), switchValue.c_str()));
        }
    }
    if (it != cases.end()) {
        strValue = it->second;
        // Go looks up switchValue here, which has no string type when the '_' case was used.
        strTypeValue = strTypeCases[it->first];
    }
    return {strValue, strTypeValue};
}

std::unique_ptr<MovementStatement> Parser::parseMovementStatement()
{
    auto statement = std::make_unique<MovementStatement>();
    statement->Token = curToken;
    Type scope = parseScopeModifier(LOCAL);
    statement->Scope = scope;
    if (std::optional<ParseError> err = expectPeek(IDENT)) {
        throw NewRangeParseError(statement->Token, peekToken, "missing name for movement statement");
    }

    statement->Name.Token = curToken;
    statement->Name.Value = curToken.Literal;

    if (std::optional<ParseError> err = expectPeek(LBRACE)) {
        throw NewRangeParseError(statement->Token, peekToken, fmtSprintf("missing opening curly brace for movement '%s'", statement->Name.Value.c_str()));
    }
    nextToken();
    statement->MovementCommands = parseMovementValue(this, true, RBRACE);

    return statement;
}

static std::vector<Token> parseMovementValue(Parser* p, bool allowMultiple, const Type& closingToken)
{
    std::vector<Token> movementCommands;
    while (p->curToken.Type != closingToken) {
        if (p->curToken.Type == PORYSWITCH) {
            std::vector<Token> poryswitchCommands = p->parsePoryswitchListStatement([&](Parser* p, bool allowMultiple) {
                // Go always passes closingToken, so a braced case inside moves() never finds its end.
                return parseMovementValue(p, allowMultiple, allowMultiple ? RBRACE : closingToken);
            });
            movementCommands.insert(movementCommands.end(), poryswitchCommands.begin(), poryswitchCommands.end());
        } else if (p->curToken.Type == IDENT) {
            Token moveCommand = p->curToken;
            p->nextToken();
            if (p->curToken.Type == MUL) {
                p->nextToken();
                if (p->curToken.Type != INT) {
                    throw NewParseError(p->curToken, fmtSprintf("expected multiplier number for movement command, but got '%s' instead", p->curToken.Literal.c_str()));
                }
                auto [num, err] = strconvParseInt(p->curToken.Literal);
                if (!err.empty()) {
                    throw NewParseError(p->curToken, fmtSprintf("invalid movement multiplier integer '%s': %s", p->curToken.Literal.c_str(), err.c_str()));
                }
                if (num <= 0) {
                    throw NewParseError(p->curToken, fmtSprintf("movement multiplier must be a positive integer, but got '%s' instead", p->curToken.Literal.c_str()));
                }
                if (num > 9999) {
                    throw NewParseError(p->curToken, fmtSprintf("movement multiplier '%s' is too large. Maximum is 9999", p->curToken.Literal.c_str()));
                }
                int64_t i = 0;
                for (i = 0; i < num; i++) {
                    movementCommands.push_back(moveCommand);
                }

                p->nextToken();
            } else {
                movementCommands.push_back(moveCommand);
            }
        } else if (p->curToken.Type == COMMA) {
            // just ignore commas, since that will probably be a common occurence
            p->nextToken();
        } else {
            throw NewParseError(p->curToken, fmtSprintf("expected movement command, but got '%s' instead", p->curToken.Literal.c_str()));
        }
        if (!allowMultiple) {
            break;
        }
    }
    return movementCommands;
}

std::vector<Token> Parser::parsePoryswitchListStatement(const poryswitchListValueParser& parseFunc)
{
    Token startToken = curToken;
    auto [switchCase, switchValue] = parsePoryswitchHeader();
    std::map<std::string, std::vector<Token>> cases = parsePoryswitchListCases(parseFunc);
    std::vector<Token> listItems;
    auto it = cases.find(switchValue);
    if (it == cases.end()) {
        it = cases.find("_");
        if (it == cases.end() && enableEnvironmentErrors) {
            throw NewParseError(startToken, fmtSprintf("no poryswitch case found for '%s=%s', which was specified with the '-s' option", switchCase.c_str(), switchValue.c_str()));
        }
    }
    if (it != cases.end()) {
        listItems = it->second;
    }
    nextToken();
    return listItems;
}

std::map<std::string, std::vector<Token>> Parser::parsePoryswitchListCases(const poryswitchListValueParser& parseFunc)
{
    std::map<std::string, std::vector<Token>> listCases;
    Token startToken = curToken;
    while (curToken.Type != RBRACE) {
        if (curToken.Type == EOF_TOKEN) {
            throw NewParseError(startToken, "missing closing curly braces for poryswitch statement");
        }
        if (curToken.Type != IDENT && curToken.Type != INT) {
            throw NewParseError(curToken, fmtSprintf("invalid poryswitch case '%s'. Expected a simple identifier", curToken.Literal.c_str()));
        }
        std::string caseValue = curToken.Literal;
        nextToken();
        if (curToken.Type == COLON || curToken.Type == LBRACE) {
            bool usedBrace = curToken.Type == LBRACE;
            nextToken();
            std::vector<Token> listItems = parseFunc(this, usedBrace);
            listCases[caseValue] = listItems;
            if (usedBrace) {
                if (curToken.Type != RBRACE) {
                    throw NewParseError(curToken, fmtSprintf("missing closing curly brace for poryswitch case '%s'", caseValue.c_str()));
                }
                nextToken();
            }
        } else {
            throw NewParseError(curToken, fmtSprintf("invalid token '%s' after poryswitch case '%s'. Expected ':' or '{'", curToken.Literal.c_str(), caseValue.c_str()));
        }
    }
    return listCases;
}

std::unique_ptr<MartStatement> Parser::parseMartStatement()
{
    auto statement = std::make_unique<MartStatement>();
    statement->Token = curToken;
    Type scope = parseScopeModifier(LOCAL);
    statement->Scope = scope;
    if (std::optional<ParseError> err = expectPeek(IDENT)) {
        throw NewRangeParseError(statement->Token, peekToken, "missing name for mart statement");
    }

    statement->Name.Token = curToken;
    statement->Name.Value = curToken.Literal;

    if (std::optional<ParseError> err = expectPeek(LBRACE)) {
        throw NewRangeParseError(statement->Token, peekToken, fmtSprintf("missing opening curly brace for mart '%s'", statement->Name.Value.c_str()));
    }
    nextToken();
    statement->TokenItems = parseMartValue(this, true);
    for (const Token& t : statement->TokenItems) {
        statement->Items.push_back(tryReplaceWithConstant(t.Literal));
    }

    return statement;
}

static std::vector<Token> parseMartValue(Parser* p, bool allowMultiple)
{
    std::vector<Token> martCommands;
    while (p->curToken.Type != RBRACE) {
        if (p->curToken.Type == PORYSWITCH) {
            std::vector<Token> poryswitchCommands = p->parsePoryswitchListStatement(parseMartValue);
            martCommands.insert(martCommands.end(), poryswitchCommands.begin(), poryswitchCommands.end());
        } else if (p->curToken.Type == IDENT) {
            martCommands.push_back(p->curToken);
            p->nextToken();
        } else {
            throw NewParseError(p->curToken, fmtSprintf("expected mart item, but got '%s' instead", p->curToken.Literal.c_str()));
        }
        if (!allowMultiple) {
            break;
        }
    }
    return martCommands;
}

std::tuple<std::unique_ptr<MapScriptsStatement>, impData> Parser::parseMapscriptsStatement()
{
    Type scope = parseScopeModifier(GLOBAL);
    Token mapscriptsToken = curToken;
    if (std::optional<ParseError> err = expectPeek(IDENT)) {
        throw NewRangeParseError(curToken, peekToken, "missing name for mapscripts statement");
    }

    auto statement = std::make_unique<MapScriptsStatement>();
    statement->Token = curToken;
    statement->Name.Token = curToken;
    statement->Name.Value = curToken.Literal;
    statement->Scope = scope;
    impData resultImpData;

    if (std::optional<ParseError> err = expectPeek(LBRACE)) {
        throw NewRangeParseError(mapscriptsToken, peekToken, fmtSprintf("missing opening curly brace for mapscripts '%s'", statement->Name.Value.c_str()));
    }
    nextToken();

    while (curToken.Type != RBRACE) {
        if (curToken.Type != IDENT) {
            throw NewParseError(curToken, fmtSprintf("expected map script type, but got '%s' instead", curToken.Literal.c_str()));
        }
        Token mapScriptTypeToken = curToken;
        nextToken();
        if (curToken.Type == COLON) {
            if (std::optional<ParseError> err = expectPeek(IDENT)) {
                throw NewParseError(peekToken, fmtSprintf("expected map script label after ':', but got '%s' instead", peekToken.Literal.c_str()));
            }
            MapScript newMapScript;
            newMapScript.Type = mapScriptTypeToken;
            newMapScript.Name = curToken.Literal;
            newMapScript.Script = nullptr;
            statement->MapScripts.push_back(std::move(newMapScript));
            nextToken();
        } else if (curToken.Type == LBRACE) {
            Token braceToken = curToken;
            nextToken();
            std::string scriptName = fmtSprintf("%s_%s", statement->Name.Value.c_str(), mapScriptTypeToken.Literal.c_str());
            auto [blockStmt, stmtImpData] = parseBlockStatement(scriptName, braceToken);
            resultImpData.add(stmtImpData);
            MapScript newMapScript;
            newMapScript.Type = mapScriptTypeToken;
            newMapScript.Name = scriptName;
            newMapScript.Script = std::make_unique<ScriptStatement>();
            newMapScript.Script->Name.Value = scriptName;
            newMapScript.Script->Body = std::move(blockStmt);
            newMapScript.Script->Scope = LOCAL;
            statement->MapScripts.push_back(std::move(newMapScript));
            nextToken();
        } else if (curToken.Type == LBRACKET) {
            std::vector<TableMapScriptEntry> tableEntries;
            nextToken();
            int i = 0;
            while (curToken.Type != RBRACKET) {
                std::string sb;
                Token startToken = curToken;
                while (curToken.Type != COMMA) {
                    if (!sb.empty()) {
                        sb += ' ';
                    }
                    sb += tryReplaceWithConstant(curToken.Literal);
                    nextToken();
                    if (curToken.Type == EOF_TOKEN) {
                        throw NewParseError(startToken, "missing ',' to specify map script table entry comparison value");
                    }
                }
                std::string conditionValue = sb;
                if (conditionValue.empty()) {
                    throw NewParseError(startToken, "expected condition for map script table entry, but it was empty");
                }
                nextToken();
                Token endToken = curToken;
                sb.clear();
                while (curToken.Type != COLON && curToken.Type != LBRACE) {
                    if (!sb.empty()) {
                        sb += ' ';
                    }
                    sb += tryReplaceWithConstant(curToken.Literal);
                    nextToken();
                    if (curToken.Type == EOF_TOKEN) {
                        throw NewRangeParseError(startToken, endToken, "missing ':' or '{' to specify map script table entry");
                    }
                }
                std::string comparisonValue = sb;
                if (comparisonValue.empty()) {
                    throw NewRangeParseError(startToken, curToken, "expected comparison value for map script table entry, but it was empty");
                }

                Token conditionToken = startToken;
                conditionToken.Literal = conditionValue;
                if (curToken.Type == COLON) {
                    if (std::optional<ParseError> err = expectPeek(IDENT)) {
                        throw NewParseError(peekToken, fmtSprintf("expected map script label after ':', but got '%s' instead", peekToken.Literal.c_str()));
                    }
                    TableMapScriptEntry newTableMapScriptEntry;
                    newTableMapScriptEntry.Condition = conditionToken;
                    newTableMapScriptEntry.Comparison = comparisonValue;
                    newTableMapScriptEntry.Name = curToken.Literal;
                    newTableMapScriptEntry.Script = nullptr;
                    tableEntries.push_back(std::move(newTableMapScriptEntry));
                    nextToken();
                } else if (curToken.Type == LBRACE) {
                    Token braceToken = curToken;
                    nextToken();
                    std::string scriptName = fmtSprintf("%s_%s_%d", statement->Name.Value.c_str(), mapScriptTypeToken.Literal.c_str(), i);
                    auto [blockStmt, stmtImpData] = parseBlockStatement(scriptName, braceToken);
                    resultImpData.add(stmtImpData);
                    TableMapScriptEntry newTableMapScriptEntry;
                    newTableMapScriptEntry.Condition = conditionToken;
                    newTableMapScriptEntry.Comparison = comparisonValue;
                    newTableMapScriptEntry.Name = scriptName;
                    newTableMapScriptEntry.Script = std::make_unique<ScriptStatement>();
                    newTableMapScriptEntry.Script->Name.Value = scriptName;
                    newTableMapScriptEntry.Script->Body = std::move(blockStmt);
                    newTableMapScriptEntry.Script->Scope = LOCAL;
                    tableEntries.push_back(std::move(newTableMapScriptEntry));
                    nextToken();
                }
                i++;
            }
            TableMapScript newTableMapScript;
            newTableMapScript.Type = mapScriptTypeToken;
            newTableMapScript.Name = fmtSprintf("%s_%s", statement->Name.Value.c_str(), mapScriptTypeToken.Literal.c_str());
            newTableMapScript.Entries = std::move(tableEntries);
            statement->TableMapScripts.push_back(std::move(newTableMapScript));
            nextToken();
        } else {
            throw NewParseError(curToken, fmtSprintf("expected ':', '[', or '{' after map script type '%s', but got '%s' instead", mapScriptTypeToken.Literal.c_str(), curToken.Literal.c_str()));
        }
    }

    return {std::move(statement), resultImpData};
}
std::vector<Token> Parser::parseMovesOperator()
{
    if (std::optional<ParseError> err = expectPeek(LPAREN)) {
        throw NewParseError(curToken, "moves operator must begin with an open parenthesis '('");
    }

    nextToken();
    std::vector<Token> moveTokens = parseMovementValue(this, true, RPAREN);

    return moveTokens;
}

static const std::string formatParamFontId = "fontId";
static const std::string formatParamMaxLineLength = "maxLineLength";
static const std::string formatParamNumLines = "numLines";
static const std::string formatParamCursorOverlapWidth = "cursorOverlapWidth";

static const std::set<std::string> namedParameters = {
    formatParamFontId,
    formatParamMaxLineLength,
    formatParamNumLines,
    formatParamCursorOverlapWidth,
};

std::tuple<Token, std::string, std::string> Parser::parseFormatStringOperator()
{
    // Go leaves this empty until a font id is given, so an unknown default font is reported at line 0.
    Token fontIdToken = curToken;
    if (std::optional<ParseError> err = expectPeek(LPAREN)) {
        throw NewRangeParseError(curToken, peekToken, "format operator must begin with an open parenthesis '('");
    }
    std::string stringType = "";
    if (peekTokenIs(STRINGTYPE)) {
        nextToken();
        stringType = curToken.Literal;
    }
    if (peekToken.Type == AUTOSTRING) {
        throw NewParseError(peekToken, "auto strings cannot be used with format()");
    }
    if (std::optional<ParseError> err = expectPeek(STRING)) {
        throw NewParseError(peekToken, fmtSprintf("invalid format() argument '%s'. Expected a string literal", peekToken.Literal.c_str()));
    }
    Token textToken = curToken;
    textToken.Literal = applyTextReplacements(textToken.Literal);
    std::string fontID;
    if (!fonts.has_value()) {
        auto [fc, err] = LoadFontConfig(fontConfigFilepath);
        if (!err.empty() && enableEnvironmentErrors) {
            std::cerr << fmtSprintf("PORYSCRIPT WARNING: Failed to load fonts JSON config file. Text auto-formatting will not work. Please specify a valid font config filepath with -fc option. '%s'\n", err.c_str());
        }
        fonts = fc;
    }
    if (fontID.empty()) {
        if (!defaultFontID.empty()) {
            fontID = defaultFontID;
        } else {
            fontID = fonts->DefaultFontID;
        }
    }

    int maxLineLength = this->maxLineLength;
    int numLines = -1;
    int cursorOverlapWidth = -1;
    std::set<std::string> specifiedParams;

    if (peekTokenIs(COMMA)) {
        nextToken();
        // format()'s api is a mess... In the name of backwards compatibility, it supports specifying the font and/or max line length as
        // unnamed parameters in either order. After those, a collection of named parameters are supported.
        bool expectingNamedParam = true;
        bool hadParam = false;
        if (peekTokenIs(INT) || peekTokenIs(STRING)) {
            // Handle the font id and max line length unnamed parameters.
            hadParam = true;
            if (peekTokenIs(STRING)) {
                nextToken();
                fontID = curToken.Literal;
                fontIdToken = curToken;
                specifiedParams.insert(formatParamFontId);
                if (peekTokenIs(COMMA) && !peek2TokenIs(IDENT)) {
                    nextToken();
                    if (std::optional<ParseError> err = expectPeek(INT)) {
                        throw NewParseError(peekToken, fmtSprintf("invalid format() maxLineLength '%s'. Expected integer", peekToken.Literal.c_str()));
                    }
                    int64_t num = 0;
                    std::tie(num, std::ignore) = strconvParseInt(curToken.Literal);
                    maxLineLength = int(num);
                    // Go doesn't record the second unnamed parameter, so it misses a duplicate.
                    specifiedParams.insert(formatParamMaxLineLength);
                }
            } else {
                nextToken();
                int64_t num = 0;
                std::tie(num, std::ignore) = strconvParseInt(curToken.Literal);
                maxLineLength = int(num);
                specifiedParams.insert(formatParamMaxLineLength);
                if (peekTokenIs(COMMA) && !peek2TokenIs(IDENT)) {
                    nextToken();
                    if (std::optional<ParseError> err = expectPeek(STRING)) {
                        throw NewParseError(peekToken, fmtSprintf("invalid format() fontId '%s'. Expected string", peekToken.Literal.c_str()));
                    }
                    fontID = curToken.Literal;
                    fontIdToken = curToken;
                    // Go doesn't record the second unnamed parameter, so it misses a duplicate.
                    specifiedParams.insert(formatParamFontId);
                }
            }
            expectingNamedParam = peekTokenIs(COMMA);
            if (expectingNamedParam) {
                nextToken();
            }
        }

        if (expectingNamedParam) {
            // Now, handle named parameters
            while (peekTokenIs(IDENT)) {
                hadParam = true;
                nextToken();
                if (namedParameters.count(curToken.Literal) == 0) {
                    throw NewParseError(curToken, fmtSprintf("invalid format() named parameter '%s'", curToken.Literal.c_str()));
                }
                Token paramToken = curToken;
                std::string paramName = curToken.Literal;
                if (std::optional<ParseError> err = expectPeek(ASSIGN)) {
                    throw NewParseError(peekToken, fmtSprintf("missing '=' after format() named parameter '%s'", paramName.c_str()));
                }
                if (specifiedParams.count(paramName) > 0) {
                    throw NewParseError(paramToken, fmtSprintf("duplicate parameter '%s'", paramName.c_str()));
                }

                specifiedParams.insert(paramName);
                if (paramName == formatParamFontId) {
                    if (std::optional<ParseError> err = expectPeek(STRING)) {
                        throw NewParseError(peekToken, fmtSprintf("invalid %s '%s'. Expected string", formatParamFontId.c_str(), peekToken.Literal.c_str()));
                    }
                    fontID = curToken.Literal;
                    fontIdToken = curToken;
                } else if (paramName == formatParamMaxLineLength) {
                    if (std::optional<ParseError> err = expectPeek(INT)) {
                        throw NewParseError(peekToken, fmtSprintf("invalid %s '%s'. Expected integer", formatParamMaxLineLength.c_str(), peekToken.Literal.c_str()));
                    }
                    int64_t num = 0;
                    std::tie(num, std::ignore) = strconvParseInt(curToken.Literal);
                    maxLineLength = int(num);
                } else if (paramName == formatParamNumLines) {
                    if (std::optional<ParseError> err = expectPeek(INT)) {
                        throw NewParseError(peekToken, fmtSprintf("invalid %s '%s'. Expected integer", formatParamNumLines.c_str(), peekToken.Literal.c_str()));
                    }
                    int64_t num = 0;
                    std::tie(num, std::ignore) = strconvParseInt(curToken.Literal);
                    numLines = int(num);
                } else if (paramName == formatParamCursorOverlapWidth) {
                    if (std::optional<ParseError> err = expectPeek(INT)) {
                        throw NewParseError(peekToken, fmtSprintf("invalid %s '%s'. Expected integer", formatParamCursorOverlapWidth.c_str(), peekToken.Literal.c_str()));
                    }
                    int64_t num = 0;
                    std::tie(num, std::ignore) = strconvParseInt(curToken.Literal);
                    cursorOverlapWidth = int(num);
                }

                if (peekTokenIs(COMMA)) {
                    nextToken();
                    if (!(peekTokenIs(IDENT) || peekTokenIs(RPAREN))) {
                        throw NewParseError(peekToken, fmtSprintf("invalid parameter '%s'. Expected named parameter", peekToken.Literal.c_str()));
                    }
                }
            }
        }

        if (!hadParam) {
            throw NewParseError(peekToken, fmtSprintf("invalid format() parameter '%s'", peekToken.Literal.c_str()));
        }
    }
    if (std::optional<ParseError> err = expectPeek(RPAREN)) {
        throw NewParseError(peekToken, "missing closing parenthesis ')' for format()");
    }

    // Read default values from font config, if they weren't explicitly specified.
    Fonts font;
    if (auto it = fonts->Fonts.find(fontID); it != fonts->Fonts.end()) {
        font = it->second;
    }
    if (maxLineLength <= 0) {
        maxLineLength = font.MaxLineLength;
    }
    if (numLines <= 0) {
        numLines = font.NumLines;
        if (numLines <= 0) {
            if (enableEnvironmentErrors) {
                std::cerr << fmtSprintf("PORYSCRIPT WARNING: Font id '%s' has no 'numLines' in the font config file '%s'. Update the font config to include a 'numLines' value for that font. Defaulting to numLines=2 for now.\n", fontID.c_str(), fontConfigFilepath.c_str());
            }
            numLines = 2;
        }
    }
    if (cursorOverlapWidth <= 0) {
        cursorOverlapWidth = font.CursorOverlapWidth;
    }

    auto [formatted, err] = fonts->FormatText(textToken.Literal, maxLineLength, cursorOverlapWidth, fontID, numLines);
    if (!err.empty() && enableEnvironmentErrors) {
        throw NewParseError(fontIdToken, err);
    }
    return {textToken, formatted, stringType};
}

std::tuple<std::unique_ptr<IfStatement>, impData> Parser::parseIfStatement(const std::string& scriptName)
{
    auto statement = std::make_unique<IfStatement>();
    statement->Token = curToken;
    impData resultImpData;

    // First if statement condition
    auto [consequence, stmtImpData] = parseConditionExpression(scriptName, true);
    resultImpData.add(stmtImpData);
    statement->Consequence = std::move(consequence);

    // Possibly-many elif conditions
    while (peekToken.Type == ELSEIF) {
        nextToken();
        auto [consequence, stmtImpData] = parseConditionExpression(scriptName, true);
        resultImpData.add(stmtImpData);
        statement->ElifConsequences.push_back(std::move(consequence));
    }

    // Trailing else block
    if (peekToken.Type == ELSE) {
        nextToken();
        if (std::optional<ParseError> err = expectPeek(LBRACE)) {
            throw NewRangeParseError(curToken, peekToken, "missing opening curly brace of else statement");
        }
        Token braceToken = curToken;
        nextToken();
        auto [blockStmt, stmtImpData] = parseBlockStatement(scriptName, braceToken);
        resultImpData.add(stmtImpData);
        statement->ElseConsequence = std::move(blockStmt);
    }

    return {std::move(statement), resultImpData};
}

std::tuple<std::unique_ptr<WhileStatement>, impData> Parser::parseWhileStatement(const std::string& scriptName)
{
    auto statement = std::make_unique<WhileStatement>();
    statement->Token = curToken;
    impData resultImpData;
    pushBreakStack(statement.get());
    pushContinueStack(statement.get());

    // while statement condition
    auto [consequence, stmtImpData] = parseConditionExpression(scriptName, false);
    resultImpData.add(stmtImpData);
    popBreakStack();
    popContinueStack();
    statement->Consequence = std::move(consequence);

    return {std::move(statement), resultImpData};
}

std::tuple<std::unique_ptr<DoWhileStatement>, impData> Parser::parseDoWhileStatement(const std::string& scriptName)
{
    auto statement = std::make_unique<DoWhileStatement>();
    statement->Token = curToken;
    impData resultImpData;

    pushBreakStack(statement.get());
    pushContinueStack(statement.get());
    auto expression = std::make_unique<ConditionExpression>();

    if (std::optional<ParseError> err = expectPeek(LBRACE)) {
        throw NewRangeParseError(curToken, peekToken, "missing opening curly brace of do...while statement");
    }
    Token braceToken = curToken;
    nextToken();
    auto [blockStmt, stmtImpData] = parseBlockStatement(scriptName, braceToken);
    resultImpData.add(stmtImpData);
    expression->Body = std::move(blockStmt);
    popBreakStack();
    popContinueStack();

    if (std::optional<ParseError> err = expectPeek(WHILE)) {
        throw NewRangeParseError(curToken, peekToken, "missing 'while' after body of do...while statement");
    }
    if (std::optional<ParseError> err = expectPeek(LPAREN)) {
        throw NewRangeParseError(curToken, peekToken, "missing '(' to start condition for do...while statement");
    }

    auto [boolExpression, expressionImpData] = parseBooleanExpression(false, false, scriptName);
    // Go accepts any token here.
    if (curToken.Type != RPAREN) {
        throw NewParseError(curToken, fmtSprintf("expected ')', '&&', or '||' after boolean expression, but got '%s' instead", curToken.Literal.c_str()));
    }
    resultImpData.add(expressionImpData);
    expression->Expression = std::move(boolExpression);
    statement->Consequence = std::move(expression);
    return {std::move(statement), resultImpData};
}

std::unique_ptr<BreakStatement> Parser::parseBreakStatement(const std::string& scriptName)
{
    auto statement = std::make_unique<BreakStatement>();
    statement->Token = curToken;

    if (peekBreakStack() == nullptr) {
        throw NewParseError(curToken, "'break' statement outside of any break-able scope");
    }
    statement->ScopeStatment = peekBreakStack();

    return statement;
}

std::unique_ptr<ContinueStatement> Parser::parseContinueStatement(const std::string& scriptName)
{
    auto statement = std::make_unique<ContinueStatement>();
    statement->Token = curToken;

    if (peekContinueStack() == nullptr) {
        throw NewParseError(curToken, "'continue' statement outside of any continue-able scope");
    }
    statement->LoopStatment = peekContinueStack();

    if (peekToken.Type != RBRACE) {
        throw NewParseError(curToken, "'continue' must be the last statement in block scope");
    }

    return statement;
}

std::tuple<std::unique_ptr<SwitchStatement>, std::unique_ptr<CommandStatement>, impData> Parser::parseSwitchStatement(const std::string& scriptName)
{
    auto statement = std::make_unique<SwitchStatement>();
    statement->Token = curToken;
    impData resultImpData;
    pushBreakStack(statement.get());
    Token originalToken = curToken;

    if (std::optional<ParseError> err = expectPeek(LPAREN)) {
        throw NewRangeParseError(curToken, peekToken, "missing opening parenthesis of switch statement operand");
    }
    std::optional<std::string> autoVarOperand;
    std::unique_ptr<CommandStatement> preambleStatement;
    impData autovarImpData;
    std::tie(autoVarOperand, preambleStatement, autovarImpData) = expectPeekVarOrAutoVar(scriptName);
    resultImpData.add(autovarImpData);

    if (!autoVarOperand.has_value()) {
        nextToken();
        std::vector<std::string> parts;
        Token operandToken = curToken;
        while (curToken.Type != RPAREN) {
            if (curToken.Type == EOF_TOKEN) {
                throw NewParseError(originalToken, "missing closing parenthesis of switch statement value");
            }
            parts.push_back(tryReplaceWithConstant(curToken.Literal));
            nextToken();
        }
        nextToken();
        // Go accepts any token here.
        if (curToken.Type != RPAREN) {
            throw NewParseError(curToken, fmtSprintf("missing closing parenthesis of switch statement value. Got '%s' instead", curToken.Literal.c_str()));
        }
        operandToken.Literal = stringsJoin(parts, " ");
        statement->Operand = operandToken;
    } else {
        // Go leaves the operand's position empty, so its line marker says line 0.
        statement->Operand = preambleStatement->Token;
        statement->Operand.Type = IDENT;
        statement->Operand.Literal = *autoVarOperand;
        if (std::optional<ParseError> err = expectPeek(RPAREN)) {
            throw NewParseError(originalToken, "missing closing parenthesis of switch statement value");
        }
    }

    if (std::optional<ParseError> err = expectPeek(LBRACE)) {
        throw NewRangeParseError(curToken, peekToken, "missing opening curly brace of switch statement");
    }
    Token braceToken = curToken;
    nextToken();

    // Parse each of the switch cases, including "default".
    std::map<std::string, bool> caseValues;
    while (curToken.Type != RBRACE) {
        if (curToken.Type == CASE) {
            Token caseToken = curToken;
            nextToken();
            std::vector<std::string> parts;
            Token caseValueToken = curToken;
            while (curToken.Type != COLON) {
                parts.push_back(tryReplaceWithConstant(curToken.Literal));
                nextToken();
                if (curToken.Type == EOF_TOKEN) {
                    throw NewParseError(caseToken, "missing `:` after 'case'");
                }
            }
            std::string caseValue = stringsJoin(parts, " ");
            if (caseValues[caseValue]) {
                throw NewRangeParseError(caseToken, curToken, fmtSprintf("duplicate switch cases detected for case '%s'", caseValue.c_str()));
            }
            caseValues[caseValue] = true;
            nextToken();

            auto [body, stmtImpData] = parseSwitchBlockStatement(scriptName, braceToken);
            resultImpData.add(stmtImpData);
            caseValueToken.Literal = caseValue;
            auto newSwitchCase = std::make_unique<SwitchCase>();
            newSwitchCase->Value = caseValueToken;
            newSwitchCase->Body = body;
            statement->Cases.push_back(std::move(newSwitchCase));
        } else if (curToken.Type == DEFAULT) {
            if (statement->DefaultCase != nullptr) {
                throw NewParseError(curToken, "multiple `default` cases found in switch statement. Only one `default` case is allowed");
            }
            if (std::optional<ParseError> err = expectPeek(COLON)) {
                throw NewParseError(curToken, "missing `:` after default");
            }
            nextToken();
            auto [body, stmtImpData] = parseSwitchBlockStatement(scriptName, braceToken);
            resultImpData.add(stmtImpData);
            auto newSwitchCase = std::make_unique<SwitchCase>();
            newSwitchCase->IsDefault = true;
            newSwitchCase->Body = body;
            statement->Cases.push_back(std::move(newSwitchCase));
            statement->DefaultCase = std::make_unique<SwitchCase>();
            statement->DefaultCase->Body = body;
        } else {
            throw NewParseError(curToken, fmtSprintf("invalid start of switch case '%s'. Expected 'case' or 'default'", curToken.Literal.c_str()));
        }
    }

    popBreakStack();

    if (statement->Cases.empty() && statement->DefaultCase == nullptr) {
        throw NewRangeParseError(statement->Token, curToken, "switch statement has no cases or default case");
    }

    return {std::move(statement), std::move(preambleStatement), resultImpData};
}

std::tuple<std::unique_ptr<ConditionExpression>, impData> Parser::parseConditionExpression(const std::string& scriptName, bool requireExpression)
{
    auto expression = std::make_unique<ConditionExpression>();
    impData resultImpData;

    if (requireExpression || !peekTokenIs(LBRACE)) {
        if (std::optional<ParseError> err = expectPeek(LPAREN)) {
            throw NewRangeParseError(curToken, peekToken, "missing '(' to start boolean expression");
        }
        auto [boolExpression, expressionImpData] = parseBooleanExpression(false, false, scriptName);
        // Go accepts any token here.
        if (curToken.Type != RPAREN) {
            throw NewParseError(curToken, fmtSprintf("expected ')', '&&', or '||' after boolean expression, but got '%s' instead", curToken.Literal.c_str()));
        }
        resultImpData.add(expressionImpData);
        expression->Expression = std::move(boolExpression);
    }
    if (std::optional<ParseError> err = expectPeek(LBRACE)) {
        throw *err;
    }
    Token braceToken = curToken;
    nextToken();

    auto [blockStmt, stmtImpData] = parseBlockStatement(scriptName, braceToken);
    resultImpData.add(stmtImpData);
    expression->Body = std::move(blockStmt);
    return {std::move(expression), resultImpData};
}

std::tuple<std::unique_ptr<BooleanExpression>, impData> Parser::parseBooleanExpression(bool single, bool negated, const std::string& scriptName)
{
    impData resultImpData;
    bool nested = peekTokenIs(LPAREN);
    bool negatedNested = peekTokenIs(NOT) && peek2TokenIs(LPAREN);
    if (nested || negatedNested) {
        // Open parenthesis indicates a nested expression.
        // If a NOT operator is used before a nested expression, distribute
        // it to the nested expression (i.e. De Morgan's law).
        nextToken();
        Token openToken = curToken;
        if (nested) {
            negatedNested = negated;
        } else if (negatedNested) {
            nextToken();
            negatedNested = !negated;
        }
        auto [nestedExpression, expressionImpData] = parseBooleanExpression(false, negatedNested, scriptName);
        resultImpData.add(expressionImpData);
        if (curToken.Type != RPAREN) {
            throw NewRangeParseError(openToken, curToken, "missing closing ')' for nested boolean expression");
        }
        if (peekTokenIs(AND) || peekTokenIs(OR)) {
            nextToken();
            auto [rightExpression, rightImpData] = parseRightSideExpression(std::move(nestedExpression), single, negated, scriptName);
            resultImpData.add(rightImpData);
            return {std::move(rightExpression), resultImpData};
        }
        nextToken();
        return {std::move(nestedExpression), resultImpData};
    }

    auto [leaf, leafImpData] = parseLeafBooleanExpression(scriptName);
    resultImpData.add(leafImpData);

    if (negated) {
        leaf->Operator = getNegatedBooleanOperator(leaf->Operator);
    }
    if (single) {
        return {std::move(leaf), resultImpData};
    }
    auto [rightExpression, rightImpData] = parseRightSideExpression(std::move(leaf), single, negated, scriptName);
    resultImpData.add(rightImpData);
    return {std::move(rightExpression), resultImpData};
}

static Type getNegatedBooleanOperator(const Type& op)
{
    if (op == EQ) {
        return NEQ;
    } else if (op == NEQ) {
        return EQ;
    } else if (op == LT) {
        return GTE;
    } else if (op == GT) {
        return LTE;
    } else if (op == LTE) {
        return GT;
    } else if (op == GTE) {
        return LT;
    } else if (op == AND) {
        return OR;
    } else if (op == OR) {
        return AND;
    } else {
        return op;
    }
}

std::tuple<std::unique_ptr<BooleanExpression>, impData> Parser::parseRightSideExpression(std::unique_ptr<BooleanExpression> left, bool single, bool negated, const std::string& scriptName)
{
    impData resultImpData;
    Type curTokenType = curToken.Type;
    if (negated) {
        curTokenType = getNegatedBooleanOperator(curTokenType);
    }

    if (curToken.Type == AND) {
        Type op = curTokenType;
        auto [right, expressionImpData] = parseBooleanExpression(true, negated, scriptName);
        resultImpData.add(expressionImpData);
        auto grouped = std::make_unique<BinaryExpression>();
        grouped->Left = std::move(left);
        grouped->Operator = op;
        grouped->Right = std::move(right);
        if (curToken.Type == AND) {
            // Go parses the whole rest of the expression as the right side of this '&&', even past a '||'.
            auto [next, nextImpData] = parseBooleanExpression(true, negated, scriptName);
            resultImpData.add(nextImpData);
            auto [rest, restImpData] = parseRightSideExpression(std::move(next), true, negated, scriptName);
            resultImpData.add(restImpData);
            auto binaryExpression = std::make_unique<BinaryExpression>();
            binaryExpression->Left = std::move(grouped);
            binaryExpression->Operator = op;
            binaryExpression->Right = std::move(rest);
            grouped = std::move(binaryExpression);
        }
        auto [boolExpression, exprImpData] = parseRightSideExpression(std::move(grouped), single, negated, scriptName);
        resultImpData.add(exprImpData);
        return {std::move(boolExpression), resultImpData};
    } else if (curToken.Type == OR && !single) {
        // Go ignores single here, so the right side of an '&&' could take in a following '||'.
        Type op = curTokenType;
        auto [right, exprImpData] = parseBooleanExpression(false, negated, scriptName);
        resultImpData.add(exprImpData);
        auto binaryExpression = std::make_unique<BinaryExpression>();
        binaryExpression->Left = std::move(left);
        binaryExpression->Operator = op;
        binaryExpression->Right = std::move(right);
        return {std::move(binaryExpression), resultImpData};
    } else {
        return {std::move(left), resultImpData};
    }
}

std::tuple<std::unique_ptr<OperatorExpression>, impData> Parser::parseLeafBooleanExpression(const std::string& scriptName)
{
    // Left-side of binary expression must be a special condition statement.
    bool usedNotOperator = false;
    auto operatorExpression = std::make_unique<OperatorExpression>();
    operatorExpression->ComparisonValueType = NormalComparison;
    if (peekTokenIs(NOT)) {
        operatorExpression->Operator = EQ;
        nextToken();
        usedNotOperator = true;
    }

    bool isAutoVar = peekTokenIsAutoVar();
    if (!peekTokenIs(VAR) && !isAutoVar && !peekTokenIs(FLAG) && !peekTokenIs(DEFEATED)) {
        throw NewParseError(peekToken, fmtSprintf("left side of binary expression must be var(), flag(), defeated(), or autovar command. Instead, found '%s'", peekToken.Literal.c_str()));
    }

    impData resultImpData;
    if (!isAutoVar) {
        nextToken();
        Token operatorToken = curToken;
        operatorExpression->Type = operatorToken.Type;
        if (std::optional<ParseError> err = expectPeek(LPAREN)) {
            throw NewRangeParseError(operatorToken, peekToken, fmtSprintf("missing opening parenthesis for condition operator '%s'", operatorExpression->Type.c_str()));
        }
        if (peekToken.Type == RPAREN) {
            throw NewRangeParseError(operatorToken, peekToken, fmtSprintf("missing value for condition operator '%s'", operatorExpression->Type.c_str()));
        }
        nextToken();
        std::vector<std::string> parts;
        Token operandToken = curToken;
        while (curToken.Type != RPAREN) {
            parts.push_back(tryReplaceWithConstant(curToken.Literal));
            nextToken();
            if (curToken.Type == EOF_TOKEN) {
                throw NewParseError(operatorToken, "missing closing ')' for condition operator value");
            }
        }
        operandToken.Literal = stringsJoin(parts, " ");
        operatorExpression->Operand = operandToken;
    } else {
        std::optional<std::string> autoVarOperand;
        std::unique_ptr<CommandStatement> preambleStatement;
        impData autoVarImpData;
        std::tie(autoVarOperand, preambleStatement, autoVarImpData) = expectPeekVarOrAutoVar(scriptName);
        operatorExpression->Type = VAR;
        // Go leaves the operand's position empty, so its line marker says line 0.
        operatorExpression->Operand = preambleStatement->Token;
        operatorExpression->Operand.Type = IDENT;
        operatorExpression->Operand.Literal = *autoVarOperand;
        operatorExpression->PreambleStatement = std::move(preambleStatement);
        resultImpData.add(autoVarImpData);
    }

    nextToken();
    if (usedNotOperator) {
        if (operatorExpression->Type == VAR) {
            operatorExpression->ComparisonValue = "0";
        } else if (operatorExpression->Type == FLAG || operatorExpression->Type == DEFEATED) {
            operatorExpression->ComparisonValue = FALSE;
        }
    } else {
        if (operatorExpression->Type == VAR) {
            parseConditionVarOperator(operatorExpression.get());
        } else if (operatorExpression->Type == FLAG) {
            parseConditionFlagLikeOperator(operatorExpression.get(), "flag");
        } else if (operatorExpression->Type == DEFEATED) {
            parseConditionFlagLikeOperator(operatorExpression.get(), "defeated");
        }
    }

    return {std::move(operatorExpression), resultImpData};
}

void Parser::parseConditionVarOperator(OperatorExpression* expression)
{
    if (curToken.Type != GT && curToken.Type != GTE && curToken.Type != LT &&
        curToken.Type != LTE && curToken.Type != EQ && curToken.Type != NEQ) {
        // Missing condition operator means test for implicit truthiness.
        expression->Operator = NEQ;
        expression->ComparisonValue = "0";
        return;
    }
    Token operatorToken = curToken;
    expression->Operator = operatorToken.Type;
    nextToken();

    if (curToken.Type == RPAREN) {
        throw NewRangeParseError(operatorToken, curToken, "missing comparison value for var operator");
    }

    if (curToken.Type == VALUE) {
        Token valueToken = curToken;
        if (std::optional<ParseError> err = expectPeek(LPAREN)) {
            throw *err;
        }
        nextToken();
        expression->ComparisonValueType = StrictValueComparison;

        int numOpenParens = 0;
        std::vector<std::string> parts;
        while (true) {
            if (curToken.Type == LPAREN) {
                numOpenParens += 1;
            } else if (curToken.Type == RPAREN) {
                if (numOpenParens == 0) {
                    nextToken();
                    if (parts.size() > 1) {
                        parts.push_back(")");
                        std::vector<std::string> newParts = {"("};
                        newParts.insert(newParts.end(), parts.begin(), parts.end());
                        parts = newParts;
                    }
                    break;
                }
                numOpenParens -= 1;
            }
            parts.push_back(tryReplaceWithConstant(curToken.Literal));
            nextToken();
            if (curToken.Type == EOF_TOKEN) {
                throw NewParseError(valueToken, "missing ')' when evaluating 'value'");
            }
        }
        expression->ComparisonValue = stringsJoin(parts, " ");
    } else {
        std::vector<std::string> parts;
        Token startToken = curToken;
        while (curToken.Type != RPAREN && curToken.Type != AND && curToken.Type != OR) {
            parts.push_back(tryReplaceWithConstant(curToken.Literal));
            nextToken();
            if (curToken.Type == EOF_TOKEN) {
                throw NewRangeParseError(startToken, curToken, "missing ')', '&&' or '||' when evaluating 'var' operator");
            }
        }
        expression->ComparisonValue = stringsJoin(parts, " ");
    }
}

void Parser::parseConditionFlagLikeOperator(OperatorExpression* expression, const std::string& operatorName)
{
    if (curToken.Type != EQ && curToken.Type != NEQ) {
        // Missing '==' or '!=' means test for implicit truthiness.
        expression->Operator = EQ;
        expression->ComparisonValue = TRUE;
        return;
    }

    Token operatorToken = curToken;
    expression->Operator = operatorToken.Type;
    nextToken();

    if (curToken.Type == RPAREN) {
        throw NewRangeParseError(operatorToken, curToken, fmtSprintf("missing comparison value for %s operator", operatorName.c_str()));
    }

    if (curToken.Type != TRUE && curToken.Type != FALSE) {
        throw NewParseError(curToken, fmtSprintf("invalid %s comparison value '%s'. Only TRUE and FALSE are allowed", operatorName.c_str(), curToken.Literal.c_str()));
    }
    expression->ComparisonValue = curToken.Type;
    nextToken();
}

static const std::map<std::string, std::string> textSuffixes = {
    {"", "$"},
    {"ascii", "\\0"},
    {"braille", "$"},
};

std::string Parser::formatTextTerminator(std::string text, const std::string& strType) const
{
    auto it = textSuffixes.find(strType);
    if (it == textSuffixes.end()) {
        return text;
    }
    std::string suffix = it->second;
    if (!stringsHasSuffix(text, suffix)) {
        text += suffix;
    }
    return text;
}

std::tuple<std::vector<std::unique_ptr<Statement>>, impData> Parser::parsePoryswitchStatement(const std::string& scriptName)
{
    Token startToken = curToken;
    auto [switchCase, switchValue] = parsePoryswitchHeader();
    auto [cases, caseImpData] = parsePoryswitchStatementCases(scriptName);
    std::vector<std::unique_ptr<Statement>> statements;
    auto statementsIt = cases.find(switchValue);
    if (statementsIt == cases.end()) {
        statementsIt = cases.find("_");
        if (statementsIt == cases.end() && enableEnvironmentErrors) {
            throw NewParseError(startToken, fmtSprintf("no poryswitch case found for '%s=%s', which was specified with the '-s' option", switchCase.c_str(), switchValue.c_str()));
        }
    }
    if (statementsIt != cases.end()) {
        statements = std::move(statementsIt->second);
    }
    impData resultImpData;
    auto impDataIt = caseImpData.find(switchValue);
    if (impDataIt == caseImpData.end()) {
        impDataIt = caseImpData.find("_");
        if (impDataIt == caseImpData.end() && enableEnvironmentErrors) {
            throw NewParseError(startToken, fmtSprintf("no poryswitch case found for '%s=%s', which was specified with the '-s' option", switchCase.c_str(), switchValue.c_str()));
        }
    }
    if (impDataIt != caseImpData.end()) {
        resultImpData = impDataIt->second;
    }
    return {std::move(statements), resultImpData};
}

std::tuple<std::map<std::string, std::vector<std::unique_ptr<Statement>>>, std::map<std::string, impData>> Parser::parsePoryswitchStatementCases(const std::string& scriptName)
{
    std::map<std::string, std::vector<std::unique_ptr<Statement>>> statementCases;
    std::map<std::string, impData> impDatas;
    Token startToken = curToken;
    while (curToken.Type != RBRACE) {
        if (curToken.Type == EOF_TOKEN) {
            throw NewParseError(startToken, "missing closing curly braces for poryswitch statement");
        }
        if (curToken.Type != IDENT && curToken.Type != INT) {
            throw NewParseError(curToken, fmtSprintf("invalid poryswitch case '%s'. Expected a simple identifier", curToken.Literal.c_str()));
        }
        Token caseToken = curToken;
        nextToken();
        if (curToken.Type == COLON || curToken.Type == LBRACE) {
            bool usedBrace = curToken.Type == LBRACE;
            nextToken();
            auto [statements, stmtImpData] = parsePoryswitchStatements(scriptName, usedBrace);
            statementCases[caseToken.Literal] = std::move(statements);
            impDatas[caseToken.Literal] = stmtImpData;
            if (usedBrace) {
                if (curToken.Type != RBRACE) {
                    throw NewParseError(caseToken, fmtSprintf("missing closing curly brace for poryswitch case '%s'", caseToken.Literal.c_str()));
                }
                nextToken();
            }
        } else {
            throw NewParseError(curToken, fmtSprintf("invalid token '%s' after poryswitch case '%s'. Expected ':' or '{'", curToken.Literal.c_str(), caseToken.Literal.c_str()));
        }
    }
    return {std::move(statementCases), impDatas};
}

std::tuple<std::vector<std::unique_ptr<Statement>>, impData> Parser::parsePoryswitchStatements(const std::string& scriptName, bool allowMultiple)
{
    std::vector<std::unique_ptr<Statement>> statements;
    impData resultImpData;
    while (curToken.Type != RBRACE) {
        if (curToken.Type == PORYSWITCH) {
            auto [poryswitchStatements, stmtImpData] = parsePoryswitchStatement(scriptName);
            for (std::unique_ptr<Statement>& stmt : poryswitchStatements) {
                statements.push_back(std::move(stmt));
            }
            resultImpData.add(stmtImpData);
            nextToken();
        } else {
            auto [stmts, stmtImpData] = parseStatement(scriptName);
            for (std::unique_ptr<Statement>& stmt : stmts) {
                statements.push_back(std::move(stmt));
            }
            resultImpData.add(stmtImpData);
            nextToken();
        }
        if (!allowMultiple) {
            break;
        }
    }
    return {std::move(statements), resultImpData};
}

void Parser::parseConstant()
{
    Token initialToken = curToken;
    if (std::optional<ParseError> err = expectPeek(IDENT)) {
        throw NewParseError(peekToken, fmtSprintf("expected identifier after const, but got '%s' instead", peekToken.Literal.c_str()));
    }
    std::string constName = curToken.Literal;
    if (constants.count(constName) > 0) {
        throw NewParseError(curToken, fmtSprintf("duplicate const '%s'. Must use unique const names", constName.c_str()));
    }
    if (std::optional<ParseError> err = expectPeek(ASSIGN)) {
        throw NewParseError(curToken, fmtSprintf("missing equals sign after const name '%s'", constName.c_str()));
    }
    Token equalsToken = curToken;

    std::string sb;
    while (true) {
        bool ok = topLevelTokens.count(peekToken.Type) > 0;
        if (ok || curToken.Type == EOF_TOKEN) {
            break;
        }
        nextToken();
        if (!sb.empty()) {
            sb += ' ';
        }
        sb += tryReplaceWithConstant(curToken.Literal);
    }

    if (sb.empty()) {
        throw NewRangeParseError(initialToken, equalsToken, fmtSprintf("missing value for const '%s'", constName.c_str()));
    }
    constants[constName] = sb;
}

std::string Parser::tryReplaceWithConstant(const std::string& value) const
{
    if (auto it = constants.find(value); it != constants.end()) {
        return it->second;
    }
    return value;
}

}  // namespace poryscript
