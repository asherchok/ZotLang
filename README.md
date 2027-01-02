<p align="center">
  <img src="assets/zotlang.png" alt="An anteater waving hi" width="200">
</p>

<h1 align="center">ZotLang</h1>

ZotLang compiles a small subset of Swift to native programs. I wrote the scanner, parser, type checker and code generator in C++20, without a parser generator. LLVM does the rest.

## Example

```swift
var i = 0
while i < 10 {
    print(fib(i))
    i = i + 1
}

func fib(n: Int) -> Int {
    if n < 2 {
        return n
    }
    return fib(n - 1) + fib(n - 2)
}
```

This prints the first ten Fibonacci numbers, one per line: 0, 1, 1, 2, 3, 5, 8, 13, 21, 34.

Mistakes are caught before the program runs:

```swift
let age = 20
let name = "Zot"
print(age + name)
```

```
[Line 3] binary operator '+' cannot be applied to operands of type 'Int' and 'String'
```

## What it supports

- `Int`, `Bool` and `String`
- `let` and `var`, local and global
- `if`, `else` and `while`
- Functions, recursion, and calling a function before it's declared
- `&&` and `||` with short-circuiting
- A run-time check for division by zero

## How it works

    source -> Scanner -> Parser -> Sema -> CodeGen -> LLVM -> program

| Stage | File | Job |
|---|---|---|
| Scanner | `scanner.h` | text to tokens |
| Parser | `parser.h` | tokens to a tree |
| Sema | `sema.h`, plus `check()` in each node | find mistakes, such as wrong types |
| CodeGen | `codegen.h`, plus `codegen()` in each node | tree to LLVM IR |

## Build and run

Tested on an Apple Silicon Mac with LLVM 23.1.3 from Homebrew.

```bash
brew install llvm
clang++ @compile_flags.txt src/main.cpp -L/opt/homebrew/opt/llvm/lib -lLLVM -o zotlang
```

Then try an example:

```bash
./zotlang examples/example1.zotl && clang -Wno-override-module out.ll -o out && ./out
```

- `example1.zotl`: the basics
- `example2.zotl`: Fibonacci, called before it's declared
- `example3.zotl`: a mistake, caught before the program runs
- `demo.zotl`: yours to edit

To play along, change `demo.zotl` and run it the same way. Stick to what's listed under "What it supports", and call functions without labels: `fib(10)`, not `fib(n: 10)`.

Run the tests:

```bash
./zotlang
```

## Not supported

- Variables without a starting value: `var x: Int`
- String operators: `"a" + "b"`, `"a" == "b"`
- `nil`
- Argument labels: `fib(n: 10)`
- Functions named `main` or `printf`

## How it came together

I spent a summer going through ToyLang, a compiler written by my mentor, Jim Haungs. On November 20 I wrote a one-page scope for ZotLang, where LLVM was only a "nice to have". In December I drafted the grammar with Jim's feedback, and I built most of the compiler in the last week of the year.

Without that groundwork, I couldn't have followed the hard parts, or noticed when the AI was wrong.

## What I learned

The LLVM part was the hardest. I already knew some NASM, where you mostly need to know your registers, `mov`, `cmp` and the jumps. LLVM makes you think differently: every block must say where it goes next, even when the program can never get there. `CreateUnreachable` made no sense to me until I understood that.

The documentation was hard to find my way around. Kaleidoscope, LLVM's own tutorial, was not an easy read, and Stack Overflow rarely had answers to questions this niche.

The most fun part was Sema, the type checker.

I also changed my mind about comments. Back in the day, ChatGPT used to put them on every line, so I associated lots of comments with slop code. But as this project got more conceptually complicated, good variable names alone didn't save me. I needed context. Once Sema started connecting everything, I kept hovering over names in VS Code to remember what they did. Often the tooltip told me nothing useful, because I'd written the comment beside the name instead of above it. It annoyed me enough that I had Claude go through the whole codebase and move them.

Swift's own [API Design Guidelines](https://www.swift.org/documentation/api-design-guidelines/) ask for both: clear names, and a documentation comment for every declaration. People like to say those comments are a waste of space, especially now that AI can explain code for you. I don't think they've noticed how nice it is to hover over a name, anywhere in the codebase, and just know what it does.

## How I used AI

I wrote this with Claude as a coach. It explained ideas, reviewed my code and suggested snippets, some of which are in the code. I also read Google's AI overviews while searching.

It wasn't always right, and I argued with it. These pushbacks changed the code:

### "See if someone else already does it"

Swift lets you write `let π = 3`, so ZotLang does too. But C++ sees `π` as two separate bytes, `CF 80`, and my scanner thought they were two unknown characters.

Claude's plan was for me to decode the bytes by hand:

```
(0x0F << 6) | (0x80 & 0x3F) = 0x3C0
```

I didn't want code in my scanner that I didn't really understand, for a problem other people had already solved. So I did it the good old programmer way and looked for a library. Claude suggested utf8proc, but I found [utfcpp](https://github.com/nemtrif/utfcpp), which is only headers, so there's nothing extra to install.

The library only says which character it is. Whether Swift allows that character in a name is still my scanner's job.

### "Why would `decl()` call `block()`?"

I wrote ZotLang's grammar before its parser, and I wanted each rule to become one function. These are two of the rules:

```
decl -> varDecl | funcDecl | stmt
stmt -> assignStmt | exprStmt | ifStmt | printStmt | returnStmt | whileStmt | block
```

I had just written `block()`, which parses `{ }`, and asked Claude to review it. It said the function was right but nothing called it yet, and told me to add a case for it in `decl()`.

That would have worked. But my grammar says `decl` can only reach `block` through `stmt`, and I didn't have a `stmt()` yet. I was letting `decl()` do both jobs.

So instead of adding the line, I asked why it should go there at all. That's how `decl()` and `stmt()` became two functions, and why the parser still reads like the grammar.

### "I don't think your reasoning is solid"

In a call like `add(1, 2)`, the parser stores `add` as a general `Expr`. To look up the function, the type checker needs its name, and only a `VariableExpr` has one. So the `Expr` has to be cast.

Claude suggested `dynamic_cast`, and said that by that point we could be sure it was a `VariableExpr`. I asked why not `static_cast`, then. It said a failed `dynamic_cast` gives you `nullptr`, which you can check for, and added the check its first snippet didn't have:

```cpp
auto* variable = dynamic_cast<VariableExpr*>(callee.get());
if (!variable) throw std::runtime_error("can only call a function by its name");
```

I still didn't think the reasoning was solid. If we're sure, `static_cast` does the same job. **A reason that works for both options isn't a reason to pick one.** Claude agreed, but still recommended keeping the check, in case functions can return functions one day. I went with it and moved on.

Then this exchange came back to me while I was writing this README, and I changed it:

```cpp
auto* variable = static_cast<VariableExpr*>(callee.get());
```

A `dynamic_cast` tells the reader "this might not be a `VariableExpr`", and sends them looking for a case that doesn't exist. A `static_cast` says what we actually know.

### "Well ackshually", that's a parameter

Before I started, I wrote down a question on my website: why do compiler engineers care that parameters and arguments aren't interchangeable terms? I found out by being that person.

I was writing the code for function declarations, and Claude named a parameter's value `arg`. But this wasn't the call, so why were we using the word "arg" at all? Well ackshually, they're technically not the same thing:

```swift
func add(a: Int, b: Int) -> Int {   // a and b are parameters
    return a + b
}

add(1, 2)                           // 1 and 2 are arguments
```

The BNF doesn't even describe them the same way:

```
parameters -> IDENTIFIER COLON type ( COMMA IDENTIFIER COLON type )*
arguments  -> expr ( COMMA expr )*
```

A parameter is a name and a type. An argument is any expression: `1`, `x + 2`, or even another call. They're fundamentally different things, so one rule can't stand in for the other. `add(a: Int, b: Int)` isn't a valid call, and `func add(1, 2)` isn't a valid declaration. `print` can reuse `arguments`, because it takes expressions too, but it could never use `parameters`.

Matter of fact, they're not even handled in the same place. `CallExpr` works out the arguments and sends them. `FuncStmt` makes a spot for each parameter and saves what arrived. If you call both of them "arg", it's hard to tell which side you're on.

Claude agreed and renamed it `incoming`, which is still its name in `FuncStmt`.

In its defence, LLVM does it too: a function reads its own parameters with `getArg(i)`. So, LLVM: well ackshually...

## Credits

- **Jim Haungs**, my mentor, for a summer of going through his compiler ToyLang with me, and for the back and forth on ZotLang's grammar
- *Crafting Interpreters* by Robert Nystrom, and *Compilers: Principles, Techniques, and Tools* (the dragon book)
- [LLVM](https://llvm.org) for turning the IR into machine code
- [utfcpp](https://github.com/nemtrif/utfcpp) for reading Unicode text