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

bool IsStringLikeToken(Type tokenType)
{
    return tokenType == STRING || tokenType == AUTOSTRING;
}

std::string TypeName(Type tokenType)
{
    switch (tokenType) {
    case ILLEGAL:
        return "ILLEGAL";
    case EOF_TOKEN:
        return "EOF";
    case IDENT:
        return "IDENT";
    case INT:
        return "INT";
    case STRING:
        return "STRING";
    case AUTOSTRING:
        return "AUTOSTRING";
    case RAWSTRING:
        return "RAWSTRING";
    case STRINGTYPE:
        return "STRINGTYPE";
    case ASSIGN:
        return "=";
    case EQ:
        return "==";
    case NEQ:
        return "!=";
    case LT:
        return "<";
    case GT:
        return ">";
    case LTE:
        return "<=";
    case GTE:
        return ">=";
    case AND:
        return "&&";
    case OR:
        return "||";
    case NOT:
        return "!";
    case MUL:
        return "*";
    case COMMA:
        return ",";
    case COLON:
        return ":";
    case LPAREN:
        return "(";
    case RPAREN:
        return ")";
    case LBRACE:
        return "{";
    case RBRACE:
        return "}";
    case LBRACKET:
        return "[";
    case RBRACKET:
        return "]";
    case SCRIPT:
        return "SCRIPT";
    case RAW:
        return "RAW";
    case TEXT:
        return "TEXT";
    case MOVEMENT:
        return "MOVEMENT";
    case MART:
        return "MART";
    case MAPSCRIPTS:
        return "MAPSCRIPTS";
    case FORMAT:
        return "FORMAT";
    case VAR:
        return "VAR";
    case FLAG:
        return "FLAG";
    case DEFEATED:
        return "DEFEATED";
    case TRUE:
        return "TRUE";
    case FALSE:
        return "FALSE";
    case IF:
        return "IF";
    case ELSE:
        return "ELSE";
    case ELSEIF:
        return "ELSEIF";
    case DO:
        return "DO";
    case WHILE:
        return "WHILE";
    case BREAK:
        return "BREAK";
    case CONTINUE:
        return "CONTINUE";
    case SWITCH:
        return "SWITCH";
    case CASE:
        return "CASE";
    case DEFAULT:
        return "DEFAULT";
    case GLOBAL:
        return "GLOBAL";
    case LOCAL:
        return "LOCAL";
    case PORYSWITCH:
        return "PORYSWITCH";
    case CONST:
        return "CONST";
    case VALUE:
        return "VALUE";
    case MOVES:
        return "MOVES";
    case CMPVAR:
        return "CMPVAR";
    case CMPFLAG:
        return "CMPFLAG";
    }
    return "";
}

}  // namespace poryscript
