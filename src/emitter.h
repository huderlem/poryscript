#pragma once

#include <map>
#include <memory>
#include <set>
#include <string>

#include "ast.h"
#include "chunk.h"
#include "token.h"

namespace poryscript {

// Emitter is responsible for transforming a parsed Poryscript program into
// the target assembler bytecode script.
struct Emitter {
    const Program* program = nullptr;
    bool optimize = false;
    bool enableLineMarkers = false;
    std::string inputFilepath;  // as line markers print it, with its backslashes escaped

    // New creates a new Poryscript program emitter.
    Emitter(const Program* program, bool optimize, bool enableLineMarkers, const std::string& inputFilepath);

    // Emit the target assembler bytecode script.
    std::string Emit() const;

    std::string emitMapScriptStatement(const MapScriptsStatement* mapScriptStmt, const std::set<std::string>& textLabels, const std::set<std::string>& movementLabels) const;
    std::string emitScriptStatement(const ScriptStatement* scriptStmt, const std::set<std::string>& textLabels, const std::set<std::string>& movementLabels) const;
    std::string renderChunks(const std::map<int, std::shared_ptr<chunk>>& chunks, const std::string& scriptName, bool isGlobal, const std::set<std::string>& textLabels, const std::set<std::string>& movementLabels) const;
    std::string emitText(const Text& text) const;
    std::string emitRawStatement(const RawStatement* rawStmt) const;
    std::string emitMovementStatement(const MovementStatement* movementStmt) const;
    std::string emitMartStatement(const MartStatement* martStmt) const;
};

// Internal to the emitter package.
void tryEmitLineMarker(std::string& sb, const Token& tok, bool enableLineMarkers, const std::string& inputFilepath);

}  // namespace poryscript
