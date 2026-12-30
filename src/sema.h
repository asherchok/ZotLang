#pragma once
#include <string>
#include <unordered_map>
#include <ranges>
#include <vector>
#include <optional>
#include <stdexcept>

enum class Type { Int, Bool, String, Void, Func };

// Type -> its name in ZotLang, for errors: Type::Int -> "Int"
inline std::string typeName(Type type) {
    switch (type) {
        case Type::Int:    return "Int";
        case Type::Bool:   return "Bool";
        case Type::String: return "String";
        case Type::Void:   return "Void";
        case Type::Func:   return "Function";
    }
    return "?";
}

// The other way round: "Int" -> Type::Int. Throws if there's no such type
inline Type typeFromName(const std::string& name) {
    if (name == "Int") return Type::Int;
    if (name == "Bool") return Type::Bool;
    if (name == "String") return Type::String;
    if (name == "Void") return Type::Void;

    throw std::runtime_error("cannot find type '" + name + "' in scope");
}

// Everything Sema knows about one name
struct Symbol {
    // Func if it's a function
    Type type;
    // let = true, var = false
    bool isLet;

    // Some Symbols are functions, so it needs to know params & return type

    // Functions only. Let's just store their types
    std::vector<Type> params = {};
    // Functions only. No ->, meaning Void
    Type returnType = Type::Void;
};

struct Sema {
    // Symbol table: one map per open { }, innermost last. The first is global
    std::vector<std::unordered_map<std::string, Symbol>> scopes = {{}};
    // empty = not inside a function
    std::optional<Type> returnType;
    // Line being checked right now, for errors
    int line = 0;

    // Entering a { }
    void openScope() {
        scopes.push_back(std::unordered_map<std::string, Symbol>());
    }

    // Leaving a { }, so forget every name declared in it
    void closeScope() {
        scopes.pop_back();
    }

    // false if the name is already in the TOP scope
    bool declare(const std::string& name, Symbol symbol) {
        auto& topScope = scopes.back();
        if (topScope.contains(name)) return false;
        topScope[name] = symbol; // declare it
        return true;
    }

    // search top to bottom, nullptr if it's not found anywhere
    const Symbol* lookup(const std::string& name) {
        for (const auto& scope: scopes | std::ranges::views::reverse) {
            if (scope.contains(name)) {
                return &scope.at(name);
            }
        }
        return nullptr;
    }
};