#include "lexer.h"

#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "goutil.h"
#include "token.h"

namespace poryscript {

static void checkUtf8(const std::string& input);
static Token newSingleCharToken(const Type& tokenType, char ch, int lineNumber, int charNumber, int utf8CharNumber);
static bool isLetter(char ch);
static int invisibleCharSize(const std::string& input, int position);
static bool isDigit(char ch);
static bool isHexDigit(char ch);

Lexer::Lexer(const std::string& input)
    : input(input), lineNumber(1)
{
    checkUtf8(input);
    readChar();
}

// Throws an error if input isn't valid UTF-8, such as a file saved as UTF-16. A
// U+FFFD is an error too, because editors put it where they couldn't read a character.
static void checkUtf8(const std::string& input)
{
    int lineNumber = 1;
    int lineStart = 0;
    int size = 0;
    for (int i = 0; i < int(input.size()); i += size) {
        char32_t r = 0;
        std::tie(r, size) = utf8DecodeRuneInString(input, i);
        if (r == utf8RuneError) {
            throw std::runtime_error(fmtSprintf("Unable to parse invalid UTF-8 character on line %d and character %d", lineNumber, i - lineStart));
        }
        if (r == '\n') {
            lineNumber++;
            lineStart = i + 1;
        }
    }
}

void Lexer::readChar()
{
    if (ch == '\n') {
        lineNumber++;
        charNumber = 0;
        utf8CharNumber = 0;
    }
    prevCharNumber = charNumber;
    prevUtf8CharNumber = utf8CharNumber;
    position = readPosition;
    ch = 0;
    if (readPosition < int(input.size())) {
        ch = input[readPosition];
        readPosition++;
        charNumber++;
        // Count characters, not the continuation bytes inside them.
        if ((ch & 0xC0) != 0x80) {
            utf8CharNumber++;
        }
    }
}

char Lexer::peekChar() const
{
    if (readPosition >= int(input.size())) {
        return 0;
    }
    return input[readPosition];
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

    switch (ch) {
    case '*':
        tok = newSingleCharToken(MUL, ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case '=':
        if (peekChar() == '=') {
            readChar();
            tok.Type = EQ;
            tok.Literal = "==";
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(ASSIGN, ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case '!':
        if (peekChar() == '=') {
            readChar();
            tok.Type = NEQ;
            tok.Literal = "!=";
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(NOT, ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case '<':
        if (peekChar() == '=') {
            readChar();
            tok.Type = LTE;
            tok.Literal = "<=";
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(LT, ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case '>':
        if (peekChar() == '=') {
            readChar();
            tok.Type = GTE;
            tok.Literal = ">=";
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(GT, ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case '&':
        if (peekChar() == '&') {
            readChar();
            tok.Type = AND;
            tok.Literal = "&&";
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(ILLEGAL, ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case '|':
        if (peekChar() == '|') {
            readChar();
            tok.Type = OR;
            tok.Literal = "||";
            tok.LineNumber = lineNumber;
            tok.EndLineNumber = lineNumber;
            tok.StartCharIndex = charNumber - 2;
            tok.StartUtf8CharIndex = utf8CharNumber - 2;
            tok.EndCharIndex = charNumber;
            tok.EndUtf8CharIndex = utf8CharNumber;
        } else {
            tok = newSingleCharToken(ILLEGAL, ch, lineNumber, charNumber, utf8CharNumber);
        }
        break;
    case '(':
        tok = newSingleCharToken(LPAREN, ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case ')':
        tok = newSingleCharToken(RPAREN, ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case '[':
        tok = newSingleCharToken(LBRACKET, ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case ']':
        tok = newSingleCharToken(RBRACKET, ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case ',':
        tok = newSingleCharToken(COMMA, ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case ':':
        tok = newSingleCharToken(COLON, ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case '"':
        return readStringToken();
    case '`':
        tok.StartCharIndex = charNumber - 1;
        tok.StartUtf8CharIndex = utf8CharNumber - 1;
        tok.LineNumber = lineNumber;
        tok.Literal = readRaw();
        tok.Type = RAWSTRING;
        tok.EndCharIndex = prevCharNumber;
        tok.EndUtf8CharIndex = prevUtf8CharNumber;
        tok.EndLineNumber = lineNumber;
        return tok;
    case '{':
        tok = newSingleCharToken(LBRACE, ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case '}':
        tok = newSingleCharToken(RBRACE, ch, lineNumber, charNumber, utf8CharNumber);
        break;
    case '0':
        if (peekChar() == 'x') {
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
        if (int size = invisibleCharSize(input, position); size > 0) {
            tok.StartCharIndex = prevCharNumber;
            tok.StartUtf8CharIndex = prevUtf8CharNumber;
            tok.Type = ILLEGAL;
            tok.LineNumber = lineNumber;
            tok.Literal = input.substr(position, size);
            for (int i = 0; i < size; i++) {
                readChar();
            }
            tok.EndLineNumber = lineNumber;
            tok.EndCharIndex = prevCharNumber;
            tok.EndUtf8CharIndex = prevUtf8CharNumber;
            return tok;
        } else if (isLetter(ch)) {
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
            if (ch == '"') {
                Token nextToken = readStringToken();
                queuedTokens.push_back(nextToken);
                tok.Type = STRINGTYPE;
            }
            return tok;
        } else if (isDigit(ch) || (ch == '-' && isDigit(peekChar()))) {
            tok.StartCharIndex = prevCharNumber;
            tok.StartUtf8CharIndex = prevUtf8CharNumber;
            tok.Type = INT;
            tok.LineNumber = lineNumber;
            if (ch == '-') {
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
        tok = newSingleCharToken(ILLEGAL, ch, lineNumber, charNumber, utf8CharNumber);
        break;
    }

    readChar();
    return tok;
}

Token Lexer::readStringToken()
{
    Token t;
    t.StartCharIndex = prevCharNumber;
    t.StartUtf8CharIndex = prevUtf8CharNumber;
    t.LineNumber = lineNumber;
    stringLiteral str = readString();
    t.Literal = str.Literal;
    t.EndLineNumber = str.EndLineNumber;
    t.EndCharIndex = str.EndCharIndex;
    t.EndUtf8CharIndex = str.EndUtf8CharIndex;
    t.OriginalLines = str.OriginalLines;
    t.Type = STRING;
    if (str.IsAutoString) {
        t.Type = AUTOSTRING;
    }
    return t;
}

void Lexer::skipWhitespace()
{
    while (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') {
        readChar();
    }
}

void Lexer::skipWhitespaceAndComments()
{
    skipWhitespace();
    while (ch == '#' || (ch == '/' && peekChar() == '/')) {
        skipToNextLine();
        skipWhitespace();
    }
}

void Lexer::skipToNextLine()
{
    while (ch != '\n' && ch != 0) {
        readChar();
    }
    readChar();
}

static Token newSingleCharToken(const Type& tokenType, char ch, int lineNumber, int charNumber, int utf8CharNumber)
{
    Token newToken;
    newToken.Type = tokenType;
    newToken.Literal = std::string(1, ch);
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
    while ((isLetter(ch) && invisibleCharSize(input, position) == 0) || (start != position && isDigit(ch))) {
        readChar();
    }
    return input.substr(start, position - start);
}

stringLiteral Lexer::readString()
{
    stringLiteral str;

    // Track state for auto-formatting multi-line strings
    bool newParagraph = true;

    // Per-line position tracking
    int curLineNum = 0;
    int curStartChar = 0;
    int curStartUtf8Char = 0;
    int curEndChar = 0;
    int curEndUtf8Char = 0;

    while (ch == '"') {
        if (!str.Literal.empty()) {
            str.Literal += "\n";
        }
        // Record start of this logical line.
        curLineNum = lineNumber;
        readChar();
        curStartChar = prevCharNumber;
        curStartUtf8Char = prevUtf8CharNumber;
        curEndChar = curStartChar;
        curEndUtf8Char = curStartUtf8Char;

        while (ch != '"' && ch != 0) {
            if (ch == '\n' || ch == '\r') {
                SourceLinePosition newSourceLinePosition;
                newSourceLinePosition.Line = curLineNum;
                newSourceLinePosition.StartChar = curStartChar;
                newSourceLinePosition.StartUtf8Char = curStartUtf8Char;
                newSourceLinePosition.EndChar = curEndChar;
                newSourceLinePosition.EndUtf8Char = curEndUtf8Char;
                str.OriginalLines.push_back(newSourceLinePosition);

                // Multi-line string: auto-format with \n, \l, \p
                // Count newlines to detect paragraph breaks
                // A blank line (whitespace-only line) counts as a paragraph break
                int newlineCount = 0;
                while (true) {
                    while (ch == '\n' || ch == '\r') {
                        if (ch == '\n') {
                            newlineCount++;
                        }
                        readChar();
                    }
                    // Skip whitespace (indentation)
                    while (ch == ' ' || ch == '\t') {
                        readChar();
                    }
                    // If we hit another newline after whitespace, continue counting
                    // (this handles blank lines with only whitespace)
                    if (ch == '\n' || ch == '\r') {
                        continue;
                    }
                    break;
                }

                if (ch == '"' || ch == 0) {
                    break;
                }

                // Determine what escape sequence to insert
                str.IsAutoString = true;
                if (newlineCount >= 2) {
                    str.Literal += "\\p\n";
                    newParagraph = true;
                } else if (newParagraph) {
                    str.Literal += "\\n\n";
                    newParagraph = false;
                } else {
                    str.Literal += "\\l\n";
                }

                // Record start of new logical line.
                curLineNum = lineNumber;
                curStartChar = prevCharNumber;
                curStartUtf8Char = prevUtf8CharNumber;
                curEndChar = curStartChar;
                curEndUtf8Char = curStartUtf8Char;
                continue;
            }
            str.Literal += ch;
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
        str.OriginalLines.push_back(newSourceLinePosition);

        readChar();
        str.EndLineNumber = lineNumber;
        str.EndCharIndex = prevCharNumber;
        str.EndUtf8CharIndex = prevUtf8CharNumber;
        skipWhitespaceAndComments();
    }
    return str;
}

std::string Lexer::readRaw()
{
    readChar();
    int start = position;
    while (ch != '`' && ch != 0) {
        readChar();
    }
    std::string raw = input.substr(start, position - start);
    readChar();
    return stringsTrimRight(raw, " \t\n\v\f\r");
}

std::string Lexer::readNumber()
{
    int start = position;
    while (isDigit(ch)) {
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

// Every byte of a non-ASCII character counts as a letter. See also invisibleCharSize.
static bool isLetter(char ch)
{
    return ('a' <= ch && ch <= 'z') || ('A' <= ch && ch <= 'Z') || ch == '_' || (ch & 0x80) != 0;
}

// Returns the size of the character at position if it is a non-ASCII space, a zero-width
// character or a byte-order mark, and 0 if not. In a name, nobody would see it.
static int invisibleCharSize(const std::string& input, int position)
{
    if ((input[position] & 0xC0) != 0xC0) {
        return 0;
    }
    static const std::string invisibleChars = "\u0085\u00A0\u1680\u2000\u2001\u2002\u2003\u2004\u2005\u2006\u2007\u2008\u2009\u200A"
        "\u200B\u200C\u200D\u2028\u2029\u202F\u205F\u2060\u3000\uFEFF";
    int size = (input[position] & 0xE0) == 0xC0 ? 2 : 3;
    return stringsIndex(invisibleChars, input.substr(position, size)) != -1 ? size : 0;
}

static bool isDigit(char ch)
{
    return '0' <= ch && ch <= '9';
}

static bool isHexDigit(char ch)
{
    return isDigit(ch) || ('a' <= ch && ch <= 'f') || ('A' <= ch && ch <= 'F');
}

}  // namespace poryscript
