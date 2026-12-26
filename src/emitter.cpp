#include "emitter.h"

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "ast.h"
#include "branch.h"
#include "chunk.h"
#include "goutil.h"
#include "parse_error.h"
#include "token.h"

namespace poryscript {

static std::vector<const Statement*> statementPointers(const std::vector<std::unique_ptr<Statement>>& statements);
static std::vector<std::shared_ptr<chunk>> keepLabelsAfterJump(int i, const chunk* curChunk, std::vector<std::shared_ptr<chunk>> remainingChunks, int& chunkCounter);
static conditionDestination createConditionDestination(int destinationChunk, const OperatorExpression* operatorExpression);
static std::tuple<std::vector<std::shared_ptr<chunk>>, std::shared_ptr<jump>> createIfStatementChunks(const IfStatement* stmt, int i, chunk* curChunk, std::vector<std::shared_ptr<chunk>> remainingChunks, int& chunkCounter);
static std::tuple<std::vector<std::shared_ptr<chunk>>, std::shared_ptr<chunk>, int> splitBooleanExpressionChunks(const BooleanExpression* expression, int& chunkCounter, int successChunkID, int failureChunkID, std::vector<std::shared_ptr<chunk>> remainingChunks, int firstID);
static std::tuple<std::vector<std::shared_ptr<chunk>>, std::shared_ptr<jump>, int> createWhileStatementChunks(const WhileStatement* stmt, int i, chunk* curChunk, std::vector<std::shared_ptr<chunk>> remainingChunks, int& chunkCounter);
static std::tuple<std::vector<std::shared_ptr<chunk>>, std::shared_ptr<jump>, int, int> createDoWhileStatementChunks(const DoWhileStatement* stmt, int i, chunk* curChunk, std::vector<std::shared_ptr<chunk>> remainingChunks, int& chunkCounter);
static std::tuple<std::vector<std::shared_ptr<chunk>>, std::shared_ptr<jump>, int> createSwitchStatementChunks(const SwitchStatement* stmt, int statementIndex, chunk* curChunk, std::vector<std::shared_ptr<chunk>> remainingChunks, int& chunkCounter);
static void checkScriptLabels(const std::map<int, std::shared_ptr<chunk>>& chunks, const std::string& scriptName, const Program* program);
static std::vector<int> optimizeChunkOrder(const std::map<int, std::shared_ptr<chunk>>& chunks);
static bool shouldEmitLineMarkers(bool enableLineMarkers, const std::string& inputFilepath);
static void emitLineMarker(std::string& sb, int lineNumber, const std::string& inputFilepath);

Emitter::Emitter(const Program* program, bool optimize, bool enableLineMarkers, const std::string& inputFilepath)
    : program(program),
      optimize(optimize),
      enableLineMarkers(enableLineMarkers),
      inputFilepath(inputFilepath)
{
}

std::string Emitter::Emit() const
{
    std::string sb;

    // Build a collection of text labels for error-reporting purposes.
    std::set<std::string> textLabels;
    for (const Text& text : program->Texts) {
        textLabels.insert(text.Name);
    }

    int i = 0;
    for (const std::unique_ptr<Statement>& stmt : program->TopLevelStatements) {
        if (dynamic_cast<const TextStatement*>(stmt.get()) != nullptr) {
            // Text is rendered separately after the other statements are rendered.
            continue;
        }

        // Separate statements with newline.
        if (i > 0) {
            sb += "\n";
        }

        if (auto* mapScriptsStmt = dynamic_cast<const MapScriptsStatement*>(stmt.get())) {
            std::string output = emitMapScriptStatement(mapScriptsStmt, textLabels);
            sb += output;
            i++;
            continue;
        }

        if (auto* scriptStmt = dynamic_cast<const ScriptStatement*>(stmt.get())) {
            std::string output = emitScriptStatement(scriptStmt, textLabels);
            sb += output;
            i++;
            continue;
        }

        if (auto* rawStmt = dynamic_cast<const RawStatement*>(stmt.get())) {
            sb += emitRawStatement(rawStmt);
            i++;
            continue;
        }

        if (auto* movementStmt = dynamic_cast<const MovementStatement*>(stmt.get())) {
            sb += emitMovementStatement(movementStmt);
            i++;
            continue;
        }

        if (auto* martStmt = dynamic_cast<const MartStatement*>(stmt.get())) {
            sb += emitMartStatement(martStmt);
            i++;
            continue;
        }

        throw std::runtime_error(fmtSprintf("could not emit unrecognized top-level statement '%s'", stmt->TokenLiteral().c_str()));
    }

    for (int j = 0; j < int(program->Texts.size()); j++) {
        const Text& text = program->Texts[j];
        if (i + j > 0) {
            sb += "\n";
        }

        std::string emitted = emitText(text);
        sb += emitted;
    }
    return sb;
}

std::string Emitter::emitMapScriptStatement(const MapScriptsStatement* mapScriptStmt, const std::set<std::string>& textLabels) const
{
    std::string sb;
    if (mapScriptStmt->Scope == GLOBAL) {
        sb += fmtSprintf("%s::\n", mapScriptStmt->Name.Value.c_str());
    } else {
        sb += fmtSprintf("%s:\n", mapScriptStmt->Name.Value.c_str());
    }
    for (const MapScript& mapScript : mapScriptStmt->MapScripts) {
        tryEmitLineMarker(sb, mapScript.Type, enableLineMarkers, inputFilepath);
        sb += fmtSprintf("\tmap_script %s, %s\n", mapScript.Type.Literal.c_str(), mapScript.Name.c_str());
    }
    for (const TableMapScript& tableMapScript : mapScriptStmt->TableMapScripts) {
        tryEmitLineMarker(sb, tableMapScript.Type, enableLineMarkers, inputFilepath);
        sb += fmtSprintf("\tmap_script %s, %s\n", tableMapScript.Type.Literal.c_str(), tableMapScript.Name.c_str());
    }
    sb += "\t.byte 0\n\n";

    for (const MapScript& mapScript : mapScriptStmt->MapScripts) {
        if (mapScript.Script != nullptr) {
            std::string scriptOutput = emitScriptStatement(mapScript.Script.get(), textLabels);
            sb += scriptOutput;
        }
    }
    for (const TableMapScript& tableMapScript : mapScriptStmt->TableMapScripts) {
        sb += fmtSprintf("%s:\n", tableMapScript.Name.c_str());
        for (const TableMapScriptEntry& scriptEntry : tableMapScript.Entries) {
            tryEmitLineMarker(sb, scriptEntry.Condition, enableLineMarkers, inputFilepath);
            sb += fmtSprintf("\tmap_script_2 %s, %s, %s\n", scriptEntry.Condition.Literal.c_str(), scriptEntry.Comparison.c_str(), scriptEntry.Name.c_str());
        }
        sb += "\t.2byte 0\n\n";
        for (const TableMapScriptEntry& scriptEntry : tableMapScript.Entries) {
            if (scriptEntry.Script != nullptr) {
                std::string scriptOutput = emitScriptStatement(scriptEntry.Script.get(), textLabels);
                sb += scriptOutput;
            }
        }
    }

    return sb;
}

static std::vector<const Statement*> statementPointers(const std::vector<std::unique_ptr<Statement>>& statements)
{
    std::vector<const Statement*> pointers;
    for (const std::unique_ptr<Statement>& stmt : statements) {
        pointers.push_back(stmt.get());
    }
    return pointers;
}

// Go drops everything after a jump, so a label there is never defined. This keeps the
// statements from the first one that is or contains a label, and still drops the rest.
static std::vector<std::shared_ptr<chunk>> keepLabelsAfterJump(int i, const chunk* curChunk, std::vector<std::shared_ptr<chunk>> remainingChunks, int& chunkCounter)
{
    for (int j = i + 1; j < int(curChunk->statements.size()); j++) {
        std::vector<const Statement*> stmts = curChunk->statements[j]->AllChildren();
        stmts.push_back(curChunk->statements[j]);
        for (const Statement* stmt : stmts) {
            if (dynamic_cast<const LabelStatement*>(stmt) != nullptr) {
                chunkCounter++;
                remainingChunks.push_back(curChunk->createPostLogicChunk(chunkCounter, j - 1));
                return remainingChunks;
            }
        }
    }
    return remainingChunks;
}

std::string Emitter::emitScriptStatement(const ScriptStatement* scriptStmt, const std::set<std::string>& textLabels) const
{
    // The algorithm for emitting script statements is to split the scripts into
    // self-contained chunks that logically branch to one another. When branching logic
    // occurs, create a new chunk for any shared logic that follows the branching, as well
    // as new chunks for the destination of the branching logic. When creating and processing
    // new chunks, it's important to remember where the chunks should return to.
    int chunkCounter = 0;
    std::map<int, std::shared_ptr<chunk>> finalChunks;
    auto newChunk = std::make_shared<chunk>();
    newChunk->id = chunkCounter;
    newChunk->returnID = -1;
    newChunk->statements = statementPointers(scriptStmt->Body->Statements);
    std::vector<std::shared_ptr<chunk>> remainingChunks = {newChunk};
    std::map<const Statement*, int> breakStatementReturnChunks;
    std::map<const Statement*, int> breakStatementOriginChunks;
    while (!remainingChunks.empty()) {
        // Grab an unprocessed script chunk.
        std::shared_ptr<chunk> curChunk = remainingChunks[0];
        remainingChunks = std::vector<std::shared_ptr<chunk>>(remainingChunks.begin() + 1, remainingChunks.end());

        // Skip over basic command and label statements.
        int i = 0;
        bool shouldContinue = false;
        for (const Statement* stmt : curChunk->statements) {
            if (dynamic_cast<const LabelStatement*>(stmt) != nullptr) {
                i++;
                continue;
            }

            auto* commandStmt = dynamic_cast<const CommandStatement*>(stmt);
            if (commandStmt == nullptr) {
                break;
            }
            // "end" and "return" are special control-flow commands that end execution of
            // the current logic scope. Since labels could occur after these commands in the
            // current chunk, we only finalize the chunk when these commands are the last
            // command of the current chunk. Otherwise, it would would cause the elimination
            // of any forthcoming labels in this chunk's statements.
            if (i == int(curChunk->statements.size()) - 1 && (commandStmt->Name.Value == "end" || commandStmt->Name.Value == "return")) {
                auto completeChunk = std::make_shared<chunk>();
                completeChunk->id = curChunk->id;
                completeChunk->returnID = -1;
                completeChunk->useEndTerminator = commandStmt->Name.Value == "end";
                completeChunk->statements = std::vector<const Statement*>(curChunk->statements.begin(), curChunk->statements.begin() + i);
                finalChunks[completeChunk->id] = completeChunk;
                shouldContinue = true;
                break;
            }
            i++;
        }
        if (shouldContinue) {
            continue;
        }

        if (i == int(curChunk->statements.size())) {
            // Finalize a new chunk, if we reached the end of the statements.
            finalChunks[curChunk->id] = curChunk;
            continue;
        }

        // Create new chunks from if statement blocks.
        if (auto* stmt = dynamic_cast<const IfStatement*>(curChunk->statements[i])) {
            auto [newRemainingChunks, ifBranch] = createIfStatementChunks(stmt, i, curChunk.get(), remainingChunks, chunkCounter);
            remainingChunks = newRemainingChunks;
            auto completeChunk = std::make_shared<chunk>();
            completeChunk->id = curChunk->id;
            completeChunk->returnID = curChunk->returnID;
            completeChunk->statements = std::vector<const Statement*>(curChunk->statements.begin(), curChunk->statements.begin() + i);
            completeChunk->branchBehavior = ifBranch;
            finalChunks[completeChunk->id] = completeChunk;
        } else if (auto* stmt = dynamic_cast<const WhileStatement*>(curChunk->statements[i])) {
            auto [newRemainingChunks, branchJump, returnID] = createWhileStatementChunks(stmt, i, curChunk.get(), remainingChunks, chunkCounter);
            remainingChunks = newRemainingChunks;
            auto completeChunk = std::make_shared<chunk>();
            completeChunk->id = curChunk->id;
            completeChunk->returnID = curChunk->returnID;
            completeChunk->statements = std::vector<const Statement*>(curChunk->statements.begin(), curChunk->statements.begin() + i);
            completeChunk->branchBehavior = branchJump;
            finalChunks[completeChunk->id] = completeChunk;
            breakStatementReturnChunks[stmt] = returnID;
            breakStatementOriginChunks[stmt] = branchJump->destChunkID;
        } else if (auto* stmt = dynamic_cast<const DoWhileStatement*>(curChunk->statements[i])) {
            auto [newRemainingChunks, branchJump, returnID, headerID] = createDoWhileStatementChunks(stmt, i, curChunk.get(), remainingChunks, chunkCounter);
            remainingChunks = newRemainingChunks;
            auto completeChunk = std::make_shared<chunk>();
            completeChunk->id = curChunk->id;
            completeChunk->returnID = curChunk->returnID;
            completeChunk->statements = std::vector<const Statement*>(curChunk->statements.begin(), curChunk->statements.begin() + i);
            completeChunk->branchBehavior = branchJump;
            finalChunks[completeChunk->id] = completeChunk;
            breakStatementReturnChunks[stmt] = returnID;
            // Go uses branchJump->destChunkID here, so 'continue' skips the loop's condition.
            breakStatementOriginChunks[stmt] = headerID;
        } else if (auto* stmt = dynamic_cast<const BreakStatement*>(curChunk->statements[i])) {
            auto it = breakStatementReturnChunks.find(stmt->ScopeStatment);
            if (it == breakStatementReturnChunks.end()) {
                throw std::runtime_error("could not emit 'break' statement because its return point is unknown");
            }
            remainingChunks = keepLabelsAfterJump(i, curChunk.get(), remainingChunks, chunkCounter);
            int destChunkID = it->second;
            auto completeChunk = std::make_shared<chunk>();
            completeChunk->id = curChunk->id;
            completeChunk->returnID = curChunk->returnID;
            completeChunk->statements = std::vector<const Statement*>(curChunk->statements.begin(), curChunk->statements.begin() + i);
            auto newBreakContext = std::make_shared<breakContext>();
            newBreakContext->destChunkID = destChunkID;
            completeChunk->branchBehavior = newBreakContext;
            finalChunks[completeChunk->id] = completeChunk;
        } else if (auto* stmt = dynamic_cast<const ContinueStatement*>(curChunk->statements[i])) {
            auto it = breakStatementOriginChunks.find(stmt->LoopStatment);
            if (it == breakStatementOriginChunks.end()) {
                throw std::runtime_error("could not emit 'continue' statement because its return point is unknown");
            }
            remainingChunks = keepLabelsAfterJump(i, curChunk.get(), remainingChunks, chunkCounter);
            int destChunkID = it->second;
            auto completeChunk = std::make_shared<chunk>();
            completeChunk->id = curChunk->id;
            completeChunk->returnID = curChunk->returnID;
            completeChunk->statements = std::vector<const Statement*>(curChunk->statements.begin(), curChunk->statements.begin() + i);
            auto newBreakContext = std::make_shared<breakContext>();
            newBreakContext->destChunkID = destChunkID;
            completeChunk->branchBehavior = newBreakContext;
            finalChunks[completeChunk->id] = completeChunk;
        } else if (auto* stmt = dynamic_cast<const SwitchStatement*>(curChunk->statements[i])) {
            auto [newRemainingChunks, branchJump, returnID] = createSwitchStatementChunks(stmt, i, curChunk.get(), remainingChunks, chunkCounter);
            remainingChunks = newRemainingChunks;
            auto completeChunk = std::make_shared<chunk>();
            completeChunk->id = curChunk->id;
            completeChunk->returnID = curChunk->returnID;
            completeChunk->statements = std::vector<const Statement*>(curChunk->statements.begin(), curChunk->statements.begin() + i);
            completeChunk->branchBehavior = branchJump;
            finalChunks[completeChunk->id] = completeChunk;
            breakStatementReturnChunks[stmt] = returnID;
            breakStatementOriginChunks[stmt] = branchJump->destChunkID;
        } else {
            auto completeChunk = std::make_shared<chunk>();
            completeChunk->id = curChunk->id;
            completeChunk->returnID = curChunk->returnID;
            completeChunk->statements = std::vector<const Statement*>(curChunk->statements.begin(), curChunk->statements.begin() + i);
            finalChunks[completeChunk->id] = completeChunk;
        }
    }

    return renderChunks(finalChunks, scriptStmt->Name.Value, scriptStmt->Scope == GLOBAL, textLabels);
}

static conditionDestination createConditionDestination(int destinationChunk, const OperatorExpression* operatorExpression)
{
    conditionDestination newConditionDestination;
    newConditionDestination.id = destinationChunk;
    newConditionDestination.operatorExpression = operatorExpression;
    return newConditionDestination;
}

static std::tuple<std::vector<std::shared_ptr<chunk>>, std::shared_ptr<jump>> createIfStatementChunks(const IfStatement* stmt, int i, chunk* curChunk, std::vector<std::shared_ptr<chunk>> remainingChunks, int& chunkCounter)
{
    int returnID = 0;
    std::tie(remainingChunks, returnID) = curChunk->splitChunkForBranch(i, chunkCounter, remainingChunks);

    chunkCounter++;
    auto consequenceChunk = std::make_shared<chunk>();
    consequenceChunk->id = chunkCounter;
    consequenceChunk->returnID = returnID;
    consequenceChunk->statements = statementPointers(stmt->Consequence->Body->Statements);
    remainingChunks.push_back(consequenceChunk);

    std::vector<std::shared_ptr<chunk>> elifChunks;
    for (const std::unique_ptr<ConditionExpression>& elifStmt : stmt->ElifConsequences) {
        chunkCounter++;
        auto elifChunk = std::make_shared<chunk>();
        elifChunk->id = chunkCounter;
        elifChunk->returnID = returnID;
        elifChunk->statements = statementPointers(elifStmt->Body->Statements);
        remainingChunks.push_back(elifChunk);
        elifChunks.push_back(elifChunk);
    }

    std::shared_ptr<chunk> elseChunk;
    if (stmt->ElseConsequence != nullptr) {
        chunkCounter++;
        elseChunk = std::make_shared<chunk>();
        elseChunk->id = chunkCounter;
        elseChunk->returnID = returnID;
        elseChunk->statements = statementPointers(stmt->ElseConsequence->Statements);
        remainingChunks.push_back(elseChunk);
    }

    // Stitch together the return ids for the cascading if statements in reverse order.
    int prevElifEntryID = -1;
    if (!elifChunks.empty()) {
        for (int i = int(elifChunks.size()) - 1; i >= 0; i--) {
            if (i == int(elifChunks.size()) - 1) {
                if (elseChunk != nullptr) {
                    std::tie(remainingChunks, std::ignore, prevElifEntryID) = splitBooleanExpressionChunks(stmt->ElifConsequences[i]->Expression.get(), chunkCounter, elifChunks[i]->id, elseChunk->id, remainingChunks, -1);
                } else {
                    std::tie(remainingChunks, std::ignore, prevElifEntryID) = splitBooleanExpressionChunks(stmt->ElifConsequences[i]->Expression.get(), chunkCounter, elifChunks[i]->id, returnID, remainingChunks, -1);
                }
            } else {
                std::tie(remainingChunks, std::ignore, prevElifEntryID) = splitBooleanExpressionChunks(stmt->ElifConsequences[i]->Expression.get(), chunkCounter, elifChunks[i]->id, prevElifEntryID, remainingChunks, -1);
            }
        }
    }

    int initialEntryChunkID = 0;
    if (!elifChunks.empty()) {
        std::tie(remainingChunks, std::ignore, initialEntryChunkID) = splitBooleanExpressionChunks(stmt->Consequence->Expression.get(), chunkCounter, consequenceChunk->id, prevElifEntryID, remainingChunks, -1);
    } else if (elseChunk != nullptr) {
        std::tie(remainingChunks, std::ignore, initialEntryChunkID) = splitBooleanExpressionChunks(stmt->Consequence->Expression.get(), chunkCounter, consequenceChunk->id, elseChunk->id, remainingChunks, -1);
    } else {
        std::tie(remainingChunks, std::ignore, initialEntryChunkID) = splitBooleanExpressionChunks(stmt->Consequence->Expression.get(), chunkCounter, consequenceChunk->id, returnID, remainingChunks, -1);
    }

    auto newJump = std::make_shared<jump>();
    newJump->destChunkID = initialEntryChunkID;
    return {remainingChunks, newJump};
}

static std::tuple<std::vector<std::shared_ptr<chunk>>, std::shared_ptr<chunk>, int> splitBooleanExpressionChunks(const BooleanExpression* expression, int& chunkCounter, int successChunkID, int failureChunkID, std::vector<std::shared_ptr<chunk>> remainingChunks, int firstID)
{
    if (auto* operatorExpression = dynamic_cast<const OperatorExpression*>(expression)) {
        conditionDestination dest = createConditionDestination(successChunkID, operatorExpression);
        chunkCounter++;
        auto newChunk = std::make_shared<chunk>();
        newChunk->id = chunkCounter;
        auto newLeafExpressionBranch = std::make_shared<leafExpressionBranch>();
        newLeafExpressionBranch->truthyDest = dest;
        newLeafExpressionBranch->falseyReturnID = failureChunkID;
        newLeafExpressionBranch->preambleStatement = operatorExpression->PreambleStatement.get();
        newChunk->branchBehavior = newLeafExpressionBranch;
        remainingChunks.push_back(newChunk);
        if (firstID == -1) {
            firstID = newChunk->id;
        }
        return {remainingChunks, newChunk, firstID};
    }

    if (auto* binaryExpression = dynamic_cast<const BinaryExpression*>(expression)) {
        if (binaryExpression->Operator == AND) {
            chunkCounter++;
            auto successChunk = std::make_shared<chunk>();
            successChunk->id = chunkCounter;
            std::shared_ptr<chunk> linkChunk;
            std::shared_ptr<chunk> leftLink;
            std::tie(remainingChunks, leftLink, firstID) = splitBooleanExpressionChunks(binaryExpression->Left.get(), chunkCounter, successChunk->id, failureChunkID, remainingChunks, firstID);
            std::tie(remainingChunks, linkChunk, firstID) = splitBooleanExpressionChunks(binaryExpression->Right.get(), chunkCounter, successChunkID, failureChunkID, remainingChunks, firstID);
            auto newJump = std::make_shared<jump>();
            newJump->destChunkID = linkChunk->id;
            successChunk->branchBehavior = newJump;
            remainingChunks.push_back(successChunk);
            return {remainingChunks, leftLink, firstID};
        } else if (binaryExpression->Operator == OR) {
            chunkCounter++;
            auto failChunk = std::make_shared<chunk>();
            failChunk->id = chunkCounter;
            std::shared_ptr<chunk> linkChunk;
            std::shared_ptr<chunk> leftLink;
            std::tie(remainingChunks, leftLink, firstID) = splitBooleanExpressionChunks(binaryExpression->Left.get(), chunkCounter, successChunkID, failChunk->id, remainingChunks, firstID);
            std::tie(remainingChunks, linkChunk, firstID) = splitBooleanExpressionChunks(binaryExpression->Right.get(), chunkCounter, successChunkID, failureChunkID, remainingChunks, firstID);
            auto newJump = std::make_shared<jump>();
            newJump->destChunkID = linkChunk->id;
            failChunk->branchBehavior = newJump;
            remainingChunks.push_back(failChunk);
            return {remainingChunks, leftLink, firstID};
        }
    }

    return {remainingChunks, nullptr, firstID};
}

static std::tuple<std::vector<std::shared_ptr<chunk>>, std::shared_ptr<jump>, int> createWhileStatementChunks(const WhileStatement* stmt, int i, chunk* curChunk, std::vector<std::shared_ptr<chunk>> remainingChunks, int& chunkCounter)
{

    int returnID = 0;
    std::tie(remainingChunks, returnID) = curChunk->splitChunkForBranch(i, chunkCounter, remainingChunks);

    chunkCounter++;
    auto headerChunk = std::make_shared<chunk>();
    headerChunk->id = chunkCounter;
    headerChunk->returnID = returnID;

    chunkCounter++;
    auto consequenceChunk = std::make_shared<chunk>();
    consequenceChunk->id = chunkCounter;
    consequenceChunk->returnID = headerChunk->id;
    consequenceChunk->statements = statementPointers(stmt->Consequence->Body->Statements);

    if (stmt->Consequence->Expression == nullptr) {
        // Infinite while loop.
        auto newJump = std::make_shared<jump>();
        newJump->destChunkID = consequenceChunk->id;
        headerChunk->branchBehavior = newJump;
    } else {
        int entryChunkID = 0;
        std::tie(remainingChunks, std::ignore, entryChunkID) = splitBooleanExpressionChunks(stmt->Consequence->Expression.get(), chunkCounter, consequenceChunk->id, returnID, remainingChunks, -1);
        auto newJump = std::make_shared<jump>();
        newJump->destChunkID = entryChunkID;
        headerChunk->branchBehavior = newJump;
    }
    remainingChunks.push_back(consequenceChunk);
    remainingChunks.push_back(headerChunk);

    auto newJump = std::make_shared<jump>();
    newJump->destChunkID = headerChunk->id;
    return {remainingChunks, newJump, returnID};
}

static std::tuple<std::vector<std::shared_ptr<chunk>>, std::shared_ptr<jump>, int, int> createDoWhileStatementChunks(const DoWhileStatement* stmt, int i, chunk* curChunk, std::vector<std::shared_ptr<chunk>> remainingChunks, int& chunkCounter)
{
    int returnID = 0;
    std::tie(remainingChunks, returnID) = curChunk->splitChunkForBranch(i, chunkCounter, remainingChunks);

    chunkCounter++;
    auto headerChunk = std::make_shared<chunk>();
    headerChunk->id = chunkCounter;
    headerChunk->returnID = returnID;

    chunkCounter++;
    auto consequenceChunk = std::make_shared<chunk>();
    consequenceChunk->id = chunkCounter;
    consequenceChunk->returnID = headerChunk->id;
    consequenceChunk->statements = statementPointers(stmt->Consequence->Body->Statements);

    int entryChunkID = 0;
    std::tie(remainingChunks, std::ignore, entryChunkID) = splitBooleanExpressionChunks(stmt->Consequence->Expression.get(), chunkCounter, consequenceChunk->id, returnID, remainingChunks, -1);
    {
        auto newJump = std::make_shared<jump>();
        newJump->destChunkID = entryChunkID;
        headerChunk->branchBehavior = newJump;
    }
    remainingChunks.push_back(consequenceChunk);
    remainingChunks.push_back(headerChunk);

    auto newJump = std::make_shared<jump>();
    newJump->destChunkID = consequenceChunk->id;
    return {remainingChunks, newJump, returnID, headerChunk->id};
}

static std::tuple<std::vector<std::shared_ptr<chunk>>, std::shared_ptr<jump>, int> createSwitchStatementChunks(const SwitchStatement* stmt, int statementIndex, chunk* curChunk, std::vector<std::shared_ptr<chunk>> remainingChunks, int& chunkCounter)
{
    int returnID = 0;
    std::tie(remainingChunks, returnID) = curChunk->splitChunkForBranch(statementIndex, chunkCounter, remainingChunks);

    chunkCounter++;
    auto switchChunk = std::make_shared<chunk>();
    switchChunk->id = chunkCounter;
    switchChunk->returnID = returnID;
    remainingChunks.push_back(switchChunk);

    auto branchBehavior = std::make_shared<switchBranch>();
    branchBehavior->operand = stmt->Operand;
    std::vector<switchCaseBranch> branchCases;
    int i = 0;
    bool processedDefaultCase = false;
    int emptyCaseID = returnID;
    while (i < int(stmt->Cases.size())) {
        const SwitchCase* switchCase = stmt->Cases[i].get();
        int destChunkID = -1;
        if (!switchCase->Body->Statements.empty()) {
            chunkCounter++;
            auto caseChunk = std::make_shared<chunk>();
            caseChunk->id = chunkCounter;
            caseChunk->returnID = returnID;
            caseChunk->statements = statementPointers(switchCase->Body->Statements);
            remainingChunks.push_back(caseChunk);
            destChunkID = caseChunk->id;
            if (switchCase->IsDefault) {
                switchCaseBranch newSwitchCaseBranch;
                newSwitchCaseBranch.comparisonValue = stmt->DefaultCase->Value;
                newSwitchCaseBranch.destChunkID = caseChunk->id;
                branchBehavior->defaultCase = newSwitchCaseBranch;
                processedDefaultCase = true;
            }
        } else {
            // Scan forward for the shared case body.
            for (int j = i + 1; j < int(stmt->Cases.size()); j++) {
                if (!stmt->Cases[j]->Body->Statements.empty()) {
                    chunkCounter++;
                    auto caseChunk = std::make_shared<chunk>();
                    caseChunk->id = chunkCounter;
                    caseChunk->returnID = returnID;
                    caseChunk->statements = statementPointers(stmt->Cases[j]->Body->Statements);
                    remainingChunks.push_back(caseChunk);
                    destChunkID = caseChunk->id;
                    if (stmt->Cases[j]->IsDefault) {
                        switchCaseBranch newSwitchCaseBranch;
                        newSwitchCaseBranch.comparisonValue = stmt->DefaultCase->Value;
                        newSwitchCaseBranch.destChunkID = caseChunk->id;
                        branchBehavior->defaultCase = newSwitchCaseBranch;
                        processedDefaultCase = true;
                    }

                    // Apply this chunk body to all of the previous shared cases.
                    while (i < j) {
                        if (stmt->Cases[i]->IsDefault) {
                            // Go adds the shared body to remainingChunks a second time here.
                            switchCaseBranch newSwitchCaseBranch;
                            newSwitchCaseBranch.comparisonValue = stmt->DefaultCase->Value;
                            newSwitchCaseBranch.destChunkID = destChunkID;
                            branchBehavior->defaultCase = newSwitchCaseBranch;
                            processedDefaultCase = true;
                        } else {
                            switchCaseBranch newSwitchCaseBranch;
                            newSwitchCaseBranch.comparisonValue = stmt->Cases[i]->Value;
                            newSwitchCaseBranch.destChunkID = destChunkID;
                            branchCases.push_back(newSwitchCaseBranch);
                        }
                        i++;
                    }
                    break;
                }
            }
        }
        if (destChunkID == -1) {
            // If we're here, it means that there was no body for the last case(s).
            // This is syntactically fine, but if there are no other switch cases with
            // bodies, we want to completely omit even rendering the switch statement because
            // it's a no-op. By early-returning here, we avoid adding the switch branchBehavior,
            // which will result in the switch not being rendered in the output.
            // Go also returns here when there is a default case, which drops its body.
            if (branchCases.empty() && !processedDefaultCase) {
                auto newJump = std::make_shared<jump>();
                newJump->destChunkID = switchChunk->id;
                return {remainingChunks, newJump, returnID};
            }
            if (processedDefaultCase) {
                // Go leaves this case out, so its value runs the default case.
                if (emptyCaseID == -1) {
                    chunkCounter++;
                    auto caseChunk = std::make_shared<chunk>();
                    caseChunk->id = chunkCounter;
                    caseChunk->returnID = returnID;
                    remainingChunks.push_back(caseChunk);
                    emptyCaseID = caseChunk->id;
                }
                switchCaseBranch newSwitchCaseBranch;
                newSwitchCaseBranch.comparisonValue = stmt->Cases[i]->Value;
                newSwitchCaseBranch.destChunkID = emptyCaseID;
                branchCases.push_back(newSwitchCaseBranch);
            }
        } else if (!stmt->Cases[i]->IsDefault) {
            switchCaseBranch newSwitchCaseBranch;
            newSwitchCaseBranch.comparisonValue = stmt->Cases[i]->Value;
            newSwitchCaseBranch.destChunkID = destChunkID;
            branchCases.push_back(newSwitchCaseBranch);
        }
        i++;
    }

    branchBehavior->cases = branchCases;
    if (!processedDefaultCase) {
        branchBehavior->destChunkID = returnID;
    }
    switchChunk->branchBehavior = branchBehavior;
    auto newJump = std::make_shared<jump>();
    newJump->destChunkID = switchChunk->id;
    return {remainingChunks, newJump, returnID};
}

// Throws a ParseError for the first label, in source order, that repeats an earlier label of
// the same script or clashes with one of the script's auto-generated movement labels. Labels
// of other top-level statements are left to the assembler, as in Go.
static void checkScriptLabels(const std::map<int, std::shared_ptr<chunk>>& chunks, const std::string& scriptName, const Program* program)
{
    std::vector<const LabelStatement*> labelStmts;
    for (const auto& [k, curChunk] : chunks) {
        for (const Statement* stmt : curChunk->statements) {
            if (auto* labelStmt = dynamic_cast<const LabelStatement*>(stmt)) {
                labelStmts.push_back(labelStmt);
            }
        }
    }
    if (labelStmts.empty()) {
        return;
    }
    std::sort(labelStmts.begin(), labelStmts.end(), [](const LabelStatement* a, const LabelStatement* b) {
        return std::tie(a->Token.LineNumber, a->Token.StartCharIndex) < std::tie(b->Token.LineNumber, b->Token.StartCharIndex);
    });

    std::set<std::string> movementLabels;
    for (const std::unique_ptr<Statement>& stmt : program->TopLevelStatements) {
        auto* movementStmt = dynamic_cast<const MovementStatement*>(stmt.get());
        if (movementStmt != nullptr && movementStmt->Token.Type != MOVEMENT) {
            const std::string& name = movementStmt->Name.Value;
            if (name.substr(0, name.rfind("_Movement_")) == scriptName) {
                movementLabels.insert(name);
            }
        }
    }

    std::set<std::string> userLabels;
    for (const LabelStatement* labelStmt : labelStmts) {
        const std::string& name = labelStmt->Name.Value;
        if (movementLabels.count(name) > 0) {
            throw NewParseError(labelStmt->Token, fmtSprintf("duplicate movement label '%s'. Choose a unique label that won't clash with the auto-generated movement labels", name.c_str()));
        }
        if (!userLabels.insert(name).second) {
            throw NewParseError(labelStmt->Token, fmtSprintf("duplicate script label '%s'. Choose a unique label that won't clash with the auto-generated script labels", name.c_str()));
        }
    }
}

std::string Emitter::renderChunks(const std::map<int, std::shared_ptr<chunk>>& chunks, const std::string& scriptName, bool isGlobal, const std::set<std::string>& textLabels) const
{
    // Get sorted list of final chunk ids.
    std::vector<int> chunkIDs;
    if (optimize) {
        chunkIDs = optimizeChunkOrder(chunks);
    } else {
        for (const auto& [k, curChunk] : chunks) {
            chunkIDs.push_back(k);
        }
        std::sort(chunkIDs.begin(), chunkIDs.end());
    }

    // Build a collection of chunk labels for error-reporting purposes.
    std::set<std::string> chunkLabels;
    for (const auto& [k, curChunk] : chunks) {
        chunkLabels.insert(curChunk->getLabel(scriptName));
    }

    // First, render the bodies of each chunk. We'll
    // render the actual chunk labels after, since there is
    // an opportunity to skip renering unnecessary labels.
    int nextChunkID = 0;
    std::map<int, std::string> chunkBodies;
    std::map<int, bool> jumpChunks;
    auto registerJumpChunk = [&](int chunkID) {
        jumpChunks[chunkID] = true;
    };
    for (int i = 0; i < int(chunkIDs.size()); i++) {
        int chunkID = chunkIDs[i];
        std::string& sb = chunkBodies[chunkID];
        if (i < int(chunkIDs.size()) - 1) {
            nextChunkID = chunkIDs[i + 1];
        } else {
            nextChunkID = -1;
        }
        const chunk* curChunk = chunks.at(chunkID).get();
        curChunk->renderStatements(sb, chunkLabels, textLabels, enableLineMarkers, inputFilepath);
        bool isFallThrough = curChunk->renderBranching(scriptName, sb, nextChunkID, registerJumpChunk, enableLineMarkers, inputFilepath);
        if (!isFallThrough) {
            sb += "\n";
        }
    }
    // Go only checks a label against the script's chunk labels and the texts.
    checkScriptLabels(chunks, scriptName, program);

    // Render the labels of each chunk, followed by its body.
    // A label doesn't need to be rendered if nothing ever jumps
    // to it.
    std::string sb;
    for (int chunkID : chunkIDs) {
        const chunk* curChunk = chunks.at(chunkID).get();
        if (chunkID == 0 || jumpChunks[chunkID]) {
            curChunk->renderLabel(scriptName, isGlobal, sb);
        }
        sb += chunkBodies.at(chunkID);
    }

    return sb;
}

// Reorders chunks to take advantage of fall-throughs, rather than using
// unncessary wasteful "goto" commands.
static std::vector<int> optimizeChunkOrder(const std::map<int, std::shared_ptr<chunk>>& chunks)
{
    std::map<int, bool> unvisited;
    for (const auto& [k, curChunk] : chunks) {
        unvisited[k] = true;
    }

    std::vector<int> chunkIDs;
    if (chunks.empty()) {
        return chunkIDs;
    }

    chunkIDs.push_back(0);
    unvisited.erase(0);
    int i = 1;
    while (chunkIDs.size() < chunks.size()) {
        const chunk* curChunk = chunks.at(chunkIDs[chunkIDs.size() - 1]).get();
        int nextChunkID = 0;
        if (curChunk->branchBehavior != nullptr) {
            nextChunkID = curChunk->branchBehavior->getTailChunkID();
        } else {
            nextChunkID = curChunk->returnID;
        }

        if (nextChunkID != -1) {
            if (unvisited.count(nextChunkID) > 0) {
                chunkIDs.push_back(nextChunkID);
                unvisited.erase(nextChunkID);
                continue;
            }
        }

        // Choose random unvisited chunk for the next one.
        while (i < int(chunks.size())) {
            if (unvisited.count(i) > 0) {
                chunkIDs.push_back(i);
                unvisited.erase(i);
                break;
            }
            i++;
        }
    }
    return chunkIDs;
}

static bool shouldEmitLineMarkers(bool enableLineMarkers, const std::string& inputFilepath)
{
    return enableLineMarkers && !inputFilepath.empty();
}

static void emitLineMarker(std::string& sb, int lineNumber, const std::string& inputFilepath)
{
    sb += fmtSprintf("# %d \"%s\"\n", lineNumber, stringsReplaceAll(inputFilepath, "\\", "\\\\").c_str());
}

void tryEmitLineMarker(std::string& sb, const Token& tok, bool enableLineMarkers, const std::string& inputFilepath)
{
    if (!shouldEmitLineMarkers(enableLineMarkers, inputFilepath)) {
        return;
    }
    emitLineMarker(sb, tok.LineNumber, inputFilepath);
}

std::string Emitter::emitText(const Text& text) const
{
    std::string sb;
    if (text.IsGlobal) {
        sb += fmtSprintf("%s::\n", text.Name.c_str());
    } else {
        sb += fmtSprintf("%s:\n", text.Name.c_str());
    }
    tryEmitLineMarker(sb, text.Token, enableLineMarkers, inputFilepath);
    std::vector<std::string> lines = stringsSplit(text.Value, "\n");
    for (const std::string& line : lines) {
        std::string directive = "string";
        if (!text.StringType.empty()) {
            directive = text.StringType;
        }
        sb += fmtSprintf("\t.%s \"%s\"\n", directive.c_str(), line.c_str());
    }
    return sb;
}

std::string Emitter::emitRawStatement(const RawStatement* rawStmt) const
{
    std::string sb;
    if (shouldEmitLineMarkers(enableLineMarkers, inputFilepath)) {
        std::vector<std::string> lines = stringsSplit(rawStmt->Value, "\n");
        for (int i = 0; i < int(lines.size()); i++) {
            const std::string& line = lines[i];
            emitLineMarker(sb, rawStmt->Token.LineNumber + i, inputFilepath);
            sb += fmtSprintf("%s\n", line.c_str());
        }
    } else {
        sb += fmtSprintf("%s\n", rawStmt->Value.c_str());
    }
    return sb;
}

std::string Emitter::emitMovementStatement(const MovementStatement* movementStmt) const
{
    std::string terminator = "step_end";
    std::string sb;
    tryEmitLineMarker(sb, movementStmt->Token, enableLineMarkers, inputFilepath);
    if (movementStmt->Scope == GLOBAL) {
        sb += fmtSprintf("%s::\n", movementStmt->Name.Value.c_str());
    } else {
        sb += fmtSprintf("%s:\n", movementStmt->Name.Value.c_str());
    }
    for (const Token& cmd : movementStmt->MovementCommands) {
        tryEmitLineMarker(sb, cmd, enableLineMarkers, inputFilepath);
        sb += fmtSprintf("\t%s\n", cmd.Literal.c_str());
        if (cmd.Literal == terminator) {
            return sb;
        }
    }
    sb += fmtSprintf("\t%s\n", terminator.c_str());
    return sb;
}

std::string Emitter::emitMartStatement(const MartStatement* martStmt) const
{
    std::string terminator = "ITEM_NONE";
    std::string sb;
    sb += "\t.align 2\n";
    tryEmitLineMarker(sb, martStmt->Token, enableLineMarkers, inputFilepath);
    if (martStmt->Scope == GLOBAL) {
        sb += fmtSprintf("%s::\n", martStmt->Name.Value.c_str());
    } else {
        sb += fmtSprintf("%s:\n", martStmt->Name.Value.c_str());
    }
    for (int i = 0; i < int(martStmt->Items.size()); i++) {
        const std::string& item = martStmt->Items[i];
        if (item == terminator) {
            break;
        }
        tryEmitLineMarker(sb, martStmt->TokenItems[i], enableLineMarkers, inputFilepath);
        sb += fmtSprintf("\t.2byte %s\n", item.c_str());
    }
    sb += fmtSprintf("\t.2byte %s\n", terminator.c_str());
    return sb;
}

}  // namespace poryscript
