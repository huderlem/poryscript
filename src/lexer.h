#pragma once

#include <string>
#include <vector>

#include "token.h"

namespace poryscript {

// What readString reads: one or more adjacent quoted strings, joined
struct stringLiteral {
    std::string Literal;
    int EndLineNumber = 0;
    int EndCharIndex = 0;
    int EndUtf8CharIndex = 0;
    bool IsAutoString = false;  // whether a string spans several lines, and so is auto-formatted
    std::vector<SourceLinePosition> OriginalLines;
};

// Lexer produces tokens from a Poryscript file
struct Lexer {
    std::string input;
    int position = 0;                 // current position in input (points to current char)
    int readPosition = 0;             // current byte offset position in input (after current char)
    char ch = 0;                      // current byte under examination
    int lineNumber = 0;               // current line number
    int prevCharNumber = 0;           // char byte position of the previously-consumed character
    int charNumber = 0;               // current char byte position of the current line
    int prevUtf8CharNumber = 0;       // utf8 position of the previously-consumed character
    int utf8CharNumber = 0;           // current uff-8 char position of the current line
    std::vector<Token> queuedTokens;  // extra tokens that were read ahead of time

    // New initializes a new lexer for the given Poryscript file
    explicit Lexer(const std::string& input);

    void readChar();
    char peekChar() const;

    // NextToken builds the next token of the Poryscript file
    Token NextToken();

    Token readStringToken();
    void skipWhitespace();

    // skipWhitespaceAndComments advances past any whitespace and single-line
    // comments. Both '#' and '//' are valid comment styles.
    void skipWhitespaceAndComments();

    void skipToNextLine();
    std::string readIdentifier();
    stringLiteral readString();
    std::string readRaw();
    std::string readNumber();
    std::string readHexNumber();
};

}  // namespace poryscript
