#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

int main() {
#ifdef _WIN32
    SetConsoleTitleA("CShell");
#endif
    std::string line;
    std::vector<std::string> words;
    std::string word;

    while (true) {
        words.clear();

        std::error_code prompt_ec;
        fs::path cwd = fs::current_path(prompt_ec);
        if (prompt_ec) {
            std::cout << "? > " << std::flush;
        } else {
            std::cout << cwd.string() << "> " << std::flush;
        }

        if (!std::getline(std::cin, line)) {
            break;
        }

        std::istringstream iss(line);
        while (iss >> word) {
            words.push_back(word);
        }

        if (words.empty()) {
            continue;
        }

        if (words[0] == "exit") {
            break;
        }
        if (words[0] == "chuss") {
            std::cout << "rafa sab chuss ha\n";
        }
        if (words[0] == "clear") {
            std::system("cls");
        }
        if (words[0] == "echo" || words[0] == "Echo") {
            for (size_t i = 1; i < words.size(); i++) {
                std::cout << words[i] << " ";
            }
            std::cout << "\n";
        }
        else if (words[0] == "ls") {
            std::error_code ec;
            for (const auto& entry : fs::directory_iterator(".", ec)) {
                std::cout << entry.path().filename().string();
                if (entry.is_directory(ec)) {
                    std::cout << "/";
                }
                std::cout << "\n";
            }
            if (ec) {
                std::cout << "ls error: " << ec.message() << "\n";
            }
        }
        else if (words[0] == "cd") {
            std::error_code ec;
            if (words.size() < 2) {
                std::cout << "Usage: cd <folder>\n";
            } else {
                fs::current_path(words[1], ec);
                if (ec) {
                    std::cout << "cd error: " << ec.message() << "\n";
                }
            }
        }
    }

    return 0;
}