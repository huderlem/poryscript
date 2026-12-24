#pragma once

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "ast.h"
#include "branch.h"

namespace poryscript {

// Represents a single chunk of script output. Each chunk has an associated label in
// the emitted bytecode output.
struct chunk {
    int id = 0;
    int returnID = 0;
    bool useEndTerminator = false;
    std::vector<const Statement*> statements;
    std::shared_ptr<brancher> branchBehavior;

    std::string getLabel(const std::string& scriptName) const;
    void renderLabel(const std::string& scriptName, bool isGlobal, std::string& sb) const;
    void renderStatements(std::string& sb, const std::set<std::string>& chunkLabels, const std::set<std::string>& textLabels, bool enableLineMarkers, const std::string& inputFilepath) const;
    bool renderBranching(const std::string& scriptName, std::string& sb, int nextChunkID, const std::function<void(int)>& registerJumpChunk, bool enableLineMarkers, const std::string& inputFilepath) const;
    std::string getTerminatorCommand() const;
    std::tuple<std::vector<std::shared_ptr<chunk>>, int> splitChunkForBranch(int statementIndex, int& chunkCounter, std::vector<std::shared_ptr<chunk>> remainingChunks);
    bool isLastStatement(int statementIndex) const;
    std::shared_ptr<chunk> createPostLogicChunk(int id, int lastStatementIndex) const;
};

// Internal to the emitter package.
std::string renderCommandStatement(const CommandStatement* commandStmt);

}  // namespace poryscript
