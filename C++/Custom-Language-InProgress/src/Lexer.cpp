#include <unordered_map>
#include <cctype>
#include "Lexer.hpp"
std::vector<Token> tokenizer(const std::string& source)
{
    std::vector<Token> tokens;
    size_t pos = 0;
   static const std::unordered_map<std::string, TokenType> keywords ={
    {"btw", TokenType::BTW},
    {"let", TokenType::LET},
    {"btwif", TokenType::IF_BTW},
    {"btwprint", TokenType::PRINT}
    };
    while(pos < source.length())
    {
        unsigned char current = static_cast<unsigned char>(source[pos]);
        if (std::isspace(current)) {
            pos++;
            continue;
        }
        if (std::isdigit(current)) {
            std::string numStr;
            while (pos < source.length() && std::isdigit(ucharAt(source, pos))) {
                numStr += source[pos++];
            }
            tokens.push_back({TokenType::NUMBER, numStr});
            continue;
        }
        if (std::isalpha(current) || current == '_') {
            std::string word;
            while (pos < source.length() && (std::isalnum(ucharAt(source, pos)) || source[pos] == '_' || source[pos] == '.')) {
                word += source[pos++];
            }

            auto it = keywords.find(word);
            if (it != keywords.end()) {
                tokens.push_back({it->second, word});
            }
            else {
                tokens.push_back({TokenType::IDENTIFIER, word});
            }
            continue;
        }
        if (current == '"') {
            pos++;
            std::string strVal;
            while (pos < source.length() && source[pos] != '"') {
                strVal += source[pos++];
            }
            if (pos < source.length() && source[pos] == '"') {
                pos++;
            }
            tokens.push_back({TokenType::STRING, strVal});
            continue;
        }
        switch (current) {
            case '=': tokens.push_back({TokenType::ASSIGN, "="}); break;
            case '+': tokens.push_back({TokenType::PLUS, "+"}); break;
            case '-': tokens.push_back({TokenType::MINUS, "-"}); break;
            case '(': tokens.push_back({TokenType::LPAREN, "("}); break;
            case ')': tokens.push_back({TokenType::RPAREN, ")"}); break;
            case '{': tokens.push_back({TokenType::LBRACE, "{"}); break;
            case '}': tokens.push_back({TokenType::RBRACE, "}"}); break;
            case ';': tokens.push_back({TokenType::NEXT_LINE, ";"}); break;
            default:  tokens.push_back({TokenType::UNKNOWN, std::string(1, current)}); break;
        }
        pos++;
    }

    tokens.push_back({TokenType::END_OF_FILE, ""});
    return tokens;


}

std::string tokenTypeToString(TokenType type) {
    switch (type) {
        case TokenType::BTW: return "BTW";
        case TokenType::LET: return "LET";
        case TokenType::IF_BTW: return "IF_BTW";
        case TokenType::IDENTIFIER: return "IDENTIFIER";
        case TokenType::NUMBER: return "NUMBER";
        case TokenType::ASSIGN: return "ASSIGN";
        case TokenType::PLUS: return "PLUS";
        case TokenType::MINUS: return "MINUS";
        case TokenType::LPAREN: return "LPAREN";
        case TokenType::RPAREN: return "RPAREN";
        case TokenType::LBRACE: return "LBRACE";
        case TokenType::RBRACE: return "RBRACE";
        case TokenType::END_OF_FILE: return "EOF";
        case TokenType::NEXT_LINE: return "NEXT_LINE";
        case TokenType::PRINT: return "PRINT";
        case TokenType::STRING: return "STRING";
        default: return "UNKNOWN";
    }
}