#pragma once
#include <vector>
#include <format>
#include <stdexcept>
#include "token.h"
#include "expr.h"
#include "stmt.h"
#include "parameter.h"

struct Parser {
    std::vector<Token> tokens;
    size_t current = 0;

    // program -> decls END_OF_FILE
    std::vector<StmtPtr> parse() {
        std::vector<StmtPtr> stmts = decls();
        consume(TokenType::END_OF_FILE, "Unexpected '}'");
        return stmts;
    }

    /* ------- Declarations ------- */

    // decls -> NEWLINE* ( decl NEWLINE+ )*
    // skip blank lines... until we reach the end, 
    // read a statement, require a newline, and skip blank lines
    std::vector<StmtPtr> decls() {
        std::vector<StmtPtr> stmts;
        skipNewlines();
        while (peek().type != TokenType::END_OF_FILE && peek().type != TokenType::RIGHT_BRACE) {
            int line = peek().line;
            stmts.push_back(decl());
            stmts.back()->line = line;
            consume(TokenType::NEWLINE, "Expected end of line");
            skipNewlines();
        }
        return stmts;
    }

    // decl -> varDecl | funcDecl | stmt
    StmtPtr decl() {
        switch (peek().type) {
            case TokenType::LET:
            case TokenType::VAR:
                return varDecl();
            case TokenType::FUNC:
                return funcDecl();
            default:
                return stmt();
        }
    }

    // varDecl -> ( VAR | LET ) IDENTIFIER ( COLON type )? ( EQUAL expr )?
    StmtPtr varDecl() {
        Token keyword = advance();   // assume caller already checked it's let or var
        Token name = consume(TokenType::IDENTIFIER, "Expected an identifier");
        ExprPtr value;
        std::optional<Token> type;
        if (match(TokenType::COLON)) type = consume(TokenType::IDENTIFIER, "Expected a type");
        if (peek().type == TokenType::EQUAL) {
            advance(); // don't care about '='
            value = expr();
        }

        // Following Swift's convention, 'var x' alone is illegal w/o value and type
        if (!type.has_value() && value == nullptr)
            throw std::runtime_error(std::format("[Line {}] Expected a type or a value", peek().line));
    
        return std::make_unique<VarStmt>(keyword, name, std::move(value), type);
    }

    // funcDecl -> FUNC IDENTIFIER LEFT_PAREN parameters? RIGHT_PAREN ( ARROW type )? block
    StmtPtr funcDecl() {
        advance(); // don't care about 'func'
        Token name = consume(TokenType::IDENTIFIER, "Expected an identifier");
        consume(TokenType::LEFT_PAREN, "Expected '('");
        std::vector<Parameter> params;
        if (peek().type != TokenType::RIGHT_PAREN) {
            params = parameters();
        }
        consume(TokenType::RIGHT_PAREN, "Expected ')'");
        
        std::optional<Token> returnType;
        if (match(TokenType::ARROW)) {
            returnType = consume(TokenType::IDENTIFIER, "Expected a type");
        }

        StmtPtr body = block();
        return std::make_unique<FuncStmt>(name, params, returnType, std::move(body));
    }

    // parameters -> IDENTIFIER COLON type ( COMMA IDENTIFIER COLON type )*
    std::vector<Parameter> parameters() {
        std::vector<Parameter> params;
        params.push_back(parameter());

        while (match(TokenType::COMMA)) {
            params.push_back(parameter());
        }

        return params;
    }

    // parameter -> IDENTIFIER COLON type
    Parameter parameter() {
        Token name = consume(TokenType::IDENTIFIER, "Expected a parameter name");
        consume(TokenType::COLON, "Expected ':'");
        Token type = consume(TokenType::IDENTIFIER, "Expected a type");
        return {name, type};
    }

    /* ------- Statements ------- */

    // stmt -> assignStmt | exprStmt | ifStmt | printStmt | returnStmt | whileStmt | block
    StmtPtr stmt() {
        switch (peek().type) {
            case TokenType::PRINT:
                return printStmt();
            case TokenType::RETURN:
                return returnStmt();
            case TokenType::IF:
                return ifStmt();
            case TokenType::WHILE:
                return whileStmt();
            case TokenType::LEFT_BRACE:
                return block();
            case TokenType::IDENTIFIER:
                // In Swift, one can either do `x = 5` or just `x`
                if (tokens[current + 1].type == TokenType::EQUAL) return assignStmt();
                return std::make_unique<ExprStmt>(expr());
            default:
                return std::make_unique<ExprStmt>(expr());
        }
    }

    // assignStmt -> IDENTIFIER EQUAL expr
    StmtPtr assignStmt() {
        Token name = consume(TokenType::IDENTIFIER, "Expected an identifier");
        consume(TokenType::EQUAL, "Expected '='"); // Not used
        ExprPtr value = expr();
        return std::make_unique<AssignStmt>(name, std::move(value));
    }

    // ifStmt -> IF expr block ( NEWLINE* ELSE ( ifStmt | block ) )?
    StmtPtr ifStmt() {
        int line = peek().line;
        advance(); // take 'if'
        ExprPtr condition = expr();
        StmtPtr thenBranch = block();
        StmtPtr elseBranch; // nullptr by default unless there's something

        size_t saved = current; // temporarily remember where we at
        skipNewlines();

        if (match(TokenType::ELSE)) {
            if (peek().type == TokenType::IF) elseBranch = ifStmt();
            else elseBranch = block();
        } else {
            // ifStmt() shouldn't eat the newline that decls() needs
            current = saved; // no else, put newlines back
        }

        auto ifStmtPtr = std::make_unique<IfStmt>(std::move(condition), std::move(thenBranch), std::move(elseBranch));
        ifStmtPtr->line = line;
        return ifStmtPtr;   
    }

    // printStmt -> PRINT LEFT_PAREN arguments? RIGHT_PAREN
    // Swift allows print() for some reason so we're following it
    StmtPtr printStmt() {
        advance(); // take 'print'
        consume(TokenType::LEFT_PAREN, "Expected '('");
        std::vector<ExprPtr> values;
        if (peek().type != TokenType::RIGHT_PAREN) {
            values = arguments();
        }
        consume(TokenType::RIGHT_PAREN, "Expected ')'");
        return std::make_unique<PrintStmt>(std::move(values));
    }

    // returnStmt -> RETURN expr?
    StmtPtr returnStmt() {
        ExprPtr value;
        advance(); // don't care about 'return'
        if (peek().type != TokenType::NEWLINE) {
            value = expr();
        }

        return std::make_unique<ReturnStmt>(std::move(value));
    }

    // whileStmt -> WHILE expr block
    StmtPtr whileStmt() {
        advance(); // take 'while'
        ExprPtr condition = expr();
        StmtPtr body = block();

        return std::make_unique<WhileStmt>(std::move(condition), std::move(body));
    }

    // block -> LEFT_BRACE decls RIGHT_BRACE
    StmtPtr block() {
        consume(TokenType::LEFT_BRACE, "Expected '{'");
        std::vector<StmtPtr> stmts = decls();
        consume(TokenType::RIGHT_BRACE, "Expected '}'");
        return std::make_unique<BlockStmt>(std::move(stmts));
    }

    /* ------- Expressions ------- */

    // expr -> logicOr
    ExprPtr expr() { return logicOr(); }

    // logicOr -> logicAnd ( OR_OR logicAnd )*
    ExprPtr logicOr() {
        ExprPtr left = logicAnd();
        while (peek().type == TokenType::OR_OR) {
            Token op = advance();
            ExprPtr right = logicAnd();
            left = std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
        }
        
        return left;
    }

    // logicAnd -> equality ( AND_AND equality )*
    ExprPtr logicAnd() {
        ExprPtr left = equality();
        while (peek().type == TokenType::AND_AND) {
            Token op = advance();
            ExprPtr right = equality();
            left = std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
        }
        
        return left;
    }

    // equality -> term ( ( == | != | > | >= | < | <= ) term )?
    ExprPtr equality() {
        ExprPtr left = term();
        if (isComparison(peek().type)) {
            Token op = advance();
            ExprPtr right = term();
            left = std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
        }
            
        return left;
    }

    // term -> factor ( ( PLUS | MINUS ) factor )*
    ExprPtr term() {
        ExprPtr left = factor();
        while (peek().type == TokenType::PLUS || peek().type == TokenType::MINUS) {
            Token op = advance();
            ExprPtr right = factor();
            left = std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
        }
        
        return left;
    }

    // factor -> unary ( ( STAR | SLASH ) unary )*
    ExprPtr factor() {
        ExprPtr left = unary();
        while (peek().type == TokenType::STAR || peek().type == TokenType::SLASH) {
            Token op = advance();
            ExprPtr right = unary();
            left = std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
        }
            
        return left;
    }

    // unary -> ( BANG | MINUS )? call
    ExprPtr unary() {
        if (isPrefix(peek().type)) {
            Token op = advance();

            if (isPrefix(peek().type))
                throw std::runtime_error(std::format("[Line {}] Use brackets between two prefix operators", peek().line));

            return std::make_unique<UnaryExpr>(op, call());
        }

        return call();
    }

    // call -> primary ( LEFT_PAREN arguments? RIGHT_PAREN )*
    ExprPtr call() {
        ExprPtr callee = primary();
        // because one can do f()()
        while (match(TokenType::LEFT_PAREN)) {
            std::vector<ExprPtr> args;
            if (peek().type != TokenType::RIGHT_PAREN) args = arguments();
            consume(TokenType::RIGHT_PAREN, "Expected ')' after expression");
            callee = std::make_unique<CallExpr>(std::move(callee), std::move(args));
        }

        return callee;
    }

    // arguments -> expr ( COMMA expr )*
    std::vector<ExprPtr> arguments() {
        std::vector<ExprPtr> args;
        args.push_back(expr()); // This is the first expr()
        while (match(TokenType::COMMA)) {
            args.push_back(expr());
        }

        return args;
    }

    // primary -> NUMBER | STRING | TRUE | FALSE | NIL | IDENTIFIER | LEFT_PAREN expr RIGHT_PAREN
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

    /* ------- Helpers ------- */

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

    void skipNewlines() {
        while (match(TokenType::NEWLINE)) {};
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