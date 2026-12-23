#include "lexer.h"

#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "goutil.h"
#include "token.h"

namespace poryscript {

static Token newSingleCharToken(const Type& tokenType, char32_t ch, int lineNumber, int charNumber, int utf8CharNumber);
static bool isLetter(char32_t ch);
static bool isHexDigit(char32_t ch);

Lexer::Lexer(const std::string& input)
    : input(input), lineNumber(1)
{
    readChar();
}

void Lexer::readChar()
{
    char32_t prevCh = ch;
    int charSize = 0;
    char32_t charRune = 0;
    if (readPosition < int(input.size())) {
        std::tie(charRune, charSize) = utf8DecodeRuneInString(input, readPosition);
        if (charRune == utf8RuneError) {
            throw std::runtime_error(fmtSprintf("Unable to parse invalid UTF-8 character on line %d and character %d", lineNumber, charNumber));
        }
    }
    ch = charRune;
    position = readPosition;
    readPosition += charSize;
    prevCharNumber = charNumber;
    prevUtf8CharNumber = utf8CharNumber;
    charNumber += charSize;
    if (charSize > 0) {
        utf8CharNumber++;
    }
    if (prevCh == U'\n') {
        lineNumber++;
        prevCharNumber = 0;
        prevUtf8CharNumber = 0;
        charNumber = charSize;
        // Count the character just read, unless this is the end of the input.
        utf8CharNumber = 0;
        if (charSize > 0) {
            utf8CharNumber = 1;
        }
    }
}

char32_t Lexer::peekChar() const
{
    if (readPosition >= int(input.size())) {
        return 0;
    }
    char32_t r = 0;
    std::tie(r, std::ignore) = utf8DecodeRuneInString(input, readPosition);
    if (r == utf8RuneError) {
        return 0;
    }
    return r;
}

Token Lexer::NextToken()
{
    Token tok;

    // Return the next queued token, if there is one.
    // Tokens can be queued if there are tokens that rely
    // ok look-ahead functionality to determine their type.
    if (!queuedTokens.empty()) {
        tok = queuedTokens[0];
        queuedTokens.erase(queuedTokens.begin());
        return tok;
    }

    skipWhitespaceAndComments();

    switch (this->ch) {
    case U'*':
        tok = newSingleCharToken(MUL, this->ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case U'=':
        if (peekChar() == U'=') {
            char32_t ch = this->ch;
            readChar();
            tok.Type = EQ;
            tok.Literal = stringFromRune(ch) + stringFromRune(this->ch);
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(ASSIGN, this->ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case U'!':
        if (peekChar() == U'=') {
            char32_t ch = this->ch;
            readChar();
            tok.Type = NEQ;
            tok.Literal = stringFromRune(ch) + stringFromRune(this->ch);
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(NOT, this->ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case U'<':
        if (peekChar() == U'=') {
            char32_t ch = this->ch;
            readChar();
            tok.Type = LTE;
            tok.Literal = stringFromRune(ch) + stringFromRune(this->ch);
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(LT, this->ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case U'>':
        if (peekChar() == U'=') {
            char32_t ch = this->ch;
            readChar();
            tok.Type = GTE;
            tok.Literal = stringFromRune(ch) + stringFromRune(this->ch);
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(GT, this->ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case U'&':
        if (peekChar() == U'&') {
            char32_t ch = this->ch;
            readChar();
            tok.Type = AND;
            tok.Literal = stringFromRune(ch) + stringFromRune(this->ch);
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(ILLEGAL, this->ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case U'|':
        if (peekChar() == U'|') {
            char32_t ch = this->ch;
            readChar();
            tok.Type = OR;
            tok.Literal = stringFromRune(ch) + stringFromRune(this->ch);
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(ILLEGAL, this->ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case U'(':
        tok = newSingleCharToken(LPAREN, this->ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case U')':
        tok = newSingleCharToken(RPAREN, this->ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case U'[':
        tok = newSingleCharToken(LBRACKET, this->ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case U']':
        tok = newSingleCharToken(RBRACKET, this->ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case U',':
        tok = newSingleCharToken(COMMA, this->ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case U':':
        tok = newSingleCharToken(COLON, this->ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case U'"':
        return readStringToken();
    case U'`':
        tok.StartCharIndex = charNumber - 1;
        tok.StartUtf8CharIndex = utf8CharNumber - 1;
        tok.LineNumber = lineNumber;
        tok.Literal = readRaw();
        tok.Type = RAWSTRING;
        tok.EndCharIndex = prevCharNumber;
        tok.EndUtf8CharIndex = prevUtf8CharNumber;
        tok.EndLineNumber = lineNumber;
        return tok;
    case U'{':
        tok = newSingleCharToken(LBRACE, this->ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case U'}':
        tok = newSingleCharToken(RBRACE, this->ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case U'0':
        if (peekChar() == U'x') {
            tok.StartCharIndex = charNumber - 1;
            tok.StartUtf8CharIndex = utf8CharNumber - 1;
            tok.Type = INT;
            tok.LineNumber = lineNumber;
            readChar();
            readChar();
            tok.Literal = "0x" + readHexNumber();
            tok.EndLineNumber = lineNumber;
            tok.EndCharIndex = prevCharNumber;
            tok.EndUtf8CharIndex = prevUtf8CharNumber;
            return tok;
        }

        tok.StartCharIndex = charNumber - 1;
        tok.StartUtf8CharIndex = utf8CharNumber - 1;
        tok.Type = INT;
        tok.LineNumber = lineNumber;
        tok.Literal = readNumber();
        tok.EndLineNumber = lineNumber;
        tok.EndCharIndex = prevCharNumber;
        tok.EndUtf8CharIndex = prevUtf8CharNumber;
        return tok;
    case 0:
        tok.StartCharIndex = charNumber;
        tok.StartUtf8CharIndex = utf8CharNumber;
        tok.Literal = "";
        tok.Type = EOF_TOKEN;
        tok.LineNumber = lineNumber;
        tok.EndLineNumber = lineNumber;
        tok.EndCharIndex = charNumber;
        tok.EndUtf8CharIndex = utf8CharNumber;
        break;
    default:
        if (isLetter(this->ch)) {
            tok.StartCharIndex = prevCharNumber;
            tok.StartUtf8CharIndex = prevUtf8CharNumber;
            tok.LineNumber = lineNumber;
            tok.Literal = readIdentifier();
            tok.Type = GetIdentType(tok.Literal);
            tok.EndLineNumber = lineNumber;
            tok.EndCharIndex = prevCharNumber;
            tok.EndUtf8CharIndex = prevUtf8CharNumber;
            // If the immediately-next character is the start of a
            // STRING token, then this is a STRINGTYPE token, instead
            // of an IDENT.
            if (this->ch == U'"') {
                Token nextToken = readStringToken();
                queuedTokens.push_back(nextToken);
                tok.Type = STRINGTYPE;
            }
            return tok;
        } else if (unicodeIsDigit(this->ch) || (this->ch == U'-' && unicodeIsDigit(peekChar()))) {
            tok.StartCharIndex = prevCharNumber;
            tok.StartUtf8CharIndex = prevUtf8CharNumber;
            tok.Type = INT;
            tok.LineNumber = lineNumber;
            if (this->ch == U'-') {
                readChar();
                tok.Literal = "-" + readNumber();
            } else {
                tok.Literal = readNumber();
            }
            tok.EndLineNumber = lineNumber;
            tok.EndCharIndex = prevCharNumber;
            tok.EndUtf8CharIndex = prevUtf8CharNumber;
            return tok;
        }
        tok = newSingleCharToken(ILLEGAL, this->ch, lineNumber, charNumber, utf8CharNumber);
        break;
    }

    readChar();
    return tok;
}

Token Lexer::readStringToken()
{
    Token t;
    bool isAutoString = false;
    t.StartCharIndex = prevCharNumber;
    t.StartUtf8CharIndex = prevUtf8CharNumber;
    t.LineNumber = lineNumber;
    std::tie(t.Literal, t.EndLineNumber, t.EndCharIndex, t.EndUtf8CharIndex, isAutoString, t.OriginalLines) = readString();
    t.Type = STRING;
    if (isAutoString) {
        t.Type = AUTOSTRING;
    }
    return t;
}

void Lexer::skipWhitespace()
{
    while (ch == U' ' || ch == U'\t' || ch == U'\n' || ch == U'\r') {
        readChar();
    }
}

void Lexer::skipWhitespaceAndComments()
{
    skipWhitespace();
    while (ch == U'#' || (ch == U'/' && peekChar() == U'/')) {
        skipToNextLine();
        skipWhitespace();
    }
}

void Lexer::skipToNextLine()
{
    while (ch != U'\n' && ch != 0) {
        readChar();
    }
    readChar();
}

static Token newSingleCharToken(const Type& tokenType, char32_t ch, int lineNumber, int charNumber, int utf8CharNumber)
{
    Token newToken;
    newToken.Type = tokenType;
    newToken.Literal = stringFromRune(ch);
    newToken.LineNumber = lineNumber;
    newToken.EndLineNumber = lineNumber;
    newToken.StartCharIndex = charNumber - 1;
    newToken.StartUtf8CharIndex = utf8CharNumber - 1;
    newToken.EndCharIndex = charNumber;
    newToken.EndUtf8CharIndex = utf8CharNumber;
    return newToken;
}

std::string Lexer::readIdentifier()
{
    int start = position;
    while (isLetter(ch) || (start != position && unicodeIsDigit(ch))) {
        readChar();
    }
    return input.substr(start, position - start);
}

std::tuple<std::string, int, int, int, bool, std::vector<SourceLinePosition>> Lexer::readString()
{
    std::string sb;
    int endLine = 0;
    int endChar = 0;
    int endUtf8Char = 0;
    std::vector<SourceLinePosition> linePositions;

    // Track state for auto-formatting multi-line strings
    bool isAutoString = false;
    bool newParagraph = true;

    // Per-line position tracking
    int curLineNum = 0;
    int curStartChar = 0;
    int curStartUtf8Char = 0;
    int curEndChar = 0;
    int curEndUtf8Char = 0;

    while (ch == U'"') {
        if (!sb.empty()) {
            sb += "\n";
        }
        // Record start of this logical line.
        curLineNum = lineNumber;
        readChar();
        curStartChar = prevCharNumber;
        curStartUtf8Char = prevUtf8CharNumber;
        curEndChar = curStartChar;
        curEndUtf8Char = curStartUtf8Char;

        while (ch != U'"' && ch != 0) {
            if (ch == U'\n' || ch == U'\r') {
                SourceLinePosition newSourceLinePosition;
                newSourceLinePosition.Line = curLineNum;
                newSourceLinePosition.StartChar = curStartChar;
                newSourceLinePosition.StartUtf8Char = curStartUtf8Char;
                newSourceLinePosition.EndChar = curEndChar;
                newSourceLinePosition.EndUtf8Char = curEndUtf8Char;
                linePositions.push_back(newSourceLinePosition);

                // Multi-line string: auto-format with \n, \l, \p
                // Count newlines to detect paragraph breaks
                // A blank line (whitespace-only line) counts as a paragraph break
                int newlineCount = 0;
                while (true) {
                    while (ch == U'\n' || ch == U'\r') {
                        if (ch == U'\n') {
                            newlineCount++;
                        }
                        readChar();
                    }
                    // Skip whitespace (indentation)
                    while (ch == U' ' || ch == U'\t') {
                        readChar();
                    }
                    // If we hit another newline after whitespace, continue counting
                    // (this handles blank lines with only whitespace)
                    if (ch == U'\n' || ch == U'\r') {
                        continue;
                    }
                    break;
                }

                if (ch == U'"' || ch == 0) {
                    break;
                }

                // Determine what escape sequence to insert
                isAutoString = true;
                if (newlineCount >= 2) {
                    sb += "\\p\n";
                    newParagraph = true;
                } else if (newParagraph) {
                    sb += "\\n\n";
                    newParagraph = false;
                } else {
                    sb += "\\l\n";
                }

                // Record start of new logical line.
                curLineNum = lineNumber;
                curStartChar = prevCharNumber;
                curStartUtf8Char = prevUtf8CharNumber;
                curEndChar = curStartChar;
                curEndUtf8Char = curStartUtf8Char;
                continue;
            }
            utf8AppendRune(sb, ch);
            curEndChar = charNumber;
            curEndUtf8Char = utf8CharNumber;
            readChar();
        }

        SourceLinePosition newSourceLinePosition;
        newSourceLinePosition.Line = curLineNum;
        newSourceLinePosition.StartChar = curStartChar;
        newSourceLinePosition.StartUtf8Char = curStartUtf8Char;
        newSourceLinePosition.EndChar = curEndChar;
        newSourceLinePosition.EndUtf8Char = curEndUtf8Char;
        linePositions.push_back(newSourceLinePosition);

        readChar();
        endLine = lineNumber;
        endChar = prevCharNumber;
        endUtf8Char = prevUtf8CharNumber;
        skipWhitespaceAndComments();
    }
    return {sb, endLine, endChar, endUtf8Char, isAutoString, linePositions};
}

std::string Lexer::readRaw()
{
    std::string sb;
    readChar();
    while (ch != U'`' && ch != 0) {
        utf8AppendRune(sb, ch);
        readChar();
    }
    readChar();
    return stringsTrimRightFunc(sb, unicodeIsSpace);
}

std::string Lexer::readNumber()
{
    int start = position;
    while (unicodeIsDigit(ch)) {
        readChar();
    }
    return input.substr(start, position - start);
}

std::string Lexer::readHexNumber()
{
    int start = position;
    while (isHexDigit(ch)) {
        readChar();
    }
    return input.substr(start, position - start);
}

static bool isLetter(char32_t ch)
{
    return unicodeIsLetter(ch) || ch == U'_';
}

static bool isHexDigit(char32_t ch)
{
    return (U'0' <= ch && ch <= U'9') || (U'a' <= ch && ch <= U'f') || (U'A' <= ch && ch <= U'F');
}

}  // namespace poryscript
