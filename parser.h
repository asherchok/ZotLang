#pragma once
#include <vector>
#include "token.h"

struct Parser {
    std::vector<Token> tokens;
    size_t current = 0;

    Token peek() {
        return tokens[current];
    }

    Token advance() {
        auto curr = peek();
        current++;
        return curr;
    }

    bool match(TokenType type) {
        if (tokens[current].type != type) return false;
        advance();
        return true;
    }

    int primary() {
        return std::get<int>(advance().literal);
    }

    int factor() {
        int left = primary();
        while (peek().type == TokenType::STAR || peek().type == TokenType::SLASH) {
            Token op = advance();
            int right = primary();
            left = (op.type == TokenType::STAR) ? left * right : left / right;
        }
            
        return left;
    }

    int term() {
        int left = factor();
        while (peek().type == TokenType::PLUS || peek().type == TokenType::MINUS) {
            Token op = advance();
            int right = factor();
            left = (op.type == TokenType::PLUS) ? left + right : left - right;
        }
        
        return left;
    }
};