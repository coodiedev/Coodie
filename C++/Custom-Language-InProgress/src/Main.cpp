#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>
#include <unordered_map>
#include <cctype>
#include "Lexer.hpp"
#ifdef _WIN32c
#include <windows.h>
#endif

int main(int argc, char* argv[]) {
    std::string line;
    std::vector<std::string> words;
    std::string word;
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
    for (const auto& t : tokens) {
        std::cout << tokenTypeToString(t.type) << ": " << t.value << "\n";
    }

    return 0;
}