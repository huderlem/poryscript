#include "parse_error.h"

#include <stdexcept>
#include <string>

#include "goutil.h"
#include "token.h"

namespace poryscript {

ParseError::ParseError(const Token& tok1, const Token& tok2, const std::string& message)
    : std::runtime_error(fmtSprintf("line %d: %s", tok1.LineNumber, message.c_str())),
      LineNumberStart(tok1.LineNumber), LineNumberEnd(tok2.EndLineNumber),
      CharStart(tok1.StartCharIndex), Utf8CharStart(tok1.StartUtf8CharIndex),
      CharEnd(tok2.EndCharIndex), Utf8CharEnd(tok2.EndUtf8CharIndex), Message(message)
{
}

ParseError NewParseError(const Token& tok, const std::string& message)
{
    return ParseError(tok, tok, message);
}

ParseError NewRangeParseError(const Token& tok1, const Token& tok2, const std::string& message)
{
    return ParseError(tok1, tok2, message);
}

}  // namespace poryscript
