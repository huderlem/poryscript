#pragma once

#include <stdexcept>
#include <string>

#include "token.h"

namespace poryscript {

struct ParseError : std::runtime_error {
    int LineNumberStart = 0;
    int LineNumberEnd = 0;
    int CharStart = 0;
    int Utf8CharStart = 0;
    int CharEnd = 0;
    int Utf8CharEnd = 0;
    std::string Message;

    ParseError(const Token& tok1, const Token& tok2, const std::string& message);
};

ParseError NewParseError(const Token& tok, const std::string& message);

ParseError NewRangeParseError(const Token& tok1, const Token& tok2, const std::string& message);

}  // namespace poryscript
