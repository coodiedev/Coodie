#pragma once

#include <string>
#include <vector>

enum class TokenType {
    BTW,
    LET,
    IF_BTW,
    IDENTIFIER,
    NUMBER,
    ASSIGN,
    PLUS,
    MINUS,
    LPAREN,
    RPAREN,
    LBRACE,
    RBRACE,
    NEXT_LINE,
    PRINT,
    STRING,
    END_OF_FILE,
    UNKNOWN
};

struct Token {
    TokenType type;
    std::string value;
};

inline unsigned char ucharAt(const std::string& s, size_t i) {
    return static_cast<unsigned char>(s[i]);
}

std::string tokenTypeToString(TokenType type);
std::vector<Token> tokenizer(const std::string& source);