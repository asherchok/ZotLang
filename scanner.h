#pragma once
#include <string>
#include <vector>
#include <iostream>
#include <cstdint>
#include <format>
#include <utf8.h>

#include "token_type.h"
#include "token.h"

// Next: parser.h to ensure what was read into makes sense

struct Scanner {
    std::vector<Token> tokens;
    std::string source;
    size_t start = 0, current = 0;
    int line = 1, column = 1, startLine = 1;
    bool hadError = false;

    //void scan(std::string content) {
    std::vector<Token> scan(std::string content) {
        source = content;

        return scanTokens();
    }

private:
    std::vector<Token> scanTokens() {
        while (!eol()) {
            start = current;
            startLine = line;
            scanToken();
        }
        insertNewline();

        tokens.push_back(
            Token(TokenType::END_OF_FILE, "", std::monostate{}, line)
        );
        return tokens;
    }
    
    void scanToken() {
        char ch = advance();

        switch (ch) {
            case '(': addToken(TokenType::LEFT_PAREN); break;
            case ')': addToken(TokenType::RIGHT_PAREN); break;
            case '{': addToken(TokenType::LEFT_BRACE); break;
            case '}': insertNewline(); addToken(TokenType::RIGHT_BRACE); break;
            //case '.': addToken(TokenType::DOT); break; Not in grammar
            case ',': addToken(TokenType::COMMA); break;
            case '+': addToken(TokenType::PLUS); break;
            //case ';': addToken(TokenType::SEMICOLON); break; omitted
            case '*': addToken(TokenType::STAR); break;
            case ':': addToken(TokenType::COLON); break;
            // Special cases that we need to check
            case '=': addToken((match('=')) ? TokenType::EQUAL_EQUAL : TokenType::EQUAL); break;
            case '!': addToken((match('=')) ? TokenType::BANG_EQUAL : TokenType::BANG); break;
            case '<': addToken((match('=')) ? TokenType::LESS_EQUAL : TokenType::LESS); break;
            case '>': addToken((match('=')) ? TokenType::GREATER_EQUAL : TokenType::GREATER); break;
            case '-': addToken((match('>')) ? TokenType::ARROW : TokenType::MINUS); break;
            case '&':
                if (match('&')) {
                    addToken(TokenType::AND_AND);
                } else {
                    error("Unexpected '&'. Did you mean '&&'?");
                }
                break;
            case '|':
                if (match('|')) {
                    addToken(TokenType::OR_OR);
                } else {
                    error("Unexpected '|'. Did you mean '||'?");
                }
                break;
            case '/':
                // Ignore comments. Single-line comments for now.
                if (match('/')) {
                    while (peek() != '\n' && !eol()) advance();
                } else {
                    addToken(TokenType::SLASH);
                }
                break;
            // Skip white space
            case ' ':
            case '\t':
            case '\r':
                break;
            case '\n': addToken(TokenType::NEWLINE); break;
            case '"': string(); break;
            default:
                if (isDigit(ch)) number();
                else if (isAsciiAlpha(ch)) identifier();
                else {
                    // Should be unicode
                    uint32_t cp = 0;
                    size_t len = decodeAt(start, cp);
                    if (len == 0) {
                        error("Invalid UTF-8");
                    } else {
                        current = start + len;        // move past the whole character
                        if (isIdentifierHead(cp)) identifier();
                        else error("Unexpected character: " + lexeme());
                    }
                }
                break;
        }
    }

    void string() {
        while (peek() != '"' && !eol()) advance();

        if (eol()) { error("Unterminated string, missing closing \""); return; }

        advance();
        // Nystrom: Trim surrounding quotes
        addToken(TokenType::STRING, source.substr(start + 1, current - start - 2));
    }

    void number() {
        while (isDigit(peek())) advance();
        if (peek() == '.') error("Not implementing floats.");

        try {
            addToken(TokenType::NUMBER, std::stoi(lexeme()));
        } catch (const std::out_of_range&) {
            error("Integer too large: " + lexeme());
        }
    }

    void identifier() {
        //while (isAsciiAlpha(peek()) || isDigit(peek())) advance();
        uint32_t cp = 0;
        size_t len = peekCodePoint(cp);            // look at the next character
        while (len > 0 && isIdentifierChar(cp)) {
            advanceCodePoint(len);                 // accept it
            len = peekCodePoint(cp);               // look at the one after
        }
        
        auto it = KEYWORDS.find(lexeme());
        if (it != KEYWORDS.end()) addToken(it->second);   // "let" -> LET
        else                      addToken(TokenType::IDENTIFIER);
    }

    bool eol() { return current >= source.length(); }

    // ---- Cursor (byte level) ----
    // Current byte, not consumed. '\0' at end.
    char peek() { return eol() ? '\0' : source[current]; }

    // Byte after current, not consumed. '\0' past end.
    char peekNext() {
        if (current + 1 >= source.length()) return '\0';
        return source[current + 1];
    }

    // Consume and return one byte. Update line/column here.
    char advance() {
        if (peek() == '\n') { line++; column = 1; }
        else column++;
        return source[current++];
    }

    void addToken(TokenType type) { addToken(type, std::monostate{}); }

    void addToken(TokenType type, std::variant<std::monostate, int, std::string> literal) {
        tokens.push_back(Token(type, lexeme(), literal, startLine));
    }

    void insertNewline() {
        if (tokens.empty() || tokens.back().type == TokenType::NEWLINE) return;
        tokens.push_back(Token(TokenType::NEWLINE, "\n", std::monostate{}, startLine));
    }

    // Consume next byte only if it equals `expected`.
    bool match(char expected) {
        if (eol() || source[current] != expected) return false;
        advance();
        return true;
    }

    // Source text of the current token: [start, current).
    std::string lexeme() {
        return source.substr(start, current - start);
    }

    // ---- ASCII classification ----

    // digit -> '0'...'9'
    static bool isDigit(char c) {
        return '0' <= c && c <= '9';
    }

    // alpha -> 'a' ... 'z' | 'A' ... 'Z' | '_'
    static bool isAsciiAlpha(char c) {
        return ('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') || (c == '_');
    }

    // ---- UTF-8 / Unicode ----

    // Decode one code point at byte `pos` into `cp`.
    // Return its byte length (1-4), or 0 if invalid UTF-8.
    size_t decodeAt(size_t pos, uint32_t& cp) {
        if (pos >= source.size()) return 0;

        auto begin = source.begin() + pos;
        auto it = begin; // Iterator
        try {
            // try read one character into cp and moves it past it to byte 6
            cp = utf8::next(it, source.end());
        } catch (const utf8::exception&) {
            return 0;
        }

        return it - begin; // bytes used
    }

    // decodeAt(current, cp) without consuming.
    size_t peekCodePoint(uint32_t& cp) { return decodeAt(current, cp); }

    // Consume `len` bytes of one code point.
    void advanceCodePoint(size_t len) {
        current += len;   // move past all its bytes
        column++;         // but it's only one character
    }

    // https://docs.swift.org/latest/documentation/the-swift-programming-language/lexicalstructure/#Identifiers
    // Swift's identifier-head ranges below U+10000: {first, last}, both included.
    static constexpr std::pair<uint32_t, uint32_t> HEAD_RANGES[] = {
        {0x00A8, 0x00A8}, {0x00AA, 0x00AA}, {0x00AD, 0x00AD}, {0x00AF, 0x00AF},
        {0x00B2, 0x00B5}, {0x00B7, 0x00BA}, {0x00BC, 0x00BE}, {0x00C0, 0x00D6},
        {0x00D8, 0x00F6}, {0x00F8, 0x00FF}, {0x0100, 0x02FF}, {0x0370, 0x167F},
        {0x1681, 0x180D}, {0x180F, 0x1DBF}, {0x1E00, 0x1FFF}, {0x200B, 0x200D},
        {0x202A, 0x202E}, {0x203F, 0x2040}, {0x2054, 0x2054}, {0x2060, 0x206F},
        {0x2070, 0x20CF}, {0x2100, 0x218F}, {0x2460, 0x24FF}, {0x2776, 0x2793},
        {0x2C00, 0x2DFF}, {0x2E80, 0x2FFF}, {0x3004, 0x3007}, {0x3021, 0x302F},
        {0x3031, 0x303F}, {0x3040, 0xD7FF}, {0xF900, 0xFD3D}, {0xFD40, 0xFDCF},
        {0xFDF0, 0xFE1F}, {0xFE30, 0xFE44}, {0xFE47, 0xFFFD},
    };

    // Combining marks: allowed inside a name, but not as its first character.
    static constexpr std::pair<uint32_t, uint32_t> COMBINING_RANGES[] = {
        {0x0300, 0x036F}, {0x1DC0, 0x1DFF}, {0x20D0, 0x20FF}, {0xFE20, 0xFE2F},
    };

    static bool isIdentifierHead(uint32_t cp) {
        if (cp < 0x80) return isAsciiAlpha(cp);                                  // a-z, A-Z, _
        if (0x10000 <= cp && cp <= 0xEFFFD) return (cp & 0xFFFF) <= 0xFFFD;      // emojis etc

        for (const auto& [first, last] : HEAD_RANGES) {
            if (first <= cp && cp <= last) return true;
        }

        return false;
     }

    // identifier-head + digits + combining marks.
    static bool isIdentifierChar(uint32_t cp) {
        if (isIdentifierHead(cp)) return true;       // anything that can start a name
        if ('0' <= cp && cp <= '9') return true;     // digits

        for (const auto& [first, last] : COMBINING_RANGES) {
            if (first <= cp && cp <= last) return true;
        }

        return false;
    }

    // ---- Errors ----

    // Print "[line:col] Error: msg" to stderr, set hadError, keep going.
    void error(const std::string& message) {
        std::cerr << std::format("[ERROR on Line {}, Column {}]: {}\n", line, column, message);
        hadError = true;
    }
};