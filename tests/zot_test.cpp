#include "compiler.h"
#include "parser.h"
#include "codegen.h"

struct ZotTest {
    Compiler compiler;
    std::string lastError;
    const std::string GREEN = "\033[32m";
    const std::string RED   = "\033[31m";
    const std::string RESET = "\033[0m";

    ZotTest() {
        compiler = Compiler();
    }

public:
    void run() {
        testScannerTypes();
        testScannerASCII();
        testScannerUnicode();

        testParserExpr();
        testParserStmt();

        testSema();

        testCodeGen();
        testPrograms();

        return;
    }

    // ---- Scanner ----

    void testScannerASCII() {
        std::vector<std::pair<std::string, std::vector<std::string>>> tests = {
            {"print(\"hello world!\")", {"print", "(", "\"hello world!\"", ")"}},
            {"let x = 3", {"let", "x", "=", "3"}},
            {"var ab = 3", {"var", "ab", "=", "3"}},
            {"let x: Int = 3", {"let", "x", ":", "Int", "=", "3"}},
            {"var value : Bool = false", {"var", "value", ":", "Bool", "=", "false"}},
        };

        compareAll(__func__, tests, [&](const std::string& code) { return scanLexemes(code); });
    }

    void testScannerTypes() {
        std::vector<std::pair<std::string, std::vector<std::string>>> tests = {
            {"{ print(1) }", {"LEFT_BRACE", "PRINT", "LEFT_PAREN", "NUMBER", "RIGHT_PAREN", "NEWLINE", "RIGHT_BRACE", "NEWLINE", "END_OF_FILE"}},
            {"x\n", {"IDENTIFIER", "NEWLINE", "END_OF_FILE"}},
            {"", {"END_OF_FILE"}}
        };

        compareAll(__func__, tests, [&](const std::string& code) { return scanTypes(code); });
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

        compareAll(__func__, tests, [&](const std::string& code) { return scanLexemes(code); });
    }

    void testParserExpr() {
        std::vector<std::pair<std::string, std::vector<std::string>>> tests = {
            {"3", {"3"}},
            {"1 + 2 * 3", {"(+ 1 (* 2 3))"}},
            {"4 / 0", {"(/ 4 0)"}},

            // Order and brackets
            {"8 / 4 / 2", {"(/ (/ 8 4) 2)"}},
            {"10 - 2 - 3", {"(- (- 10 2) 3)"}},
            {"(1 + 2) * 3", {"(* (+ 1 2) 3)"}},
            {"2 * (3 + (4 - 1))", {"(* 2 (+ 3 (- 4 1)))"}},

            // Unary
            {"-3", {"(- 3)"}},
            {"-(-3)", {"(- (- 3))"}},
            {"5 - -3", {"(- 5 (- 3))"}},
            {"2 * -3", {"(* 2 (- 3))"}},

            // Comparison
            {"1 != 2", {"(!= 1 2)"}},
            {"1 + 2 < 5", {"(< (+ 1 2) 5)"}},
            {"1 == 2 * 3", {"(== 1 (* 2 3))"}},
            {"(1 < 2) == (3 < 4)", {"(== (< 1 2) (< 3 4))"}},
            {"1 < 2 < 3", {}},     // Swift does not allow this
            {"1 < 2 && 3 < 4", {"(&& (< 1 2) (< 3 4))"}},
            {"1 < 2 || 3 < 4 && 5 < 6", {"(|| (< 1 2) (&& (< 3 4) (< 5 6)))"}},
            {"1 < 2 && 3 < 4 && 5 < 6", {"(&& (&& (< 1 2) (< 3 4)) (< 5 6))"}},

            // Names
            {"x", {"x"}},
            {"x < 5", {"(< x 5)"}},
            {"-x + 1", {"(+ (- x) 1)"}},
            {"x y", {}},

            // Bools
            {"true", {"true"}},
            {"false || x < 5", {"(|| false (< x 5))"}},
            {"true == false", {"(== true false)"}},

            // Strings
            {"\"hi\"", {"\"hi\""}},
            {"\"a\" + \"b\"", {"(+ \"a\" \"b\")"}},
            {"x == \"x\"", {"(== x \"x\")"}},

            // Not
            {"!true", {"(! true)"}},
            {"!(x < 5)", {"(! (< x 5))"}},
            {"!x && y", {"(&& (! x) y)"}},
            {"!!true", {}},

            // Nil
            {"nil", {"nil"}},
            {"x == nil", {"(== x nil)"}},

            // Malformed ones
            {"--3", {}},
            {"1 2", {}},
            {"(1 + 2", {}},
            {"1 +", {}},
            {"(1 2)", {}},

        };

        compareAll(__func__, tests, [&](const std::string& code) { return parseToString(code); });
    }

    void testParserStmt() {
        std::vector<std::pair<std::string, std::vector<std::string>>> tests = {
            {"let x = 3", {"(let x 3)"}},
            {"var y = 1 + 2 * 3", {"(var y (+ 1 (* 2 3)))"}},
            {"let ok = !done && x < 5", {"(let ok (&& (! done) (< x 5)))"}},
            {"let = 3", {}},
            {"let x 3", {}},
            {"let x =", {}},
            
            // Printer
            {"print(x)", {"(print x)"}},
            {"print(x + 1, y)", {"(print (+ x 1) y)"}},
            {"print x", {}},
            {"print(x", {}},
            {"print()", {"(print)"}},
            {"print(, x)", {}},
            {"print(", {}},
            {"print(x + 1, )", {}}, // Should not work if no expr on right

            // Many lines
            {"let x = 3\nprint(x)", {"(let x 3)", "(print x)"}},
            {"\n\nlet x = 3\n\n\nprint(x)\n", {"(let x 3)", "(print x)"}},
            {"let x = 3 print(x)", {}},
            {"let x = 3\n}", {}},

            // Blocks
            {"{ print(x) }", {"(block (print x))"}},
            {"{\n let x = 3\n print(x)\n}", {"(block (let x 3) (print x))"}},
            {"{}", {"(block)"}},
            {"{ { print(1) } }", {"(block (block (print 1)))"}},
            {"{ print(x)", {}},
            {"{ print(x) } print(y)", {}},

            // If
            {"if x < 5 { print(x) }", {"(if (< x 5) (block (print x)))"}},
            {"if true {}", {"(if true (block))"}},
            {"if x < 5 print(x)", {}},
            {"if { print(x) }", {}},

            // Else
            {"if a {} else {}", {"(if a (block) (block))"}},
            {"if a {}\nelse {}", {"(if a (block) (block))"}},
            {"if a { print(1) } else { print(2) }", {"(if a (block (print 1)) (block (print 2)))"}},
            {"if a {} else if b {}", {"(if a (block) (if b (block)))"}},
            {"if a {} else if b {} else {}", {"(if a (block) (if b (block) (block)))"}},
            {"if a {}\nprint(x)", {"(if a (block))", "(print x)"}},
            {"else {}", {}},
            {"if a {} else", {}},
            {"if a {} else print(x)", {}},

            // While
            {"while x < 5 { print(x) }", {"(while (< x 5) (block (print x)))"}},
            {"while true {}", {"(while true (block))"}},
            {"while { print(x) }", {}},
            {"while x < 5 print(x)", {}},

            // Assignment
            {"x = 5", {"(= x 5)"}},
            {"x = x + 1", {"(= x (+ x 1))"}},
            {"while x < 5 { x = x + 1 }", {"(while (< x 5) (block (= x (+ x 1))))"}},
            {"x == 5", {"(== x 5)"}},
            {"x =", {}},
            {"5 = x", {}},
            {"x = y = 3", {}},
            {"if x = 5 {}", {}},

            // Types
            {"let x: Int = 3", {"(let x: Int 3)"}},
            {"var x: Int", {"(var x: Int)"}},
            {"var x", {}},
            {"let x: = 3", {}},

            // Calls
            {"add(1, 2)", {"(call add 1 2)"}},
            {"f()", {"(call f)"}},
            {"-f(1) + 2", {"(+ (- (call f 1)) 2)"}},
            {"f(g(1))", {"(call f (call g 1))"}},
            {"f()()", {"(call (call f))"}},
            {"f(1,)", {}},
            {"f(1", {}},
            {"f(1)()", {"(call (call f 1))"}},

            // Return
            {"return", {"(return)"}},
            {"return x + 1", {"(return (+ x 1))"}},
            {"{ return }", {"(block (return))"}},
            {"if a { return 1 }", {"(if a (block (return 1)))"}},
            {"return return", {}},

            // Functions
            {"func f() {}", {"(func f () (block))"}},
            {"func f(a: Int) { print(a) }", {"(func f (a: Int) (block (print a)))"}},
            {"func add(a: Int, b: Int) -> Int { return a + b }",
                {"(func add (a: Int b: Int) -> Int (block (return (+ a b))))"}},
            {"func f(a) {}", {}},
            {"func f(a: Int,) {}", {}},
            {"func f() -> {}", {}},
            {"func () {}", {}},
        };

        compareAll(__func__, tests, [&](const std::string& code) { return parseToString(code); });
    }

    void testSema() {
        std::vector<std::pair<std::string, std::vector<std::string>>> tests = {
            // if, while
            {"if true { }", {}},
            {"if 5 { }", {"cannot convert value of type 'Int' to expected condition type 'Bool'"}},
            {"while \"hi\" { }", {"cannot convert value of type 'String' to expected condition type 'Bool'"}},
            {"if true {\n while 5 { }\n}", {"cannot convert value of type 'Int' to expected condition type 'Bool'"}},

            // names and scopes
            {"let x = 1\nprint(x)", {}},
            {"print(y)", {"cannot find 'y' in scope"}},
            {"let x = x", {"cannot find 'x' in scope"}},
            {"let x = 1\nlet x = 2", {"invalid redeclaration of 'x'"}},
            {"let x = 1\nif true {\n let x = 2\n}", {}},
            {"if true {\n let x = 1\n}\nprint(x)", {"cannot find 'x' in scope"}},

            // assignment
            {"var x = 1\nx = 2", {}},
            {"var x = 1\nif true {\n x = 2\n}", {}},
            {"x = 5", {"cannot find 'x' in scope"}},
            {"let x = 1\nx = 2", {"cannot assign to value: 'x' is a 'let' constant"}},
            {"var x = 1\nx = \"hi\"", {"cannot assign value of type 'String' to type 'Int'"}},

            // unary
            {"let x = -5", {}},
            {"let x = !true", {}},
            {"let x = -true", {"unary operator '-' cannot be applied to an operand of type 'Bool'"}},
            {"let x = !5", {"cannot convert value of type 'Int' to expected argument type 'Bool'"}},
            {"if !true { }", {}},
            {"if -5 { }", {"cannot convert value of type 'Int' to expected condition type 'Bool'"}},
            {"let x = -\"hi\"", {"unary operator '-' cannot be applied to an operand of type 'String'"}},

            // binary
            {"let x = 1 + 2 * 3", {}},
            {"let x = \"a\" + \"b\"", {}},
            {"let x = \"a\" - \"b\"", {"binary operator '-' cannot be applied to two 'String' operands"}},
            {"let x = 1 + \"hi\"", {"binary operator '+' cannot be applied to operands of type 'Int' and 'String'"}},
            {"if 1 < 2 { }", {}},
            {"if 1 + 2 { }", {"cannot convert value of type 'Int' to expected condition type 'Bool'"}},
            {"let x = true < false", {"binary operator '<' cannot be applied to two 'Bool' operands"}},
            {"if true == false { }", {}},
            {"if 1 < 2 && 3 < 4 { }", {}},
            {"let x = 1 && 1", {"binary operator '&&' cannot be applied to two 'Int' operands"}},
            {"let x = \"a\" + \"b\"\nlet y = x - 1", {"binary operator '-' cannot be applied to operands of type 'String' and 'Int'"}},
            {"if \"a\" < \"b\" { }", {}},
            {"if true != false { }", {}},

            // return
            {"return 7", {"return invalid outside of a func"}},
            {"return", {"return invalid outside of a func"}},

            // functions
            {"func add(a: Int, b: Int) -> Int {\n return a + b\n}", {}},
            {"func f() {\n return\n}", {}},
            {"func f() -> Int {\n return\n}", {"non-void function should return a value"}},
            {"func f() {\n return 5\n}", {"unexpected non-void return value in void function"}},
            {"func f() -> Int {\n return \"hi\"\n}", {"cannot convert return expression of type 'String' to return type 'Int'"}},
            {"func f(a: Banana) { }", {"cannot find type 'Banana' in scope"}},
            {"func f(a: Int, a: Int) { }", {"invalid redeclaration of 'a'"}},
            {"func f(a: Int) {\n a = 5\n}", {"cannot assign to value: 'a' is a 'let' constant"}},
            {"func f(a: Int) { }\nprint(a)", {"cannot find 'a' in scope"}},
            {"func f() { }\nreturn", {"return invalid outside of a func"}},

            // missing return
            {"func f() -> Int { }", {"missing return in function expected to return 'Int'"}},
            {"func f(b: Bool) -> Int {\n if b {\n return 1\n }\n}", {"missing return in function expected to return 'Int'"}},
            {"func f(b: Bool) -> Int {\n if b {\n return 1\n } else {\n return 2\n }\n}", {}},
            {"func f(b: Bool) -> Int {\n if b {\n return 1\n }\n return 2\n}", {}},
            {"func f() { }", {}},

            // function names
            {"func f() { }\nfunc f() { }", {"invalid redeclaration of 'f'"}},
            {"let f = 1\nfunc f() { }", {"invalid redeclaration of 'f'"}},
            {"func f(f: Int) { }", {}},
            {"func f() { }\nif f { }", {"cannot convert value of type 'Function' to expected condition type 'Bool'"}},

            // calls
            {"nope(1)", {"cannot find 'nope' in scope"}},
            {"let t = 5\nt(1)", {"cannot call value of non-function type 'Int'"}},
            {"func f() -> Int {\n return 1\n}\nlet x = f() + 1", {}},
            {"func add(a: Int, b: Int) -> Int {\n return a + b\n}\nadd(1)", {"missing argument for parameter #2 in call"}},
            {"func add(a: Int, b: Int) -> Int {\n return a + b\n}\nadd(1, 2, 3)", {"extra argument in call"}},
            {"func add(a: Int, b: Int) -> Int {\n return a + b\n}\nadd(1, \"hi\")", {"cannot convert value of type 'String' to expected argument type 'Int'"}},
            {"func add(a: Int, b: Int) -> Int {\n return a + b\n}\nlet x = add(add(1, 2), 3)", {}},
            {"func countdown(n: Int) {\n countdown(n - 1)\n}", {}},

            // written types
            {"let x: Int = 3", {}},
            {"let x: Int = \"hi\"", {"cannot convert value of type 'String' to specified type 'Int'"}},
            {"let x: Banana = 3", {"cannot find type 'Banana' in scope"}},
            {"var x: Int\nx = 5", {}},
            {"var x: Int\nx = \"hi\"", {"cannot assign value of type 'String' to type 'Int'"}},

            // calling before declaring
            {"hi()\nfunc hi() { }", {}},
            {"func a() {\n b()\n}\nfunc b() { }", {}},
            {"let x = b() + 1\nfunc b() -> Int {\n return 1\n}", {}},
            {"func a() {\n nope()\n}", {"cannot find 'nope' in scope"}},
        };
        compareAll(__func__, tests, [&](const std::string& code) { return semaErrors(code); });
    }

    void testCodeGen() {
        std::vector<std::pair<std::string, std::vector<std::string>>> tests = {
            // Literals
            {"3", {"i32 3"}},
            {"0", {"i32 0"}},
            {"true", {"i1 true"}},
            {"false", {"i1 false"}},
            {"\"hi\"", {"ptr @0"}},    // the text's address

            // Maths
            {"1 + 2", {"i32 3"}},
            {"5 - 7", {"i32 -2"}},
            {"2 * 3", {"i32 6"}},
            {"7 / 2", {"i32 3"}},
            {"1 + 2 * 3", {"i32 7"}},
            {"10 - 2 - 3", {"i32 5"}},

            // Comparing
            {"1 < 2", {"i1 true"}},
            {"2 <= 2", {"i1 true"}},
            {"1 > 2", {"i1 false"}},
            {"2 >= 3", {"i1 false"}},
            {"1 == 1", {"i1 true"}},
            {"1 != 1", {"i1 false"}},
            {"true == false", {"i1 false"}},

            // Unary
            {"-5", {"i32 -5"}},
            {"-(1 + 2)", {"i32 -3"}},
            {"-7 / 2", {"i32 -3"}},
            {"!true", {"i1 false"}},
            {"!(1 < 2)", {"i1 false"}},

            // Not supported
            {"nil", {"not supported yet"}},
            {"\"a\" + \"b\"", {"not supported yet"}},
            {"\"a\" == \"a\"", {"not supported yet"}},
        };

        compareAll(__func__, tests, [&](const std::string& code) { return exprToIR(code); });
    }

    void testPrograms() {
        std::vector<std::pair<std::string, std::vector<std::string>>> tests = {
            // Division by zero stops the program, so 9 is never printed
            {"var x = 0\nprint(10 / x)\nprint(9)", {"Fatal error: Division by zero\n"}},
            {"var x = 2\nprint(10 / x)\nprint(9)", {"5\n9\n"}},
            // The left side protects the right side
            {"var x = 0\nprint(x != 0 && 10 / x > 1)", {"false\n"}},

            // Printer
            {"print(true)", {"true\n"}},
            {"var x = 5\nprint(x < 3, x > 3)", {"false true\n"}},
            {"print(3)", {"3\n"}},
            {"print(\"abc\")", {"abc\n"}},
            {"print(\"3\")", {"3\n"}},
            {"print(1 + 2)", {"3\n"}},
            {"print(-6 / 2)", {"-3\n"}},
            {"print(1)\nprint(2)", {"1\n2\n"}},
            {"print()", {"\n"}},
            {"print(1, 2)", {"1 2\n"}},
            {"let x = 2\nprint(1 + x)", {"3\n"}},

            // Variables
            {"let x = 3\nprint(x)", {"3\n"}},
            {"let x: Int = 3\nprint(x + 1)", {"4\n"}},
            {"let x = 3\nlet y = x * 2\nprint(x, y)", {"3 6\n"}},
            {"let x = 5\nprint(-x)", {"-5\n"}},
            {"let x = 3\nprint(x + x)", {"6\n"}},
            {"var x = 3\nx = 5\nprint(x)", {"5\n"}},
            {"var x = 3\nx = x + 1\nprint(x)", {"4\n"}},

            // Blocks
            {"let x = 1\n{\nlet x = 2\nprint(x)\n}\nprint(x)", {"2\n1\n"}},
            {"var x = 1\n{\nx = 2\n}\nprint(x)", {"2\n"}},

            // IfStmt
            {"if 1 < 2 {\nprint(1)\n}\nprint(9)", {"1\n9\n"}},
            {"if 1 > 2 {\nprint(1)\n}\nprint(9)", {"9\n"}},
            {"let x = 3\nif x == 3 {\nprint(1)\n} else {\nprint(2)\n}\nprint(9)", {"1\n9\n"}},
            {"let x = 4\nif x == 3 {\nprint(1)\n} else {\nprint(2)\n}\nprint(9)", {"2\n9\n"}},
            {"let x = 4\nif x == 3 {\nprint(1)\n} else if x == 4 {\nprint(2)\n} else {\nprint(3)\n}", {"2\n"}},
            {"let x = 5\nif x == 3 {\nprint(1)\n} else if x == 4 {\nprint(2)\n} else {\nprint(3)\n}", {"3\n"}},

            // WhileStmt
            {"var x = 0\nwhile x < 3 {\nprint(x)\nx = x + 1\n}\nprint(9)", {"0\n1\n2\n9\n"}},
            {"while 1 > 2 {\nprint(1)\n}\nprint(9)", {"9\n"}},

            // ExprStmt
            {"1 + 2\nprint(9)", {"9\n"}},

            // FuncStmt
            {"func hi() {\nprint(1)\n}\nprint(9)", {"9\n"}},
            {"func hi() {\nprint(1)\n}\nhi()\nhi()\nprint(9)", {"1\n1\n9\n"}},

            // Return inside an if
            {"func a() -> Int {\nif 1 < 2 {\nreturn 1\n}\nreturn 2\n}\nprint(a())", {"1\n"}},
            {"func a() -> Int {\nif 1 > 2 {\nreturn 1\n} else {\nreturn 2\n}\n}\nprint(a())", {"2\n"}},
            // Leaving early skips the rest
            {"func h() {\nif 1 < 2 {\nreturn\n}\nprint(5)\n}\nh()\nprint(9)", {"9\n"}},

            // A function calling another function
            {"func hi() {\nprint(1)\n}\nfunc yo() {\nhi()\nprint(2)\n}\nyo()", {"1\n2\n"}},
            // A call inside an if
            {"func hi() {\nprint(1)\n}\nif 1 < 2 {\nhi()\n}\nprint(9)", {"1\n9\n"}},
            // Calling before it's declared
            {"hi()\nfunc hi() { print(1) }", {"1\n"}},

            // Parameters
            {"func add(a: Int, b: Int) -> Int {\nreturn a + b\n}\nprint(add(1, 2))", {"3\n"}},
            // Order matters
            {"func sub(a: Int, b: Int) -> Int {\nreturn a - b\n}\nprint(sub(5, 3))", {"2\n"}},
            // A function calling itself
            {"func fact(n: Int) -> Int {\nif n < 2 {\nreturn 1\n}\nreturn n * fact(n - 1)\n}\nprint(fact(5))", {"120\n"}},

            // Bool and String in functions
            {"func big(n: Int) -> Bool {\nreturn n > 10\n}\nprint(big(5), big(50))", {"false true\n"}},
            {"func show(a: Bool, s: String) {\nif a {\nprint(s)\n}\n}\nshow(true, \"yes\")\nshow(false, \"no\")", {"yes\n"}},
            {"func name() -> String {\nreturn \"zot\"\n}\nprint(name())", {"zot\n"}},

            // Global and local variables
            {"var x = 1\nfunc f() {\nprint(x)\n}\nf()", {"1\n"}},
            {"var x = 1\nfunc bump() {\nx = x + 1\n}\nbump()\nbump()\nprint(x)", {"3\n"}},
            // The inner x is a different one
            {"var x = 1\nfunc f() {\nvar x = 5\nprint(x)\n}\nf()\nprint(x)", {"5\n1\n"}},

            // && and ||
            {"print(true && false, true || false)", {"false true\n"}},
            // The right side is skipped when the left decides
            {"func yes() -> Bool {\nprint(1)\nreturn true\n}\nprint(false && yes())\nprint(true || yes())", {"false\ntrue\n"}},
            // And it runs when it's needed
            {"func yes() -> Bool {\nprint(1)\nreturn true\n}\nprint(true && yes())\nprint(false || yes())", {"1\ntrue\n1\ntrue\n"}},
            
            // Return
            {"func two() -> Int {\nreturn 2\n}\nprint(two())", {"2\n"}},
            {"func two() -> Int {\nreturn 2\n}\nprint(two() + 1)", {"3\n"}},
            {"func hi() {\nprint(1)\nreturn\n}\nhi()\nprint(9)", {"1\n9\n"}},

            // A let in a long loop reuses one spot, so the stack doesn't run out
            {"var i = 0\nwhile i < 3000000 {\nlet y = i\ni = y + 1\n}\nprint(i)", {"3000000\n"}},

            // Not supported
            {"var x: Int", {"not supported yet"}},
        };

        compareAll(__func__, tests, [&](const std::string& code) { return runProgram(code); });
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

    std::vector<std::string> parseToString(const std::string& code) {
        lastError = "";
        Scanner scanner;
        Parser parser;
        parser.tokens = scanner.scan(code);
        try {
            std::vector<std::string> result;
            for (const StmtPtr& stmt : parser.parse()) result.push_back(stmt->toString());
            return result;
        } catch (const std::runtime_error& e) {
            lastError = e.what();
            return {};
        }
    }

    std::vector<std::string> semaErrors(const std::string& code) {
        lastError = "";
        Scanner scanner;
        Parser parser;
        Sema sema;
        parser.tokens = scanner.scan(code);
        try {
            std::vector<StmtPtr> stmts = parser.parse();
            checkAll(stmts, sema);
            return {};
        } catch (const std::runtime_error& e) {
            return {e.what()};
        }
    }

    std::vector<std::string> exprToIR(const std::string& code) {
        lastError = "";
        Scanner scanner;
        Parser parser;
        CodeGen gen;
        gen.begin();
        parser.tokens = scanner.scan(code);
        try {
            llvm::Value* value = parser.expr()->codegen(gen);
            std::string text;
            llvm::raw_string_ostream out(text);
            value->printAsOperand(out);
            return {text};
        } catch (const std::runtime_error& e) {
            return {e.what()};
        }
    }

    // Run a program and give back what it printed
    std::vector<std::string> runProgram(const std::string& code) {
        lastError = "";
        Scanner scanner;
        Parser parser;
        CodeGen gen;
        parser.tokens = scanner.scan(code);
        try {
            gen.begin();
            codegenAll(parser.parse(), gen);
            gen.end();
            gen.save("out.ll");
        } catch (const std::runtime_error& e) {
            return {e.what()};
        }

        // lli is LLVM's tool that runs a .ll file directly
        FILE* program = popen("/opt/homebrew/opt/llvm/bin/lli out.ll", "r");
        std::string printed;
        for (int c; (c = fgetc(program)) != EOF; ) printed += (char)c;
        pclose(program);
        return {printed};
    }

    // Generic helper test functions
    template <typename T, typename Fn>
    void compareAll(const std::string& name, const std::vector<std::pair<std::string, std::vector<T>>>& tests, Fn scan) {
        size_t passed = 0;

        for (const auto& [code, expected] : tests) {
            if (compare(expected, scan(code))) passed++;
            else std::cerr << "  in test: " << code << "\n  " << lastError << "\n";
        }

        std::cout << (passed == tests.size() ? GREEN : RED)
          << std::format("{:<20} {:>2}/{:>2} passed", name, passed, tests.size())
          << RESET << "\n";    
    }

    template <typename T>
    bool compare(const std::vector<T>& expected, const std::vector<T>& actual) {
        if (expected.size() != actual.size()) {
            std::cerr << RED << "FAILED" << RESET
                        << std::format(". Expected size: {}, Actual size: {}\n",
                                        expected.size(), actual.size());
            std::cerr << "Actual: ";
            for (const auto& a : actual) std::cerr << a << " ";
            std::cerr << "\n";
            return false;
        }

        for (size_t i = 0; i < expected.size(); i++) {
            if (expected[i] != actual[i]) {
                std::cerr << RED << "FAILED" << RESET << std::format("FAILED at index {}. Expected: {}, Actual: {}\n",
                                        i, expected[i], actual[i]);
                return false;
            }
        }

        //std::cout << "PASSED\n";
        return true;
    }
};