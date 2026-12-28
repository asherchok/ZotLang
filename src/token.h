#pragma once
#include <string>
#include <format>
#include <variant>

#include "token_type.h"

using Literal = std::variant<std::monostate, int, bool, std::string>;

struct Token {
    TokenType type;
    std::string lexeme;
    // literal can only ever be empty. 
    // std::monostate by itself is the type that means "no value"
    // It's meant to be one option inside a std::variant
    Literal literal;
    int line;

    Token(TokenType tt,
        std::string lex,
        Literal lit,
        int li
    ) : type(tt), lexeme(lex), literal(lit), line(li) {}

    std::string toString() const {
        return std::format("{} '{}' line {}", TOKEN_NAMES.at(type), lexeme, line);
    }

};