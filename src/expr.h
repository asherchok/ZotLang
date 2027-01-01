#pragma once
#include <vector>
#include <memory>
#include "token.h"
#include <stdexcept>
#include "sema.h"
#include "codegen.h"

struct Expr {
    // lets child types be deleted properly
    virtual ~Expr() = default;
    virtual std::string toString() const = 0;
    // Check this expression and give back its type. Throws if something's wrong
    virtual Type check(Sema& sema) const = 0;
    // Write this expression's IR and give back a handle to its result
    virtual llvm::Value* codegen(CodeGen& gen) const {
        throw std::runtime_error("codegen not supported yet: " + toString());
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

    llvm::Value* codegen(CodeGen& gen) const override {
        if (std::holds_alternative<int>(value)) return gen.builder.getInt32(std::get<int>(value));
        if (std::holds_alternative<bool>(value)) return gen.builder.getInt1(std::get<bool>(value));
        if (std::holds_alternative<std::string>(value)) return gen.builder.CreateGlobalString(std::get<std::string>(value));
        throw std::runtime_error("not supported yet");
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

    Type check(Sema& sema) const override {
        Type leftValueType = left->check(sema);
        Type rightValueType = right->check(sema);

        // Scenarios that binaryExpr could go wrong
        // 1. If they are not the same type, throw
        if (leftValueType != rightValueType)
            throw std::runtime_error("binary operator '" + op.lexeme + "' cannot be applied to operands of type '" + typeName(leftValueType) + "' and '" + typeName(rightValueType) + "'");

        // Both sides are the same type from here on
        Type type = leftValueType;
        bool isInt    = type == Type::Int;
        bool isString = type == Type::String;
        bool isBool   = type == Type::Bool;

        bool ok = false;
        Type result = Type::Bool;    // most ops give back a Bool

        switch (op.type) {
            // 2. Op is +, but type is not Int or String
            case TokenType::PLUS:
                ok = isInt || isString;
                result = type;
                break;

            // 3. Op is - or * or /, but type is not Int
            case TokenType::MINUS:
            case TokenType::STAR:
            case TokenType::SLASH:
                ok = isInt;
                result = type;
                break;

            // 4. Op is comparable, but type is not Int or String
            // Swift does lexicographical comparisons
            case TokenType::LESS:
            case TokenType::LESS_EQUAL:
            case TokenType::GREATER:
            case TokenType::GREATER_EQUAL:
                ok = isInt || isString;
                break;

            // 5. Op is equatable, but type is not Int, String or Bool
            case TokenType::EQUAL_EQUAL:
            case TokenType::BANG_EQUAL:
                ok = isInt || isString || isBool;
                break;

            // 6. Op is logical, but type is not Bool
            case TokenType::AND_AND:
            case TokenType::OR_OR:
                ok = isBool;
                break;

            default:
                throw std::runtime_error("unknown binary operator '" + op.lexeme + "'");
        }

        if (!ok)
            throw std::runtime_error("binary operator '" + op.lexeme + "' cannot be applied to two '" + typeName(type) + "' operands");
        return result;
    }

    llvm::Value* codegen(CodeGen& gen) const override {
        llvm::Value *val, *l = left->codegen(gen), *r = right->codegen(gen);
        // Don't handle string for now
        if (l->getType()->isPointerTy()) throw std::runtime_error("not supported yet");

        switch (op.type) {
            // https://llvm.org/docs/LangRef.html#icmp-instruction
            case TokenType::PLUS:           val = gen.builder.CreateAdd(l, r);              break;
            case TokenType::MINUS:          val = gen.builder.CreateSub(l, r);              break;
            case TokenType::STAR:           val = gen.builder.CreateMul(l, r);              break;
            case TokenType::SLASH:          val = gen.builder.CreateSDiv(l, r);             break;
            case TokenType::LESS:           val = gen.builder.CreateICmpSLT(l, r);          break;
            case TokenType::LESS_EQUAL:     val = gen.builder.CreateICmpSLE(l, r);          break;
            case TokenType::GREATER:        val = gen.builder.CreateICmpSGT(l, r);          break;
            case TokenType::GREATER_EQUAL:  val = gen.builder.CreateICmpSGE(l, r);          break;
            case TokenType::EQUAL_EQUAL:    val = gen.builder.CreateICmpEQ(l, r);           break;
            case TokenType::BANG_EQUAL:     val = gen.builder.CreateICmpNE(l, r);           break;
            //case TokenType::AND_AND:
            //case TokenType::OR_OR:
                
            default:
                throw std::runtime_error("not supported yet");
        
        }
        return val;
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

    llvm::Value* codegen(CodeGen& gen) const override {
        llvm::Value *val, *r = right->codegen(gen);

        switch (op.type) {
            case TokenType::MINUS:          val = gen.builder.CreateNeg(r);                 break;
            case TokenType::BANG:           val = gen.builder.CreateNot(r);                 break;
            default:
                throw std::runtime_error("not supported yet");
        }

        return val;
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

    llvm::Value* codegen(CodeGen& gen) const override {
        // Suppose print(x) existed in somewhere and x was defined, all we need to do is LDA it like this
        // %0 = load i32, ptr %x      ; read it back
        const auto& spot = gen.lookup(name.lexeme);
        if (spot) return gen.builder.CreateLoad(spot->getAllocatedType(), spot, name.lexeme);

        // Not on the stack, so it's a global
        auto* global = gen.module.getGlobalVariable(name.lexeme);
        return gen.builder.CreateLoad(global->getValueType(), global, name.lexeme);
    }
};

// add(x, y)
struct CallExpr : Expr {
    // What's being called: add
    ExprPtr callee;
    // What it was given: x, y
    std::vector<ExprPtr> args;

    CallExpr(ExprPtr c, std::vector<ExprPtr> v) : callee(std::move(c)), args(std::move(v)) {}

    std::string toString() const override {
        std::string result = "(call " + callee->toString();
        for (const ExprPtr& arg: args) {
            result += " " + arg->toString();
        }
        return result += ")";
    }

    Type check(Sema& sema) const override {
        // Is it even a function?
        Type calleeType = callee->check(sema);
        if (calleeType != Type::Func)
            throw std::runtime_error("cannot call value of non-function type '" + typeName(calleeType) + "'");
        
        // Get its note
        auto* variable = dynamic_cast<VariableExpr*>(callee.get());
        if (!variable) throw std::runtime_error("can only call a function by its name");
        const Symbol* symbol = sema.lookup(variable->name.lexeme);

        // Is it right number of arguments?
        size_t paramSize = symbol->params.size(), argsSize = args.size();
        if (paramSize > argsSize)
            throw std::runtime_error("missing argument for parameter #" + std::to_string(argsSize + 1) + " in call");
        if (paramSize < argsSize)
            throw std::runtime_error("extra argument in call");
        
        // Does each of the caller args have right type?
        for (size_t i = 0; i < args.size(); i++) {
            Type expected = symbol->params[i], actual = args[i]->check(sema);
            if (expected != actual)
                throw std::runtime_error("cannot convert value of type '" + typeName(actual) + "' to expected argument type '" + typeName(expected) + "'");
        }

        return symbol->returnType;
    }

    llvm::Value* codegen(CodeGen& gen) const override {
        auto* variable = dynamic_cast<VariableExpr*>(callee.get());
        llvm::Function* function = gen.module.getFunction(variable->name.lexeme);

        std::vector<llvm::Value*> values;
        for (auto& arg: args) values.push_back(arg->codegen(gen));
        return gen.builder.CreateCall(function, values);
    }
};