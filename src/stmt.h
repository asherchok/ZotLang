#pragma once
#include <memory>
#include <string>
#include <vector>
#include <optional>
#include "token.h"
#include "expr.h"

struct Stmt {
    virtual ~Stmt() = default;
    virtual std::string toString() const = 0;
};

using StmtPtr = std::unique_ptr<Stmt>;

// let x = 3
struct VarStmt : Stmt {
    Token keyword;   // let or var
    Token name;      // x
    ExprPtr value;   // 3
    std::optional<Token> type;   // empty if not written (: Int after identifier)

    VarStmt(Token k, Token n, ExprPtr v, std::optional<Token> t = std::nullopt)
        : keyword(k), name(n), value(std::move(v)), type(t) {}

    std::string toString() const override {
        std::string result = "(" + keyword.lexeme + " " + name.lexeme;
        if (type)  result += ": " + type->lexeme;
        if (value) result += " " + value->toString();
        return result + ")";
    }
};

// x + 1
struct ExprStmt : Stmt {
    ExprPtr expr;

    ExprStmt(ExprPtr e) : expr(std::move(e)) {}

    std::string toString() const override {
        return expr->toString();
    }
};

// print(x, y)
struct PrintStmt: Stmt {
    std::vector<ExprPtr> values;

    PrintStmt(std::vector<ExprPtr> v) : values(std::move(v)) {}

    std::string toString() const override {
        std::string result = "(print";
        for (const ExprPtr& value: values) {
            result += " " + value->toString();
        }
        return result += ")";
    }
};

// { decls() }
struct BlockStmt: Stmt {
    std::vector<StmtPtr> stmt;

    BlockStmt(std::vector<StmtPtr> v) : stmt(std::move(v)) {}

    std::string toString() const override {
        std::string result = "(block";
        for (const StmtPtr& value: stmt) {
            result += " " + value->toString();
        }
        return result += ")";
    }
};

// if x < 5 { ... }
struct IfStmt: Stmt {
    ExprPtr condition;
    StmtPtr thenBranch;
    StmtPtr elseBranch;   // nullptr if there's no else

    IfStmt(ExprPtr c, StmtPtr t, StmtPtr e)
        : condition(std::move(c)), thenBranch(std::move(t)), elseBranch(std::move(e)) {}

    std::string toString() const override {
        std::string result = "(if " + condition->toString() + " " + thenBranch->toString();
        if (elseBranch) result += " " + elseBranch->toString();
        return result + ")";
    }
};

// while x < 5 { ... }
struct WhileStmt: Stmt {
    ExprPtr condition;
    StmtPtr thenBranch;

    WhileStmt(ExprPtr c, StmtPtr t) : 
        condition(std::move(c)), thenBranch(std::move(t)) {}

    std::string toString() const override {
        return "(while " + condition->toString() + " " + thenBranch->toString() + ")";
    }
};

// x = 5
struct AssignmentStmt: Stmt {
    Token identifier;
    ExprPtr expr;
    AssignmentStmt(Token id, ExprPtr e) :
        identifier(id), expr(std::move(e)) {}
    
    std::string toString() const override {
        return "(= " + identifier.lexeme + " " + expr->toString() + ")";
    }
};

// return x + 1
struct ReturnStmt: Stmt {
    ExprPtr value;

    ReturnStmt(ExprPtr v) : value(std::move(v)) {}

    std::string toString() const override {
        std::string result = "(return";
        if (value) result += " " + value->toString();
        return result + ")";
    }
};