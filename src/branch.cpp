#include "branch.h"

#include <functional>
#include <string>

#include "ast.h"
#include "chunk.h"
#include "emitter.h"
#include "goutil.h"
#include "token.h"

namespace poryscript {

static void renderBranchComparison(std::string& sb, const conditionDestination& dest, const std::string& scriptName, bool enableLineMarkers, const std::string& inputFilepath);
static void renderFlagComparison(std::string& sb, const conditionDestination& dest, const std::string& scriptName);
static void renderVarComparison(std::string& sb, const conditionDestination& dest, const std::string& scriptName);
static void renderDefeatedComparison(std::string& sb, const conditionDestination& dest, const std::string& scriptName);

bool jump::renderBranchConditions(std::string& sb, const std::string& scriptName, int nextChunkID, const std::function<void(int)>& registerJumpChunk, bool enableLineMarkers, const std::string& inputFilepath) const
{
    if (destChunkID != nextChunkID) {
        registerJumpChunk(destChunkID);
        sb += fmtSprintf("\tgoto %s_%d\n", scriptName.c_str(), destChunkID);
        return false;
    }
    return true;
}

int jump::getTailChunkID() const
{
    return destChunkID;
}

bool breakContext::renderBranchConditions(std::string& sb, const std::string& scriptName, int nextChunkID, const std::function<void(int)>& registerJumpChunk, bool enableLineMarkers, const std::string& inputFilepath) const
{
    if (destChunkID == -1) {
        sb += "\treturn\n";
        return false;
    } else if (destChunkID != nextChunkID) {
        registerJumpChunk(destChunkID);
        sb += fmtSprintf("\tgoto %s_%d\n", scriptName.c_str(), destChunkID);
        return false;
    }
    return true;
}

int breakContext::getTailChunkID() const
{
    return destChunkID;
}

bool leafExpressionBranch::renderBranchConditions(std::string& sb, const std::string& scriptName, int nextChunkID, const std::function<void(int)>& registerJumpChunk, bool enableLineMarkers, const std::string& inputFilepath) const
{
    registerJumpChunk(truthyDest.id);
    if (preambleStatement != nullptr) {
        // Go emits no line marker for this command.
        tryEmitLineMarker(sb, preambleStatement->Token, enableLineMarkers, inputFilepath);
        sb += renderCommandStatement(preambleStatement);
    }
    renderBranchComparison(sb, truthyDest, scriptName, enableLineMarkers, inputFilepath);
    if (falseyReturnID == -1) {
        sb += "\treturn\n";
        return false;
    } else if (falseyReturnID != nextChunkID) {
        registerJumpChunk(falseyReturnID);
        sb += fmtSprintf("\tgoto %s_%d\n", scriptName.c_str(), falseyReturnID);
        return false;
    }
    return true;
}

int leafExpressionBranch::getTailChunkID() const
{
    return falseyReturnID;
}

bool switchBranch::renderBranchConditions(std::string& sb, const std::string& scriptName, int nextChunkID, const std::function<void(int)>& registerJumpChunk, bool enableLineMarkers, const std::string& inputFilepath) const
{
    tryEmitLineMarker(sb, operand, enableLineMarkers, inputFilepath);
    sb += fmtSprintf("\tswitch %s\n", operand.Literal.c_str());
    for (const switchCaseBranch& switchCase : cases) {
        registerJumpChunk(switchCase.destChunkID);
        tryEmitLineMarker(sb, switchCase.comparisonValue, enableLineMarkers, inputFilepath);
        sb += fmtSprintf("\tcase %s, %s_%d\n", switchCase.comparisonValue.Literal.c_str(), scriptName.c_str(), switchCase.destChunkID);
    }

    if (defaultCase.has_value()) {
        if (defaultCase->destChunkID != nextChunkID) {
            registerJumpChunk(defaultCase->destChunkID);
            sb += fmtSprintf("\tgoto %s_%d\n", scriptName.c_str(), defaultCase->destChunkID);
            return false;
        }
    } else if (destChunkID != nextChunkID) {
        if (destChunkID == -1) {
            sb += "\treturn\n";
        } else {
            registerJumpChunk(destChunkID);
            sb += fmtSprintf("\tgoto %s_%d\n", scriptName.c_str(), destChunkID);
        }
        return false;
    }

    return true;
}

int switchBranch::getTailChunkID() const
{
    if (defaultCase.has_value()) {
        return defaultCase->destChunkID;
    }
    return destChunkID;
}

static void renderBranchComparison(std::string& sb, const conditionDestination& dest, const std::string& scriptName, bool enableLineMarkers, const std::string& inputFilepath)
{
    tryEmitLineMarker(sb, dest.operatorExpression->Operand, enableLineMarkers, inputFilepath);
    if (dest.operatorExpression->Type == FLAG) {
        renderFlagComparison(sb, dest, scriptName);
    } else if (dest.operatorExpression->Type == VAR) {
        renderVarComparison(sb, dest, scriptName);
    } else if (dest.operatorExpression->Type == DEFEATED) {
        renderDefeatedComparison(sb, dest, scriptName);
    }
}

static void renderFlagComparison(std::string& sb, const conditionDestination& dest, const std::string& scriptName)
{
    if ((dest.operatorExpression->Operator == EQ && dest.operatorExpression->ComparisonValue == TRUE) ||
        (dest.operatorExpression->Operator == NEQ && dest.operatorExpression->ComparisonValue == FALSE)) {
        sb += fmtSprintf("\tgoto_if_set %s, %s_%d\n", dest.operatorExpression->Operand.Literal.c_str(), scriptName.c_str(), dest.id);
    } else {
        sb += fmtSprintf("\tgoto_if_unset %s, %s_%d\n", dest.operatorExpression->Operand.Literal.c_str(), scriptName.c_str(), dest.id);
    }
}

static void renderVarComparison(std::string& sb, const conditionDestination& dest, const std::string& scriptName)
{
    std::string compareCommand = "compare";
    if (dest.operatorExpression->ComparisonValueType == StrictValueComparison) {
        compareCommand = "compare_var_to_value";
    }
    sb += fmtSprintf("\t%s %s, %s\n", compareCommand.c_str(), dest.operatorExpression->Operand.Literal.c_str(), dest.operatorExpression->ComparisonValue.c_str());
    if (dest.operatorExpression->Operator == EQ) {
        sb += fmtSprintf("\tgoto_if_eq %s_%d\n", scriptName.c_str(), dest.id);
    } else if (dest.operatorExpression->Operator == NEQ) {
        sb += fmtSprintf("\tgoto_if_ne %s_%d\n", scriptName.c_str(), dest.id);
    } else if (dest.operatorExpression->Operator == LT) {
        sb += fmtSprintf("\tgoto_if_lt %s_%d\n", scriptName.c_str(), dest.id);
    } else if (dest.operatorExpression->Operator == LTE) {
        sb += fmtSprintf("\tgoto_if_le %s_%d\n", scriptName.c_str(), dest.id);
    } else if (dest.operatorExpression->Operator == GT) {
        sb += fmtSprintf("\tgoto_if_gt %s_%d\n", scriptName.c_str(), dest.id);
    } else if (dest.operatorExpression->Operator == GTE) {
        sb += fmtSprintf("\tgoto_if_ge %s_%d\n", scriptName.c_str(), dest.id);
    }
}

static void renderDefeatedComparison(std::string& sb, const conditionDestination& dest, const std::string& scriptName)
{
    sb += fmtSprintf("\tchecktrainerflag %s\n", dest.operatorExpression->Operand.Literal.c_str());
    if ((dest.operatorExpression->Operator == EQ && dest.operatorExpression->ComparisonValue == TRUE) ||
        (dest.operatorExpression->Operator == NEQ && dest.operatorExpression->ComparisonValue == FALSE)) {
        sb += fmtSprintf("\tgoto_if 1, %s_%d\n", scriptName.c_str(), dest.id);
    } else {
        sb += fmtSprintf("\tgoto_if 0, %s_%d\n", scriptName.c_str(), dest.id);
    }
}

}  // namespace poryscript
