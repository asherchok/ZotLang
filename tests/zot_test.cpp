#include "compiler.h"
#include "parser.h"

struct ZotTest {
    Compiler compiler;
    ZotTest() {
        compiler = Compiler();
    }

public:
    void run() {
        testScannerTypes();
        testScannerASCII();
        testScannerUnicode();

        testParser();
        return;
    }

// -- PARSER --
// TODO: Introduce multi-line blocks?
    void testScannerASCII() {
        std::vector<std::pair<std::string, std::vector<std::string>>> tests = {
            {"print(\"hello world!\")", {"print", "(", "\"hello world!\"", ")"}},
            {"let x = 3", {"let", "x", "=", "3"}},
            {"var ab = 3", {"var", "ab", "=", "3"}},
            {"let x: Int = 3", {"let", "x", ":", "Int", "=", "3"}},
            {"var value : Bool = false", {"var", "value", ":", "Bool", "=", "false"}},
        };

        compareAll(tests, [&](const std::string& code) { return scanLexemes(code); });
    }

    void testScannerTypes() {
        std::vector<std::pair<std::string, std::vector<std::string>>> tests = {
            {"{ print(1) }", {"LEFT_BRACE", "PRINT", "LEFT_PAREN", "NUMBER", "RIGHT_PAREN", "NEWLINE", "RIGHT_BRACE", "NEWLINE", "END_OF_FILE"}},
            {"x\n", {"IDENTIFIER", "NEWLINE", "END_OF_FILE"}},
            {"", {"END_OF_FILE"}}
        };

        compareAll(tests, [&](const std::string& code) { return scanTypes(code); });
    }

    void testScannerUnicode() {
        std::vector<std::pair<std::string, std::vector<std::string>>> tests = {
            {"print(\"héllo 🎉\")", {"print", "(", "\"héllo 🎉\"", ")"}},
            {"let 🎉 = 3", {"let", "🎉", "=", "3"}},
            {"let π = 3", {"let", "π", "=", "3"}},
            {"let ẽ = 3", {"let", "ẽ", "=", "3"}},
            {"let πr = 3", {"let", "πr", "=", "3"}},
            {"let rπ = 3", {"let", "rπ", "=", "3"}},
            {"let x1 = 3", {"let", "x1", "=", "3"}},
        };

        compareAll(tests, [&](const std::string& code) { return scanLexemes(code); });
    }

    void testParser() {
        std::vector<std::pair<std::string, std::vector<int>>> tests = {
            {"3", {3}},
            {"1 + 2 * 3", {7}},
            {"8 / 4 / 2", {1}},
            {"10 - 2 - 3", {5}},
        };

        compareAll(tests, [&](const std::string& code) { return evaluate(code); });
    }

private:
    std::vector<std::string> scanLexemes(const std::string& code) {
        Scanner scanner;
        std::vector<std::string> lexemes;
        for (const Token& t : scanner.scan(code)) {
            if (t.type == TokenType::END_OF_FILE || t.type == TokenType::NEWLINE) continue;
            lexemes.push_back(t.lexeme);
        }
        return lexemes;
    }

    std::vector<std::string> scanTypes(const std::string& code) {
        Scanner scanner;
        std::vector<std::string> types;
        for (const Token& t : scanner.scan(code)) types.push_back(TOKEN_NAMES.at(t.type));
        return types;
    }

    std::vector<int> evaluate(const std::string& code) {
        Scanner scanner;
        Parser parser;
        parser.tokens = scanner.scan(code);
        return { parser.term() };
    }

    // Generic helper test functions
    template <typename T, typename Fn>
    void compareAll(const std::vector<std::pair<std::string, std::vector<T>>>& tests, Fn scan) {
        size_t passed = 0;

        for (const auto& [code, expected] : tests) {
            std::cout << "Test: " << code << "\n";
            if (compare(expected, scan(code))) passed++;
        }

        std::cout << passed << "/" << tests.size() << " passed\n";
    }

    template <typename T>
    bool compare(const std::vector<T>& expected, const std::vector<T>& actual) {
        if (expected.size() != actual.size()) {
            std::cerr << std::format("FAILED. Expected size: {}, Actual size: {}\n",
                                    expected.size(), actual.size());
            std::cerr << "Actual: ";
            for (const auto& a : actual) std::cerr << a << " ";
            std::cerr << "\n";
            return false;
        }

        for (size_t i = 0; i < expected.size(); i++) {
            if (expected[i] != actual[i]) {
                std::cerr << std::format("FAILED at index {}. Expected: {}, Actual: {}\n",
                                        i, expected[i], actual[i]);
                return false;
            }
        }

        std::cout << "PASSED\n";
        return true;
    }
};