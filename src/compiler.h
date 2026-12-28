#pragma once
#include <fstream>
#include <sstream>
#include <string>
#include <iostream>
#include <cstdlib>

#include "scanner.h"
#include "token.h"

struct Compiler {
public:
    void runFile(const std::string& path) {
        std::ifstream file(path);
        if (!file) {
            std::cerr << "Failed to open file.\n";
            std::exit(74);
        }

        std::ostringstream buffer;
        buffer << file.rdbuf();
        std::string source = buffer.str();

        if (!run(source)) std::exit(65);
    }

    void repl() {
        std::string line;
        std::cout << "-- ZotLang REPL mode -- \n";
        std::cout << "> ";
        while (std::getline(std::cin, line)) {
            run(line);
            std::cout << "> ";
        }

        std::cout << "\n";
    }
// Debug

private:
    bool run(const std::string& source) {
        Scanner scanner;
        auto tokens = scanner.scan(source); // Temporarily return tokens
        for (const Token& token: tokens) std::cout << token.toString() << "\n";

        return !scanner.hadError;
    }
};