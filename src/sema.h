#pragma once
#include <string>
#include <unordered_map>
#include <ranges>
#include <vector>
#include <optional>
#include <stdexcept>

enum class Type { Int, Bool, String, Void, Func };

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

inline Type typeFromName(const std::string& name) {
    if (name == "Int") return Type::Int;
    if (name == "Bool") return Type::Bool;
    if (name == "String") return Type::String;
    if (name == "Void") return Type::Void;

    throw std::runtime_error("cannot find type '" + name + "' in scope");
}

struct Symbol {
    Type type;
    bool isLet;

    // Some Symbols are functions, so it needs to know params & return type
    std::vector<Type> params = {}; // Let's just store their types
    Type returnType = Type::Void; // no ->, meaning Void
};

struct Sema {
    std::vector<std::unordered_map<std::string, Symbol>> scopes = {{}};
    // empty = not inside a function
    std::optional<Type> returnType;
    // For errors
    int line = 0;

    void openScope() {
        scopes.push_back(std::unordered_map<std::string, Symbol>());
    }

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