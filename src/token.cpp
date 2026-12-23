#include "token.h"

#include <map>
#include <string>

namespace poryscript {

static const std::map<std::string, Type> keywords = {
    {"script", SCRIPT},
    {"raw", RAW},
    {"text", TEXT},
    {"movement", MOVEMENT},
    {"mart", MART},
    {"mapscripts", MAPSCRIPTS},
    {"format", FORMAT},
    {"var", VAR},
    {"flag", FLAG},
    {"defeated", DEFEATED},
    {"TRUE", TRUE},
    {"FALSE", FALSE},
    {"true", TRUE},
    {"false", FALSE},
    {"if", IF},
    {"else", ELSE},
    {"elif", ELSEIF},
    {"do", DO},
    {"while", WHILE},
    {"break", BREAK},
    {"continue", CONTINUE},
    {"switch", SWITCH},
    {"case", CASE},
    {"default", DEFAULT},
    {"global", GLOBAL},
    {"local", LOCAL},
    {"poryswitch", PORYSWITCH},
    {"const", CONST},
    {"value", VALUE},
    {"moves", MOVES},
};

Type GetIdentType(const std::string& ident)
{
    if (auto it = keywords.find(ident); it != keywords.end()) {
        return it->second;
    }
    return IDENT;
}

bool IsStringLikeToken(const Type& tokenType)
{
    return tokenType == STRING || tokenType == AUTOSTRING;
}

}  // namespace poryscript
