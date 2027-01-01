#pragma once
#include <string>
#include <ranges>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/raw_ostream.h>
#include "sema.h"

// Everything the nodes share while writing IR
struct CodeGen {
    // LLVM's own storage. The other two need it
    llvm::LLVMContext context;
    // The program written so far
    llvm::Module module{"zotlang", context};
    // Writes one IR line at a time
    llvm::IRBuilder<> builder{context};
    // Each name, and where it's stored
    std::vector<std::unordered_map<std::string, llvm::AllocaInst*>> scopes = {{}};

    // Start main(), where top-level code goes
    void begin() {
        auto* type = llvm::FunctionType::get(builder.getInt32Ty(), false);
        auto* main = llvm::Function::Create(type, llvm::Function::ExternalLinkage, "main", module);
        builder.SetInsertPoint(llvm::BasicBlock::Create(context, "entry", main));
    }

    // Finish main() with return 0
    void end() {
        builder.CreateRet(builder.getInt32(0));
    }

    // Write a call to C's printf
    void print(const std::string& format, std::vector<llvm::Value*> args = {}) {
        auto* type = llvm::FunctionType::get(builder.getInt32Ty(), {builder.getPtrTy()}, true);
        auto printf = module.getOrInsertFunction("printf", type);
        args.insert(args.begin(), builder.CreateGlobalString(format));
        builder.CreateCall(printf, args);
    }

    // Write a call to C's exit(1), which ends the program
    void exit() {
        auto* type = llvm::FunctionType::get(builder.getVoidTy(), {builder.getInt32Ty()}, false);
        auto function = module.getOrInsertFunction("exit", type);
        builder.CreateCall(function, {builder.getInt32(1)});
    }

    // Write the IR to a file
    void save(const std::string& path) {
        std::error_code error;
        llvm::raw_fd_ostream file(path, error);
        module.print(file, nullptr);
    }

    // search top to bottom, nullptr if it's not found anywhere
    llvm::AllocaInst* lookup(const std::string& name) {
        for (const auto& scope: scopes | std::ranges::views::reverse) {
            if (scope.contains(name)) {
                return scope.at(name);
            }
        }
        return nullptr;
    }

    // Entering a { }
    void openScope() {
        scopes.push_back(std::unordered_map<std::string, llvm::AllocaInst*>());
    }

    // Leaving a { }, so forget every name declared in it
    void closeScope() {
        scopes.pop_back();
    }

    // ZotLang's type -> LLVM's type: Type::Int -> i32
    llvm::Type* typeOf(Type type) {
        switch (type) {
            case Type::Int:    return builder.getInt32Ty();
            case Type::Bool:   return builder.getInt1Ty();
            case Type::String: return builder.getPtrTy();
            case Type::Void:   return builder.getVoidTy();
            default: throw std::runtime_error("not supported yet");
        }
    }
};