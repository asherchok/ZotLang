#pragma once
#include <fstream>
#include <sstream>
#include <string>
#include <iostream>
#include <cstdlib>

#include "scanner.h"
#include "token.h"
#include "parser.h"
#include "tree_printer.h"
#include "codegen.h"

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
        // Scan
        Scanner scanner;
        Parser parser;
        parser.tokens = scanner.scan(source);
        if (scanner.hadError) return false;   // don't parse broken tokens

        // Parse
        std::vector<StmtPtr> stmts;
        try {
            stmts = parser.parse();
        } catch (const std::runtime_error& e) {
            std::cerr << e.what() << "\n";
            return false;
        }

        // Check
        Sema sema;
        try {
            checkAll(stmts, sema);
        } catch (const std::runtime_error& e) {
            std::cerr << "[Line " << sema.line << "] " << e.what() << "\n";
            return false;
        }

        // Draw the tree
        TreePrinter printer;
        for (const StmtPtr& stmt : stmts) {
            printer.print(stmt->toString());
        }

        // Write the IR
        CodeGen gen;
        gen.begin();
        try {
            for (const StmtPtr& stmt : stmts) {
                stmt->codegen(gen);
            }
        } catch (const std::runtime_error& e) {
            std::cerr << e.what() << "\n";
            return false;
        }
        gen.end();
        gen.save("out.ll");

        return true;
    }
};