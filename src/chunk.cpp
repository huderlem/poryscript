#include "chunk.h"

#include <functional>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "ast.h"
#include "branch.h"
#include "emitter.h"
#include "goutil.h"
#include "parse_error.h"

namespace poryscript {

static std::string renderLabelStatement(const LabelStatement* labelStmt);

std::string chunk::getLabel(const std::string& scriptName) const
{
    if (id == 0) {
        // Main script entrypoint label.
        return scriptName;
    }
    return fmtSprintf("%s_%d", scriptName.c_str(), id);
}

void chunk::renderLabel(const std::string& scriptName, bool isGlobal, std::string& sb) const
{
    std::string label = getLabel(scriptName);
    bool isMainEntryPoint = id == 0;
    if (isMainEntryPoint && isGlobal) {
        sb += fmtSprintf("%s::\n", label.c_str());
    } else {
        sb += fmtSprintf("%s:\n", label.c_str());
    }
}

void chunk::renderStatements(std::string& sb, const std::set<std::string>& chunkLabels, const std::set<std::string>& textLabels, bool enableLineMarkers, const std::string& inputFilepath) const
{
    // Render basic non-branching commands.
    for (const Statement* stmt : statements) {
        if (auto* commandStmt = dynamic_cast<const CommandStatement*>(stmt)) {
            tryEmitLineMarker(sb, commandStmt->Token, enableLineMarkers, inputFilepath);
            sb += renderCommandStatement(commandStmt);
        } else {
            if (auto* labelStmt = dynamic_cast<const LabelStatement*>(stmt)) {
                // Error if the user-defined label collides with one of the auto-generated
                // chunk or text labels.
                if (chunkLabels.count(labelStmt->Name.Value) > 0) {
                    throw NewParseError(labelStmt->Token, fmtSprintf("duplicate script label '%s'. Choose a unique label that won't clash with the auto-generated script labels", labelStmt->Name.Value.c_str()));
                }
                if (textLabels.count(labelStmt->Name.Value) > 0) {
                    throw NewParseError(labelStmt->Token, fmtSprintf("duplicate text label '%s'. Choose a unique label that won't clash with the auto-generated text labels", labelStmt->Name.Value.c_str()));
                }
                tryEmitLineMarker(sb, labelStmt->Token, enableLineMarkers, inputFilepath);
                sb += renderLabelStatement(labelStmt);
            } else {
                throw std::runtime_error(fmtSprintf("could not render chunk statement '\"%s\"' because it is not a command or label statement", stmt->TokenLiteral().c_str()));
            }
        }
    }
}

bool chunk::renderBranching(const std::string& scriptName, std::string& sb, int nextChunkID, const std::function<void(int)>& registerJumpChunk, bool enableLineMarkers, const std::string& inputFilepath) const
{
    if (branchBehavior != nullptr) {
        bool isFallThrough = branchBehavior->renderBranchConditions(sb, scriptName, nextChunkID, registerJumpChunk, enableLineMarkers, inputFilepath);
        return isFallThrough;
    }

    // Handle natural return logic that wasn't covered by a branch behavior.
    if (returnID == -1) {
        sb += fmtSprintf("\t%s\n", getTerminatorCommand().c_str());
        return false;
    } else if (returnID != nextChunkID) {
        registerJumpChunk(returnID);
        sb += fmtSprintf("\tgoto %s_%d\n", scriptName.c_str(), returnID);
        return false;
    }

    // Fallthrough to next chunk.
    return true;
}

std::string chunk::getTerminatorCommand() const
{
    if (useEndTerminator) {
        return "end";
    }
    return "return";
}

std::tuple<std::vector<std::shared_ptr<chunk>>, int> chunk::splitChunkForBranch(int statementIndex, int& chunkCounter, std::vector<std::shared_ptr<chunk>> remainingChunks)
{
    int returnID = 0;
    if (isLastStatement(statementIndex)) {
        // The statement is the last of the current chunk, so it
        // has the same return point as the current chunk.
        returnID = this->returnID;
    } else {
        // The statement needs to return to a chunk of logic
        // that occurs directly after it. So, create a new Chunk for
        // that logic.
        chunkCounter++;
        std::shared_ptr<chunk> newChunk = createPostLogicChunk(chunkCounter, statementIndex);
        remainingChunks.push_back(newChunk);
        returnID = newChunk->id;
        this->returnID = newChunk->id;
    }
    return {remainingChunks, returnID};
}

bool chunk::isLastStatement(int statementIndex) const
{
    return statementIndex == int(statements.size()) - 1;
}

std::shared_ptr<chunk> chunk::createPostLogicChunk(int id, int lastStatementIndex) const
{
    auto newChunk = std::make_shared<chunk>();
    newChunk->id = id;
    newChunk->returnID = returnID;
    newChunk->statements = std::vector<const Statement*>(statements.begin() + lastStatementIndex + 1, statements.end());
    return newChunk;
}

std::string renderCommandStatement(const CommandStatement* commandStmt)
{
    std::string sb;
    sb += fmtSprintf("\t%s", commandStmt->Name.Value.c_str());
    if (!commandStmt->Args.empty()) {
        sb += fmtSprintf(" %s", stringsJoin(commandStmt->Args, ", ").c_str());
    }
    sb += "\n";
    return sb;
}

static std::string renderLabelStatement(const LabelStatement* labelStmt)
{
    std::string sb;
    if (labelStmt->IsGlobal) {
        sb += fmtSprintf("%s::\n", labelStmt->Name.Value.c_str());
    } else {
        sb += fmtSprintf("%s:\n", labelStmt->Name.Value.c_str());
    }
    return sb;
}

}  // namespace poryscript
