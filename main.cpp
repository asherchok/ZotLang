#include <iostream>
#include <cstdlib>

#include "compiler.h"
#include "zot_test.cpp"

int main(int argc, char** argv) {
    if (argc > 2) {
        std::cerr << "Usage: ./zotlang <filename.zotl>" << std::endl;
        std::exit(64);
    }

    Compiler compiler = Compiler();

    if (argc == 2)      compiler.runFile(argv[1]);
    //else if (argc == 1) compiler.repl();
    else if (argc == 1) {
        ZotTest zt = ZotTest();
        zt.run();
    }

    return 0;
}