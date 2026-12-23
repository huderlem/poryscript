#include "ast.h"

#include <memory>
#include <string>
#include <vector>

#include "goutil.h"

namespace poryscript {

std::string Program::TokenLiteral() const
{
    if (!TopLevelStatements.empty()) {
        return TopLevelStatements[0]->TokenLiteral();
    }
    return "";
}

std::vector<const Statement*> ScriptStatement::AllChildren() const
{
    std::vector<const Statement*> children = {Body.get()};
    std::vector<const Statement*> bodyChildren = Body->AllChildren();
    children.insert(children.end(), bodyChildren.begin(), bodyChildren.end());
    return children;
}

std::string ScriptStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> BlockStatement::AllChildren() const
{
    std::vector<const Statement*> children;
    for (const std::unique_ptr<Statement>& s : Statements) {
        children.push_back(s.get());
    }
    for (const std::unique_ptr<Statement>& s : Statements) {
        std::vector<const Statement*> statementChildren = s->AllChildren();
        children.insert(children.end(), statementChildren.begin(), statementChildren.end());
    }
    return children;
}

std::string BlockStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> CommandStatement::AllChildren() const
{
    return {};
}

std::string CommandStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> LabelStatement::AllChildren() const
{
    return {};
}

std::string LabelStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::string Identifier::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> RawStatement::AllChildren() const
{
    return {};
}

std::string RawStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> TextStatement::AllChildren() const
{
    return {};
}

std::string TextStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> MovementStatement::AllChildren() const
{
    return {};
}

std::string MovementStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> MartStatement::AllChildren() const
{
    return {};
}

std::string MartStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::string BinaryExpression::String() const
{
    return fmtSprintf("(%s) %s (%s)", Left->String().c_str(), Operator.c_str(), Right->String().c_str());
}

std::string OperatorExpression::String() const
{
    return fmtSprintf("%s(%s) %s %s", Type.c_str(), Operand.Literal.c_str(), Operator.c_str(), ComparisonValue.c_str());
}

std::vector<const Statement*> IfStatement::AllChildren() const
{
    std::vector<const Statement*> children;
    if (Consequence != nullptr) {
        children.push_back(Consequence->Body.get());
        std::vector<const Statement*> bodyChildren = Consequence->Body->AllChildren();
        children.insert(children.end(), bodyChildren.begin(), bodyChildren.end());
    }
    for (const std::unique_ptr<ConditionExpression>& c : ElifConsequences) {
        if (c != nullptr) {
            children.push_back(c->Body.get());
            std::vector<const Statement*> bodyChildren = c->Body->AllChildren();
            children.insert(children.end(), bodyChildren.begin(), bodyChildren.end());
        }
    }
    if (ElseConsequence != nullptr) {
        children.push_back(ElseConsequence.get());
        std::vector<const Statement*> elseChildren = ElseConsequence->AllChildren();
        children.insert(children.end(), elseChildren.begin(), elseChildren.end());
    }
    return children;
}

std::string IfStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> WhileStatement::AllChildren() const
{
    if (Consequence == nullptr) {
        return {};
    }
    std::vector<const Statement*> children = {Consequence->Body.get()};
    std::vector<const Statement*> bodyChildren = Consequence->Body->AllChildren();
    children.insert(children.end(), bodyChildren.begin(), bodyChildren.end());
    return children;
}

std::string WhileStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> DoWhileStatement::AllChildren() const
{
    if (Consequence == nullptr) {
        return {};
    }
    std::vector<const Statement*> children = {Consequence->Body.get()};
    std::vector<const Statement*> bodyChildren = Consequence->Body->AllChildren();
    children.insert(children.end(), bodyChildren.begin(), bodyChildren.end());
    return children;
}

std::string DoWhileStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> BreakStatement::AllChildren() const
{
    return {};
}

std::string BreakStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> ContinueStatement::AllChildren() const
{
    return {};
}

std::string ContinueStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> SwitchStatement::AllChildren() const
{
    std::vector<const Statement*> children;
    for (const std::unique_ptr<SwitchCase>& c : Cases) {
        if (c != nullptr && c->Body != nullptr) {
            children.push_back(c->Body.get());
            std::vector<const Statement*> bodyChildren = c->Body->AllChildren();
            children.insert(children.end(), bodyChildren.begin(), bodyChildren.end());
        }
    }
    if (DefaultCase != nullptr && DefaultCase->Body != nullptr) {
        children.push_back(DefaultCase->Body.get());
        std::vector<const Statement*> bodyChildren = DefaultCase->Body->AllChildren();
        children.insert(children.end(), bodyChildren.begin(), bodyChildren.end());
    }
    return children;
}

std::string SwitchStatement::TokenLiteral() const
{
    return Token.Literal;
}

std::vector<const Statement*> MapScriptsStatement::AllChildren() const
{
    std::vector<const Statement*> children;
    for (const MapScript& script : MapScripts) {
        if (script.Script != nullptr) {
            children.push_back(script.Script.get());
            std::vector<const Statement*> scriptChildren = script.Script->AllChildren();
            children.insert(children.end(), scriptChildren.begin(), scriptChildren.end());
        }
    }
    for (const TableMapScript& table : TableMapScripts) {
        for (const TableMapScriptEntry& entry : table.Entries) {
            if (entry.Script != nullptr) {
                children.push_back(entry.Script.get());
                std::vector<const Statement*> scriptChildren = entry.Script->AllChildren();
                children.insert(children.end(), scriptChildren.begin(), scriptChildren.end());
            }
        }
    }
    return children;
}

std::string MapScriptsStatement::TokenLiteral() const
{
    return Token.Literal;
}

}  // namespace poryscript
