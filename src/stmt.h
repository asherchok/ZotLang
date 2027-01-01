#pragma once
#include <memory>
#include <string>
#include <vector>
#include <optional>
#include "token.h"
#include "expr.h"
#include "parameter.h"
#include <stdexcept>
#include "sema.h"
#include "codegen.h"

struct Stmt {
    // Line this statement starts on, for errors
    int line = 0;
    virtual ~Stmt() = default;
    virtual std::string toString() const = 0;
    // Check this statement and everything inside it. Throws if something's wrong
    virtual void check(Sema& sema) const = 0;
    // Put this statement's name in the table before anything is checked.
    // Declare functions first in sema
    virtual void declare(Sema& sema) const {}
    // Declare functions first in codegen
    virtual void declare(CodeGen& gen) const {}
    // Does every path through this statement hit a return?
    virtual bool alwaysReturns() const { return false; }
    // Write this statement's IR
    virtual void codegen(CodeGen& gen) const {
        throw std::runtime_error("codegen not supported yet: " + toString());
    }
};

using StmtPtr = std::unique_ptr<Stmt>;

// Do it two pass so we can have legal "hi()\nfunc hi() { }"
inline void checkAll(const std::vector<StmtPtr>& stmts, Sema& sema) {
    // First pass
    for (const StmtPtr& stmt : stmts) {
        sema.line = stmt->line;
        stmt->declare(sema);
    }
    // Second pass
    for (const StmtPtr& stmt : stmts) {
        sema.line = stmt->line;
        stmt->check(sema);
    }
}

// Code gen in two pass like checkAll
inline void codegenAll(const std::vector<StmtPtr>& stmts, CodeGen& gen) {
    // First pass
    for (const StmtPtr& stmt : stmts) stmt->declare(gen);
    // Second pass
    for (const StmtPtr& stmt : stmts) stmt->codegen(gen);
}

// let x = 3
struct VarStmt : Stmt {
    // let or var
    Token keyword;
    // x
    Token name;
    // 3, or nullptr if there's no value
    ExprPtr value;
    // empty if not written (: Int after identifier)
    std::optional<Token> type;

    VarStmt(Token k, Token n, ExprPtr v, std::optional<Token> t = std::nullopt)
        : keyword(k), name(n), value(std::move(v)), type(t) {}

    std::string toString() const override {
        std::string result = "(" + keyword.lexeme + " " + name.lexeme;
        if (type)  result += ": " + type->lexeme;
        if (value) result += " " + value->toString();
        return result + ")";
    }

    void check(Sema& sema) const override {
        Type valueType, writtenType;
        if (value) valueType = value->check(sema);
        if (type) writtenType = typeFromName(type->lexeme);

        // If there's an explicit type def, but valueType disagrees, throw
        if (value && type && writtenType != valueType)
            throw std::runtime_error("cannot convert value of type '" + typeName(valueType) + "' to specified type '" + typeName(writtenType) + "'");
        
        Type declareType = (type) ? writtenType : valueType;
        if (!sema.declare(name.lexeme, Symbol{declareType, keyword.type == TokenType::LET}))
            throw std::runtime_error("invalid redeclaration of '" + name.lexeme + "'");
    }

    void codegen(CodeGen& gen) const override {
        /*
        Given that
            var x = 3
            
        produces this:
            %x = alloca i32            ; make a spot for an Int
            store i32 3, ptr %x        ; put 3 in it
        */
       // Has name and type but no value
        if (value == nullptr) throw std::runtime_error("not supported yet");
        // Get value's handler
        llvm::Value* handle = value->codegen(gen);
        // Top level: make a global, so functions can reach it too
        if (gen.scopes.size() == 1) {
            auto* zero = llvm::Constant::getNullValue(handle->getType());
            // x: dd 0     use new so that module frees global                      use false for not a constant
            auto* global = new llvm::GlobalVariable(gen.module, handle->getType(), false, llvm::GlobalVariable::ExternalLinkage, zero, name.lexeme);
            // mov dword [x], 1
            gen.builder.CreateStore(handle, global);
        } else {
            // Make a spot for int
            /* This one is not enough and fails the case for:
            var i = 0
            while i < 3000000 {
                let y = i        // creating a new spot for each iteration
                i = y + 1
            }*/
            //llvm::AllocaInst* spot = gen.builder.CreateAlloca(handle->getType(), nullptr, name.lexeme);
            // Make the spot at the top of the function, so a loop doesn't make a new one each round
            llvm::BasicBlock& entry = gen.builder.GetInsertBlock()->getParent()->getEntryBlock();
            llvm::IRBuilder<> top(&entry, entry.begin());
            llvm::AllocaInst* spot = top.CreateAlloca(handle->getType(), nullptr, name.lexeme);
            // Store value in that spot
            gen.builder.CreateStore(handle, spot);
            // Put in table
            gen.scopes.back()[name.lexeme] = spot;
        }
    }
};

// x + 1
struct ExprStmt : Stmt {
    ExprPtr expr;

    ExprStmt(ExprPtr e) : expr(std::move(e)) {}

    std::string toString() const override {
        return expr->toString();
    }

    void check(Sema& sema) const override {
        expr->check(sema);
    }

    void codegen(CodeGen& gen) const override {
        expr->codegen(gen);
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

    void check(Sema& sema) const override {
        for (auto& value: values) {
            value->check(sema);
        }
    }

    void codegen(CodeGen& gen) const override {
        for (size_t i = 0; i < values.size(); i++) {
            if (i > 0) gen.print(" ");
            llvm::Value* handle = values[i]->codegen(gen);

            // Pick the format that fits the value
            if (handle->getType()->isIntegerTy(32)) gen.print("%d", {handle});
            else if (handle->getType()->isPointerTy()) gen.print("%s", {handle});
            else if (handle->getType()->isIntegerTy(1)) {
                // Swift LLVM gives "true" or "false" if thrown bool into print()
                llvm::Value* yes = gen.builder.CreateGlobalString("true");
                llvm::Value* no = gen.builder.CreateGlobalString("false");
                // handle ? yes : no
                gen.print("%s", {gen.builder.CreateSelect(handle, yes, no)});
            }
            else throw std::runtime_error("not supported yet");
        }
        gen.print("\n");
    }
};

// { decls() }
struct BlockStmt: Stmt {
    std::vector<StmtPtr> stmts;

    BlockStmt(std::vector<StmtPtr> v) : stmts(std::move(v)) {}

    std::string toString() const override {
        std::string result = "(block";
        for (const StmtPtr& value: stmts) {
            result += " " + value->toString();
        }
        return result += ")";
    }
    
    void check(Sema& sema) const override {
        sema.openScope();
        checkAll(stmts, sema);
        sema.closeScope();
    }

    bool alwaysReturns() const override {
        for (const StmtPtr& stmt: stmts) {
            if (stmt->alwaysReturns()) return true;
        }

        return false; 
    }

    void codegen(CodeGen& gen) const override {
        gen.openScope();
        codegenAll(stmts, gen);
        gen.closeScope();
    }
};

// if x < 5 { ... }
struct IfStmt: Stmt {
    ExprPtr condition;
    StmtPtr thenBranch;
    // nullptr if there's no else
    StmtPtr elseBranch;

    IfStmt(ExprPtr c, StmtPtr t, StmtPtr e)
        : condition(std::move(c)), thenBranch(std::move(t)), elseBranch(std::move(e)) {}

    std::string toString() const override {
        std::string result = "(if " + condition->toString() + " " + thenBranch->toString();
        if (elseBranch) result += " " + elseBranch->toString();
        return result + ")";
    }

    void check(Sema& sema) const override {
        sema.line = line;
        Type type = condition->check(sema);
        if (type != Type::Bool)
            throw std::runtime_error("cannot convert value of type '" + typeName(type) + "' to expected condition type 'Bool'");
        
        thenBranch->check(sema);
        if (elseBranch) elseBranch->check(sema);
    }
    
    bool alwaysReturns() const override {
        bool t = thenBranch->alwaysReturns();
        bool e = (elseBranch) ? elseBranch->alwaysReturns() : false;

        return e && t;
    }

    void codegen(CodeGen& gen) const override {
        llvm::Function* function = gen.builder.GetInsertBlock()->getParent();
        llvm::Value* cond = condition->codegen(gen);
        llvm::BasicBlock* then = llvm::BasicBlock::Create(gen.context, "then", function);
        llvm::BasicBlock* end = llvm::BasicBlock::Create(gen.context, "end", function);
        llvm::BasicBlock* elsa = (elseBranch) ? llvm::BasicBlock::Create(gen.context, "else", function, end) : end;

        gen.builder.CreateCondBr(cond, then, elsa);
        gen.builder.SetInsertPoint(then);
        thenBranch->codegen(gen);
        gen.builder.CreateBr(end);

        if (elseBranch) {
            gen.builder.SetInsertPoint(elsa);
            elseBranch->codegen(gen);
            gen.builder.CreateBr(end);
        }

        gen.builder.SetInsertPoint(end);
    }
};

// while x < 5 { ... }
struct WhileStmt: Stmt {
    ExprPtr condition;
    StmtPtr body;

    WhileStmt(ExprPtr c, StmtPtr t) : 
        condition(std::move(c)), body(std::move(t)) {}

    std::string toString() const override {
        return "(while " + condition->toString() + " " + body->toString() + ")";
    }

    void check(Sema& sema) const override {
        Type type = condition->check(sema);
        if (type != Type::Bool)
            throw std::runtime_error("cannot convert value of type '" + typeName(type) + "' to expected condition type 'Bool'");
        body->check(sema);
    }

    void codegen(CodeGen& gen) const override {
        llvm::Function* function = gen.builder.GetInsertBlock()->getParent();
        llvm::BasicBlock* cond = llvm::BasicBlock::Create(gen.context, "cond", function);
        llvm::BasicBlock* bod = llvm::BasicBlock::Create(gen.context, "body", function);
        llvm::BasicBlock* end = llvm::BasicBlock::Create(gen.context, "end", function);

        // condition block, jump to body if true else end
        gen.builder.CreateBr(cond);
        gen.builder.SetInsertPoint(cond);
        llvm::Value* crit = condition->codegen(gen);
        gen.builder.CreateCondBr(crit, bod, end);

        // while block body
        gen.builder.SetInsertPoint(bod);
        body->codegen(gen);
        gen.builder.CreateBr(cond);
        
        // end
        gen.builder.SetInsertPoint(end);
    }
};

// x = 5
struct AssignStmt: Stmt {
    Token name;
    ExprPtr value;
    AssignStmt(Token id, ExprPtr e) :
        name(id), value(std::move(e)) {}
    
    std::string toString() const override {
        return "(= " + name.lexeme + " " + value->toString() + ")";
    }

    void check(Sema& sema) const override {
        const Symbol* symbol = sema.lookup(name.lexeme);
        // Three scenarios that assignment could go wrong.
        // 1. If symbol doesnt even exist, throw
        if (symbol == nullptr)
            throw std::runtime_error("cannot find '" + name.lexeme + "' in scope");

        // 2. If symbol exists, but it is a let, throw
        if (symbol->isLet)
            throw std::runtime_error("cannot assign to value: '" + name.lexeme + "' is a 'let' constant");

        // 3. It's var, but type mismatch
        Type valueType = value->check(sema), symbolType = symbol->type;
        if (symbolType != valueType)
            throw std::runtime_error("cannot assign value of type '" + typeName(valueType) + "' to type '" + typeName(symbolType) + "'");
    }
    
    void codegen(CodeGen& gen) const override {
        // Get handler
        llvm::Value* handle = value->codegen(gen);
        // Find where x is at
        auto spot = gen.lookup(name.lexeme);
        if (spot) {
            gen.builder.CreateStore(handle, spot);
        } else {
            // Not on the stack, so it's a global
            auto* global = gen.module.getGlobalVariable(name.lexeme);
            gen.builder.CreateStore(handle, global);
        }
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

    void check(Sema& sema) const override {
        if (!sema.returnType.has_value())
            throw std::runtime_error("return invalid outside of a func");
        
        Type valueType = Type::Void;
        if (value) valueType = value->check(sema);

        if (valueType == sema.returnType) return;

        // Already mismatch. Possible errors are...
        bool ReturnValueIsVoid = valueType == Type::Void;
        bool functionIsVoid = sema.returnType == Type::Void;

        if (!ReturnValueIsVoid && functionIsVoid) {
            throw std::runtime_error("unexpected non-void return value in void function");
        } else if (ReturnValueIsVoid && !functionIsVoid) {
            throw std::runtime_error("non-void function should return a value");
        } else {
            throw std::runtime_error("cannot convert return expression of type '" + typeName(valueType) + "' to return type '" + typeName(*sema.returnType) + "'");
        }
    }

    bool alwaysReturns() const override { return true; }

    void codegen(CodeGen& gen) const override {
        if (value) gen.builder.CreateRet(value->codegen(gen));
        else gen.builder.CreateRetVoid();

        // Anything after a return goes in its own block, which never runs
        /* e.g. if 1 > 2 { return 1 }, LLVM doesnt like this:
        then:                                               |
            mov eax, 1                                      |
            ret                                             |
            jmp end      ; <---- from IfStmt ----------------
        
        so try shove a block here:
        then:                           |
            mov eax, 1                  |
            ret                         |
        after:           <---------------
            jmp end      ; still never runs

        */
        llvm::Function* function = gen.builder.GetInsertBlock()->getParent();
        gen.builder.SetInsertPoint(llvm::BasicBlock::Create(gen.context, "after", function));
    }
};

// func add(a: Int, b: Int) -> Int { ... }
struct FuncStmt : Stmt {
    // add
    Token name;
    // a: Int, b: Int
    std::vector<Parameter> params;
    // Int, or empty if there's no ->
    std::optional<Token> returnType;
    // the block
    StmtPtr body;
    
    FuncStmt(Token n, std::vector<Parameter> p, 
        std::optional<Token> rt, StmtPtr b) :
        name(n), params(p), returnType(rt), body(std::move(b)) {}
    // toString: "(func add (a: Int b: Int) -> Int (block (return (+ a b))))"
    std::string toString() const override {
        std::string result = "(func " + name.lexeme + " (";
        for (size_t i = 0; i < params.size(); i++) {
            if (i > 0) result += " ";
            result += params[i].name.lexeme + ": " + params[i].type.lexeme;
        }
        result += ")";
        if (returnType) result += " -> " + returnType->lexeme;
        return result + " " + body->toString() + ")";
    }

    void check(Sema& sema) const override {
        Type currentReturnType = (returnType == std::nullopt) ? Type::Void : typeFromName(returnType->lexeme);
        
        // Do
        std::optional<Type> oldReturnType = sema.returnType;
        sema.returnType = currentReturnType;

        sema.openScope();
        for (const auto& param: params) {
            // Declare everything in params as a let
            bool validDeclaration = sema.declare(param.name.lexeme, Symbol{typeFromName(param.type.lexeme), true});
            // What if we have foo(a: Int, a: Int)? Then throw
            if (!validDeclaration) {
                throw std::runtime_error("invalid redeclaration of '" + param.name.lexeme + "'");
            }
        }

        body->check(sema);
        sema.closeScope();

        // Undo
        sema.returnType = oldReturnType;

        // If I promised a return value ->, but I didn't return something, then throw
        if (currentReturnType != Type::Void && !body->alwaysReturns())
            throw std::runtime_error("missing return in function expected to return '" + typeName(currentReturnType) + "'");
    }

    void declare(Sema& sema) const override {    
        Type currentReturnType = (returnType == std::nullopt) ? Type::Void : typeFromName(returnType->lexeme);
        // Need to ensure no two methods having same name
        Symbol symbol{Type::Func, true}; // for CallExpr
        for (const auto& param: params) {
            symbol.params.push_back(typeFromName(param.type.lexeme));
        }

        symbol.returnType = currentReturnType;

        if (!sema.declare(name.lexeme, symbol))
            throw std::runtime_error("invalid redeclaration of '" + name.lexeme + "'");

    }

    void declare(CodeGen& gen) const override {
        // Reusing code from codegen::begin
        llvm::Type* result = returnType ? gen.typeOf(typeFromName(returnType->lexeme)) : gen.builder.getVoidTy();
        std::vector<llvm::Type*> types;
        for (auto& param: params) types.push_back(gen.typeOf(typeFromName(param.type.lexeme)));
        auto* type = llvm::FunctionType::get(result, types, false);
        llvm::Function::Create(type, llvm::Function::ExternalLinkage, name.lexeme, gen.module);
    }

    void codegen(CodeGen& gen) const override {
        // Remember the cursor
        llvm::BasicBlock* old = gen.builder.GetInsertBlock();
        llvm::Function* function = gen.module.getFunction(name.lexeme);
        llvm::BasicBlock* entry = llvm::BasicBlock::Create(gen.context, "entry", function);
        gen.builder.SetInsertPoint(entry);
        
        gen.openScope();
        for (size_t i = 0; i < params.size(); i++) {
            std::string param = params[i].name.lexeme;
            // The value that arrived for this parameter (edi, esi, ...)
            llvm::Value* incoming = function->getArg(i);
            // make a spot like VarStmt
            llvm::AllocaInst* spot = gen.builder.CreateAlloca(incoming->getType(), nullptr, param);
            // Store value in that spot
            gen.builder.CreateStore(incoming, spot);
            // Put the spot in the table
            gen.scopes.back()[param] = spot;
        }
        body->codegen(gen);
        gen.closeScope();

        // Every path already returned, so we can never get here
        if (body->alwaysReturns()) gen.builder.CreateUnreachable();
        // The body didn't return, so do it here
        else gen.builder.CreateRetVoid();
        gen.builder.SetInsertPoint(old);
    }
};