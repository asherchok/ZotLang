#pragma once
#include <vector>
#include <format>
#include <stdexcept>
#include "token.h"
#include "expr.h"

struct Parser {
    std::vector<Token> tokens;
    size_t current = 0;

    int parse() {
        int value = term();
        consume(TokenType::NEWLINE, "Expected end of line");
        return value;
    }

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

    // Take a token of this type, or stop with an error.
    Token consume(TokenType type, const std::string& message) {
        if (peek().type == type) return advance();
        throw std::runtime_error(std::format("[Line {}] {}", peek().line, message));
    }

    /* ------- BNF ------- */
    int primary() {
        if (match(TokenType::LEFT_PAREN)) {
            int value = term();
            consume(TokenType::RIGHT_PAREN, "Expected ')' after expression");
            return value;
        }
        return std::get<int>(consume(TokenType::NUMBER, "Expected a number or '('").literal);
    }

    int unary() {
        if (match(TokenType::MINUS)) {
            if (peek().type == TokenType::MINUS)
                throw std::runtime_error(std::format("[Line {}] Use brackets for a double minus: -(-x)", peek().line));
            return -primary();
        }

        return primary();
    }

    int factor() {
        int left = unary();
        while (peek().type == TokenType::STAR || peek().type == TokenType::SLASH) {
            Token op = advance();
            int right = unary();
            if (right == 0 && (op.type == TokenType::SLASH)) {
                throw std::runtime_error(std::format("[Line {}] Cannot divide by zero!", op.line));
            }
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