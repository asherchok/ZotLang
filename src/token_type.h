#pragma once
#include <string>
#include <unordered_map>

// Nystrom's TokenType on CI pp. 43-44, repurposed for Swift
enum class TokenType {
    // Single-character tokens.
    LEFT_PAREN, RIGHT_PAREN, LEFT_BRACE, RIGHT_BRACE,
    COMMA, COLON, PLUS, SLASH, STAR,
    //DOT,                                              Not in grammar (no member access; decimals belong to NUMBER)
    //SEMICOLON,                                        We omit ; for simplifying purposes

    // One or two character tokens.
    MINUS, ARROW,
    BANG, BANG_EQUAL,
    EQUAL, EQUAL_EQUAL,
    GREATER, GREATER_EQUAL,
    LESS, LESS_EQUAL,

    // Two character tokens (& and | alone are invalid).
    AND_AND, OR_OR,

    // Literals.
    IDENTIFIER, STRING, NUMBER,

    // Keywords.
    //CLASS,                                            Will not implement OOP
    //STRUCT,                                           Will not implement OOP
    ELSE, FALSE, FUNC,
    //FOR,                                              We omit for-loops for simplifying purposes
    IF, LET, NIL, PRINT, RETURN,
    //SUPER,                                            Will not implement OOP
    //SELF,                                             Will not implement OOP
    TRUE, VAR, WHILE,

    // Layout and end.
    NEWLINE,                                            // statement terminator, see grammar
    END_OF_FILE                                         // can't use EOF because <cstdio> uses this macro
};

// Spelling -> type. Scanner tries maximal munch: 2-char keys first, then 1-char.
inline const std::unordered_map<std::string, TokenType> OPERATORS = {
    {"(",  TokenType::LEFT_PAREN},    {")",  TokenType::RIGHT_PAREN},
    {"{",  TokenType::LEFT_BRACE},    {"}",  TokenType::RIGHT_BRACE},
    {",",  TokenType::COMMA},         {":",  TokenType::COLON},
    {"+",  TokenType::PLUS},          {"/",  TokenType::SLASH},
    {"*",  TokenType::STAR},
    {"-",  TokenType::MINUS},         {"->", TokenType::ARROW},
    {"!",  TokenType::BANG},          {"!=", TokenType::BANG_EQUAL},
    {"=",  TokenType::EQUAL},         {"==", TokenType::EQUAL_EQUAL},
    {">",  TokenType::GREATER},       {">=", TokenType::GREATER_EQUAL},
    {"<",  TokenType::LESS},          {"<=", TokenType::LESS_EQUAL},
    {"&&", TokenType::AND_AND},       {"||", TokenType::OR_OR},
};

// Scanned word -> keyword type. Not found means IDENTIFIER.
inline const std::unordered_map<std::string, TokenType> KEYWORDS = {
    {"else",   TokenType::ELSE},   {"false",  TokenType::FALSE},
    {"func",   TokenType::FUNC},   {"if",     TokenType::IF},
    {"let",    TokenType::LET},    {"nil",    TokenType::NIL},
    {"print",  TokenType::PRINT},  {"return", TokenType::RETURN},
    {"true",   TokenType::TRUE},   {"var",    TokenType::VAR},
    {"while",  TokenType::WHILE},
};

// Type -> printable name, for Token::toString and debugging.
inline const std::unordered_map<TokenType, std::string> TOKEN_NAMES = {
    {TokenType::LEFT_PAREN, "LEFT_PAREN"},       {TokenType::RIGHT_PAREN, "RIGHT_PAREN"},
    {TokenType::LEFT_BRACE, "LEFT_BRACE"},       {TokenType::RIGHT_BRACE, "RIGHT_BRACE"},
    {TokenType::COMMA, "COMMA"},                 {TokenType::COLON, "COLON"},
    {TokenType::PLUS, "PLUS"},                   {TokenType::SLASH, "SLASH"},
    {TokenType::STAR, "STAR"},
    {TokenType::MINUS, "MINUS"},                 {TokenType::ARROW, "ARROW"},
    {TokenType::BANG, "BANG"},                   {TokenType::BANG_EQUAL, "BANG_EQUAL"},
    {TokenType::EQUAL, "EQUAL"},                 {TokenType::EQUAL_EQUAL, "EQUAL_EQUAL"},
    {TokenType::GREATER, "GREATER"},             {TokenType::GREATER_EQUAL, "GREATER_EQUAL"},
    {TokenType::LESS, "LESS"},                   {TokenType::LESS_EQUAL, "LESS_EQUAL"},
    {TokenType::AND_AND, "AND_AND"},             {TokenType::OR_OR, "OR_OR"},
    {TokenType::IDENTIFIER, "IDENTIFIER"},       {TokenType::STRING, "STRING"},
    {TokenType::NUMBER, "NUMBER"},
    {TokenType::ELSE, "ELSE"},                   {TokenType::FALSE, "FALSE"},
    {TokenType::FUNC, "FUNC"},                   {TokenType::IF, "IF"},
    {TokenType::LET, "LET"},                     {TokenType::NIL, "NIL"},
    {TokenType::PRINT, "PRINT"},                 {TokenType::RETURN, "RETURN"},
    {TokenType::TRUE, "TRUE"},                   {TokenType::VAR, "VAR"},
    {TokenType::WHILE, "WHILE"},
    {TokenType::NEWLINE, "NEWLINE"},             {TokenType::END_OF_FILE, "END_OF_FILE"},
};