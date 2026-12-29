#pragma once
#include <vector>
#include <memory>
#include "token.h"
#include <stdexcept>
#include "sema.h"

struct Expr {
    // lets child types be deleted properly
    virtual ~Expr() = default;
    virtual std::string toString() const = 0;
    virtual Type check(Sema& sema) const {
        throw std::runtime_error("check() not written yet: " + toString());
    }
};

using ExprPtr = std::unique_ptr<Expr>;

// 3
struct LiteralExpr : Expr {
    Literal value;
    LiteralExpr(Literal v) : value(v) {}

    std::string toString() const override {
        if (std::holds_alternative<std::monostate>(value)) 
            return "nil";
        else if (std::holds_alternative<bool>(value))
            return std::get<bool>(value) ? "true" : "false";
        // STRING -> "\"" <like Lox, any char except "\"">* "\""
        else if (std::holds_alternative<std::string>(value))
            return "\"" + std::get<std::string>(value) + "\"";
        else 
            return std::to_string(std::get<int>(value));   // only numbers for now
    }

    Type check(Sema& sema) const override {
        if (std::holds_alternative<int>(value)) return Type::Int;
        if (std::holds_alternative<bool>(value)) return Type::Bool;
        if (std::holds_alternative<std::string>(value)) return Type::String;
        throw std::runtime_error("nil is not supported yet");
    }
};

// 1 + 2
struct BinaryExpr : Expr {
    ExprPtr left;
    Token op;
    ExprPtr right;
    BinaryExpr(ExprPtr l, Token o, ExprPtr r)
        : left(std::move(l)), op(o), right(std::move(r)) {}

    std::string toString() const override {
        return "(" + op.lexeme + " " + left->toString() + " " + right->toString() + ")";
    }
};

// -3
struct UnaryExpr : Expr {
    Token op;
    ExprPtr right;
    UnaryExpr(Token o, ExprPtr r)
        : op(o), right(std::move(r)) {}

    std::string toString() const override {
        return "(" + op.lexeme + " " + right->toString() + ")";
    }

    Type check(Sema& sema) const override {
        Type valueType = right->check(sema);

        if (op.type == TokenType::MINUS && valueType != Type::Int)
            throw std::runtime_error("unary operator '-' cannot be applied to an operand of type '" + typeName(valueType) + "'");
        
        if (op.type == TokenType::BANG && valueType != Type::Bool)
            throw std::runtime_error("cannot convert value of type '" + typeName(valueType) + "' to expected argument type 'Bool'");
        
        return valueType;
    }
};

// x
struct VariableExpr : Expr {
    Token name;
    VariableExpr(Token n) : name(n) {}

    std::string toString() const override {
        return name.lexeme;
    }

    Type check(Sema& sema) const override {
        const Symbol* symbol = sema.lookup(name.lexeme);

        if (symbol == nullptr)
            throw std::runtime_error("cannot find '" + name.lexeme + "' in scope");
        
        return symbol->type;
    }
};

// add(x, y)
struct CallExpr : Expr {
    ExprPtr callee;                 // add
    std::vector<ExprPtr> args;      // x, y

    CallExpr(ExprPtr c, std::vector<ExprPtr> v) : callee(std::move(c)), args(std::move(v)) {}

    std::string toString() const override {
        std::string result = "(call " + callee->toString();
        for (const ExprPtr& arg: args) {
            result += " " + arg->toString();
        }
        return result += ")";
    }
};