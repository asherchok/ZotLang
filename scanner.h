#pragma once
#include <string>
#include <vector>
#include <iostream>
#include <cstdint>
#include <format>

#include "token_type.h"
#include "token.h"

// Next: parser.h to ensure what was read into makes sense

struct Scanner {
    std::vector<Token> tokens;
    std::string source;
    size_t start = 0, current = 0;
    int line = 1, column = 1, startLine = 1;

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
                else error(std::format("Unexpected character: {}", ch));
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
        while (isAsciiAlpha(peek()) || isDigit(peek())) advance();

        auto it = KEYWORDS.find(lexeme());
        if (it != KEYWORDS.end()) addToken(it->second);   // "let" -> LET
        else                      addToken(TokenType::IDENTIFIER);
    }

    bool hadError = false;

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
    size_t decodeAt(size_t pos, uint32_t& cp) { return 0; }

    // decodeAt(current, cp) without consuming.
    size_t peekCodePoint(uint32_t& cp) { return 0; }

    // Consume `len` bytes of one code point.
    void advanceCodePoint(size_t len) {}

    // Swift's identifier-head ranges.
    static bool isIdentifierHead(uint32_t cp) { return false; }

    // identifier-head + digits + combining marks.
    static bool isIdentifierChar(uint32_t cp) { return false; }

    // ---- Errors ----

    // Print "[line:col] Error: msg" to stderr, set hadError, keep going.
    void error(const std::string& message) {
        std::cerr << std::format("[ERROR on Line {}, Column {}]: {}\n", line, column, message);
        hadError = true;
    }
};