#pragma once
#include <vector>
#include <format>
#include <stdexcept>
#include "token.h"
#include "expr.h"

struct Parser {
    std::vector<Token> tokens;
    size_t current = 0;

    ExprPtr parse() {
        ExprPtr value = expr();
        consume(TokenType::NEWLINE, "Expected end of line");
        return value;
    }

    ExprPtr expr() { return logic_or(); }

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
    ExprPtr primary() {
        switch (peek().type) {
            case TokenType::IDENTIFIER:
                return std::make_unique<VariableExpr>(advance());

            case TokenType::NUMBER:
            case TokenType::STRING:
                return std::make_unique<LiteralExpr>(advance().literal);

            case TokenType::TRUE:
                advance();
                return std::make_unique<LiteralExpr>(true);
            case TokenType::FALSE:
                advance();
                return std::make_unique<LiteralExpr>(false);
            case TokenType::NIL:
                advance();
                return std::make_unique<LiteralExpr>(std::monostate{});
            case TokenType::LEFT_PAREN: {
                advance();
                ExprPtr value = expr();
                consume(TokenType::RIGHT_PAREN, "Expected ')' after expression");
                return value;
            }

            default:
                throw std::runtime_error(std::format("[Line {}] Expected an expression", peek().line));
        }
    }

    ExprPtr unary() {
        if (isPrefix(peek().type)) {
            Token op = advance();

            if (isPrefix(peek().type))
                throw std::runtime_error(std::format("[Line {}] Use brackets between two prefix operators", peek().line));

            return std::make_unique<UnaryExpr>(op, primary());
        }

        return primary();
    }

    ExprPtr factor() {
        ExprPtr left = unary();
        while (peek().type == TokenType::STAR || peek().type == TokenType::SLASH) {
            Token op = advance();
            ExprPtr right = unary();
            left = std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
        }
            
        return left;
    }

    ExprPtr term() {
        ExprPtr left = factor();
        while (peek().type == TokenType::PLUS || peek().type == TokenType::MINUS) {
            Token op = advance();
            ExprPtr right = factor();
            left = std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
        }
        
        return left;
    }

    ExprPtr equality() {
        ExprPtr left = term();
        if (isComparison(peek().type)) {
            Token op = advance();
            ExprPtr right = term();
            left = std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
        }
            
        return left;
    }

    ExprPtr logic_and() {
        ExprPtr left = equality();
        while (peek().type == TokenType::AND_AND) {
            Token op = advance();
            ExprPtr right = equality();
            left = std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
        }
        
        return left;
    }

    ExprPtr logic_or() {
        ExprPtr left = logic_and();
        while (peek().type == TokenType::OR_OR) {
            Token op = advance();
            ExprPtr right = logic_and();
            left = std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
        }
        
        return left;
    }

    bool isPrefix(TokenType t) {
        return t == TokenType::MINUS || t == TokenType::BANG;
    }

    bool isComparison(TokenType t) {
        return
        t == TokenType::EQUAL_EQUAL     ||
        t == TokenType::BANG_EQUAL      ||
        t == TokenType::GREATER         ||
        t == TokenType::GREATER_EQUAL   ||
        t == TokenType::LESS            ||
        t == TokenType::LESS_EQUAL;
    }
};