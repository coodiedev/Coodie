#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>
#include <map>
#include <cctype>
#include <variant>
#include "Lexer.hpp"
<<<<<<< Updated upstream
#ifdef _WIN32c
#include <windows.h>
#endif
int evalExpr(const std::vector<Token>& tokens, size_t& pos, std::map<std::string, int>& vars);
=======

using Value = std::variant<int, std::string>;
int evalExpr(const std::vector<Token>& tokens, size_t& pos, std::map<std::string, Value>& vars);

>>>>>>> Stashed changes
int main(int argc, char* argv[]) {
    if(argc < 2)
    {
        std::cerr << "Please Enter a File";
        return 1;
    }
    std::string filename = argv[1];
    std::fstream file(filename);
    if(!file)
    {
        std::cout << "Could not open file: " << "<" << filename << ">" << "\n";
        return 1;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    std::string source = buffer.str();
    std::vector<Token> tokens = tokenizer(source);
<<<<<<< Updated upstream
    std::map<std::string, int> vars;
=======
    std::map<std::string, Value> vars;
>>>>>>> Stashed changes
    for (size_t i = 0; i < tokens.size(); ) {
        if (i + 3 < tokens.size() &&
            tokens[i].type == TokenType::BTW &&
            tokens[i + 1].type == TokenType::LET &&
            tokens[i + 2].type == TokenType::IDENTIFIER &&
            tokens[i + 3].type == TokenType::ASSIGN) {

            std::string name = tokens[i + 2].value;
            size_t pos = i + 4;
<<<<<<< Updated upstream
            vars[name] = evalExpr(tokens, pos, vars);
=======

            if (pos < tokens.size() && tokens[pos].type == TokenType::STRING) {
                vars[name] = tokens[pos].value; // Stores as std::string
                pos++;
            } 
            else {
                vars[name] = evalExpr(tokens, pos, vars); // Stores as int
            }

>>>>>>> Stashed changes

            while (pos < tokens.size() && tokens[pos].type != TokenType::NEXT_LINE) pos++;
            if (pos < tokens.size() && tokens[pos].type == TokenType::NEXT_LINE) pos++;
            i = pos;
        }
        else if (i + 1 < tokens.size() && tokens[i].type == TokenType::PRINT) {
            size_t pos = i + 1;
<<<<<<< Updated upstream
            if (pos < tokens.size() && tokens[pos].type == TokenType::LPAREN) pos++;

            int out = evalExpr(tokens, pos, vars);
            std::cout << out << "\n";
=======
            if (pos < tokens.size() && tokens[pos].type == TokenType::LPAREN) pos++; // <-- Needed for btwprint(x);

            if (pos < tokens.size() && tokens[pos].type == TokenType::STRING) {
                std::cout << "btw " << tokens[pos].value << "\n";
                pos++;
            }
            auto it = vars.find(tokens[pos].value);
            if (it != vars.end() && std::holds_alternative<std::string>(it->second)) {
                std::cout << "btw " << std::get<std::string>(it->second) << "\n";
                pos++;
            }
            else if (pos < tokens.size() && (tokens[pos].type == TokenType::IDENTIFIER || tokens[pos].type == TokenType::NUMBER)) {
                int out = evalExpr(tokens, pos, vars);
                std::cout << "btw " << out << "\n";
            }
>>>>>>> Stashed changes

            while (pos < tokens.size() && tokens[pos].type != TokenType::NEXT_LINE) pos++;
            if (pos < tokens.size() && tokens[pos].type == TokenType::NEXT_LINE) pos++;
            i = pos;
        }
<<<<<<< Updated upstream
=======

>>>>>>> Stashed changes
        else if (tokens[i].type == TokenType::IF_BTW) {
            size_t pos = i + 1;
            if (pos < tokens.size() && tokens[pos].type == TokenType::LPAREN) pos++;

            int cond = evalExpr(tokens, pos, vars);
            while (pos < tokens.size() && tokens[pos].type != TokenType::LBRACE) pos++;

            if (cond != 0) {
                i = pos + 1;
            } else {
                int depth = 0;
                while (pos < tokens.size()) {
                    if (tokens[pos].type == TokenType::LBRACE) depth++;
                    else if (tokens[pos].type == TokenType::RBRACE) {
                        depth--;
                        if (depth == 0) { pos++; break; }
                    }
                    pos++;
                }
                i = pos;
            }
        }
        
        else if (i + 1 < tokens.size() &&tokens[i].type == TokenType::IDENTIFIER &&
                tokens[i + 1].type == TokenType::ASSIGN) {

            std::string name = tokens[i].value;
            size_t pos = i + 2;
<<<<<<< Updated upstream
            vars[name] = evalExpr(tokens, pos, vars);
=======
            if (pos < tokens.size() && tokens[pos].type == TokenType::STRING) 
            {
                vars[name] = tokens[pos].value;
                pos++;
            }
            else 
            {
                vars[name] = evalExpr(tokens, pos, vars);
            }
>>>>>>> Stashed changes

            while (pos < tokens.size() && tokens[pos].type != TokenType::NEXT_LINE) pos++;
            if (pos < tokens.size() && tokens[pos].type == TokenType::NEXT_LINE) pos++;
            i = pos;
        }
        else {
            i++;
        }
    }

    return 0;
}
<<<<<<< Updated upstream
int evalExpr(const std::vector<Token>& tokens, size_t& pos, std::map<std::string, int>& vars) {
        int value = 0;
    
        if (pos < tokens.size() && tokens[pos].type == TokenType::NUMBER) {
            value = std::stoi(tokens[pos].value);
            pos++;  
        } else if (pos < tokens.size() && tokens[pos].type == TokenType::IDENTIFIER) {
            value = vars[tokens[pos].value];
            pos++;
        }
    
        while (pos < tokens.size() &&
               (tokens[pos].type == TokenType::PLUS || tokens[pos].type == TokenType::MINUS)) {
            TokenType op = tokens[pos].type;
            pos++; // skip + or -
    
            int right = 0;
            if (pos < tokens.size() && tokens[pos].type == TokenType::NUMBER) {
                right = std::stoi(tokens[pos].value);
                pos++;
            } else if (pos < tokens.size() && tokens[pos].type == TokenType::IDENTIFIER) {
                right = vars[tokens[pos].value];
                pos++;
            }
    
            if (op == TokenType::PLUS)  value += right;
            if (op == TokenType::MINUS) value -= right;
        }
    
        return value;
    }
=======
int evalExpr(const std::vector<Token>& tokens, size_t& pos, std::map<std::string, Value>& vars) {
    int value = 0;

    if (pos < tokens.size() && tokens[pos].type == TokenType::NUMBER) {
        value = std::stoi(tokens[pos].value);
        pos++;  
    } else if (pos < tokens.size() && tokens[pos].type == TokenType::IDENTIFIER) {
        if (std::holds_alternative<int>(vars[tokens[pos].value])) {
            value = std::get<int>(vars[tokens[pos].value]);
        }
        pos++;
    }

    while (pos < tokens.size() && (tokens[pos].type == TokenType::PLUS || tokens[pos].type == TokenType::MINUS)) {
        TokenType op = tokens[pos].type;
        pos++;

        int right = 0;
        if (pos < tokens.size() && tokens[pos].type == TokenType::NUMBER) {
            right = std::stoi(tokens[pos].value);
            pos++;
        } else if (pos < tokens.size() && tokens[pos].type == TokenType::IDENTIFIER) {
            if (std::holds_alternative<int>(vars[tokens[pos].value])) {
                right = std::get<int>(vars[tokens[pos].value]);
            }
            pos++;
        }

        if (op == TokenType::PLUS)  value += right;
        if (op == TokenType::MINUS) value -= right;
    }
    return value;
}

>>>>>>> Stashed changes
