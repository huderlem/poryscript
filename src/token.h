#pragma once

#include <string>
#include <vector>

namespace poryscript {

// Type distinguishes between different types of tokens in the Poryscript lexer.
using Type = std::string;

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
    poryscript::Type Type;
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

// Token types
static const Type ILLEGAL = "ILLEGAL";
static const Type EOF_TOKEN = "EOF";

// Identifiers and literals
static const Type IDENT = "IDENT";
static const Type INT = "INT";
static const Type STRING = "STRING";
static const Type AUTOSTRING = "AUTOSTRING";
static const Type RAWSTRING = "RAWSTRING";
static const Type STRINGTYPE = "STRINGTYPE";

// Operators
static const Type ASSIGN = "=";
static const Type EQ = "==";
static const Type NEQ = "!=";
static const Type LT = "<";
static const Type GT = ">";
static const Type LTE = "<=";
static const Type GTE = ">=";
static const Type AND = "&&";
static const Type OR = "||";
static const Type NOT = "!";
static const Type MUL = "*";

// Delimeters
static const Type COMMA = ",";
static const Type COLON = ":";

static const Type LPAREN = "(";
static const Type RPAREN = ")";
static const Type LBRACE = "{";
static const Type RBRACE = "}";
static const Type LBRACKET = "[";
static const Type RBRACKET = "]";

// Keywords
static const Type SCRIPT = "SCRIPT";
static const Type RAW = "RAW";
static const Type TEXT = "TEXT";
static const Type MOVEMENT = "MOVEMENT";
static const Type MART = "MART";
static const Type MAPSCRIPTS = "MAPSCRIPTS";
static const Type FORMAT = "FORMAT";
static const Type VAR = "VAR";
static const Type FLAG = "FLAG";
static const Type DEFEATED = "DEFEATED";
static const Type TRUE = "TRUE";
static const Type FALSE = "FALSE";
static const Type IF = "IF";
static const Type ELSE = "ELSE";
static const Type ELSEIF = "ELSEIF";
static const Type DO = "DO";
static const Type WHILE = "WHILE";
static const Type BREAK = "BREAK";
static const Type CONTINUE = "CONTINUE";
static const Type SWITCH = "SWITCH";
static const Type CASE = "CASE";
static const Type DEFAULT = "DEFAULT";
static const Type GLOBAL = "GLOBAL";
static const Type LOCAL = "LOCAL";
static const Type PORYSWITCH = "PORYSWITCH";
static const Type CONST = "CONST";
static const Type VALUE = "VALUE";
static const Type MOVES = "MOVES";

// If statement comparison types
static const Type CMPVAR = "CMPVAR";
static const Type CMPFLAG = "CMPFLAG";

// GetIdentType looks up the token type for the given identifier
Type GetIdentType(const std::string& ident);

// IsStringLikeToken checks if the given token is string-like.
// There are situations where the parser doesn't care if it's dealing
// with an AUTOSTRING vs. a regular STRING--so this if for convenience.
bool IsStringLikeToken(const Type& tokenType);

}  // namespace poryscript
