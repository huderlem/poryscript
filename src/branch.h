#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ast.h"
#include "token.h"

namespace poryscript {

// Interface that manages chunk branching behavior.
struct brancher {
    virtual ~brancher() = default;
    virtual bool renderBranchConditions(std::string& sb, const std::string& scriptName, int nextChunkID, const std::function<void(int)>& registerJumpChunk, bool enableLineMarkers, const std::string& inputFilepath) const = 0;
    virtual int getTailChunkID() const = 0;
};

// Helper types for keeping track of script chunk branching logic.
struct conditionDestination {
    int id = 0;
    const OperatorExpression* operatorExpression = nullptr;
};

// Represents the initial jump to a loop or comparison chunk.
struct jump : brancher {
    int destChunkID = 0;

    // Satisfies brancher interface.
    bool renderBranchConditions(std::string& sb, const std::string& scriptName, int nextChunkID, const std::function<void(int)>& registerJumpChunk, bool enableLineMarkers, const std::string& inputFilepath) const override;

    // Satisfies brancher interface.
    int getTailChunkID() const override;
};

// Represents a break statement, where it branches to after its loop scope.
struct breakContext : brancher {
    int destChunkID = 0;

    // Satisfies brancher interface.
    bool renderBranchConditions(std::string& sb, const std::string& scriptName, int nextChunkID, const std::function<void(int)>& registerJumpChunk, bool enableLineMarkers, const std::string& inputFilepath) const override;

    // Satisfies brancher interface.
    int getTailChunkID() const override;
};

// Represents a leaf expression of a compound boolean expression.
struct leafExpressionBranch : brancher {
    conditionDestination truthyDest;
    int falseyReturnID = 0;
    const CommandStatement* preambleStatement = nullptr;

    // Satisfies brancher interface.
    bool renderBranchConditions(std::string& sb, const std::string& scriptName, int nextChunkID, const std::function<void(int)>& registerJumpChunk, bool enableLineMarkers, const std::string& inputFilepath) const override;

    // Satisfies brancher interface.
    int getTailChunkID() const override;
};

struct switchCaseBranch {
    Token comparisonValue;
    int destChunkID = 0;
};

// Represents the a switch statement branch behavior.
struct switchBranch : brancher {
    Token operand;
    std::vector<switchCaseBranch> cases;
    std::optional<switchCaseBranch> defaultCase;
    int destChunkID = 0;

    // Satisfies brancher interface.
    bool renderBranchConditions(std::string& sb, const std::string& scriptName, int nextChunkID, const std::function<void(int)>& registerJumpChunk, bool enableLineMarkers, const std::string& inputFilepath) const override;

    // Satisfies brancher interface.
    int getTailChunkID() const override;
};

}  // namespace poryscript
