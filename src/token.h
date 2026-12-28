#pragma once

#include <string>
#include <vector>

namespace poryscript {

// Type distinguishes between different types of tokens in the Poryscript lexer.
enum Type {
    ILLEGAL,
    EOF_TOKEN,

    // Identifiers and literals
    IDENT,
    INT,
    STRING,
    AUTOSTRING,
    RAWSTRING,
    STRINGTYPE,

    // Operators
    ASSIGN,
    EQ,
    NEQ,
    LT,
    GT,
    LTE,
    GTE,
    AND,
    OR,
    NOT,
    MUL,

    // Delimeters
    COMMA,
    COLON,

    LPAREN,
    RPAREN,
    LBRACE,
    RBRACE,
    LBRACKET,
    RBRACKET,

    // Keywords
    SCRIPT,
    RAW,
    TEXT,
    MOVEMENT,
    MART,
    MAPSCRIPTS,
    FORMAT,
    VAR,
    FLAG,
    DEFEATED,
    TRUE,
    FALSE,
    IF,
    ELSE,
    ELSEIF,
    DO,
    WHILE,
    BREAK,
    CONTINUE,
    SWITCH,
    CASE,
    DEFAULT,
    GLOBAL,
    LOCAL,
    PORYSWITCH,
    CONST,
    VALUE,
    MOVES,

    // If statement comparison types
    CMPVAR,
    CMPFLAG,
};

// SourceLinePosition records the source location of a single logical line
// within a multi-line or AUTOSTRING literal.
struct SourceLinePosition {
    int Line = 0;
    int StartChar = 0;
    int StartUtf8Char = 0;
    int EndChar = 0;
    int EndUtf8Char = 0;
};

// Token represents a single token in the Poryscript lexer.
struct Token {
    poryscript::Type Type = ILLEGAL;
    std::string Literal;
    int LineNumber = 0;
    int StartCharIndex = 0;
    int StartUtf8CharIndex = 0;
    int EndLineNumber = 0;
    int EndCharIndex = 0;
    int EndUtf8CharIndex = 0;
    // OriginalLines maps each logical line index in a string literal back
    // to its source position. Populated for AUTOSTRING and multi-segment
    // string tokens.
    std::vector<SourceLinePosition> OriginalLines;
};

// GetIdentType looks up the token type for the given identifier
Type GetIdentType(const std::string& ident);

// IsStringLikeToken checks if the given token is string-like.
// There are situations where the parser doesn't care if it's dealing
// with an AUTOSTRING vs. a regular STRING--so this if for convenience.
bool IsStringLikeToken(Type tokenType);

// TypeName returns the text of a token type for messages, such as "IDENT" or "==".
std::string TypeName(Type tokenType);

}  // namespace poryscript
