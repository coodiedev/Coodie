#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <fstream>
#include <filesystem>
#include <cctype>

namespace fs = std::filesystem;

std::string xor_and_to_hex(const std::string& word, unsigned char key) {
    std::ostringstream oss;
    oss << std::hex << std::uppercase << std::setfill('0');

    for (unsigned char c : word) {
        unsigned char xored = c ^ key;
        oss << std::setw(2) << static_cast<int>(xored) << " ";
    }
    return oss.str();
}

std::string hex_and_xor_to_text(const std::string& hexLine, unsigned char key) {
    std::istringstream iss(hexLine);
    std::string result;
    int hexByte;

    while (iss >> std::hex >> hexByte) {
        char originalChar = static_cast<unsigned char>(hexByte) ^ key;
        result += originalChar;
    }
    return result;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "File Please\n";
        return 1;
    }
    std::string check = argv[1];
    for (char& c : check) {
        c = std::tolower((unsigned char)c);
    }

    if (check == "--help") {
        std::cout << "___________________________________________\n";
        std::cout << "Encrypt: .\\Main <FileName>\n";
        std::cout << "Decrypt: .\\Main -d <FileName>\n";
        std::cout << "___________________________________________\n";
        return 0;
    }

    std::string targetFile;
    bool decryptMode = (check == "-d");

    if (decryptMode) {
        if (argc < 3) {
            std::cerr << "Error: Give a file to decrypt (.\\Main -d <FileName>)\n";
            return 1;
        }
        targetFile = argv[2];
    } else {
        targetFile = argv[1];
    }

    if (!fs::exists(targetFile)) {
        std::cerr << "Error: '" << targetFile << "' does not exist!\n";
        return 1;
    }

    std::ifstream file(targetFile);
    std::string line;

    if (decryptMode) {
        std::ofstream file2("Decrypted.txt");
        while (std::getline(file, line)) {
            std::string l2 = hex_and_xor_to_text(line, 'k');
            file2 << l2 << "\n";
        }
        std::cout << "Decrypted -> Decrypted.txt\n";
    } else {
        std::ofstream file2("Encrypted.txt");
        while (std::getline(file, line)) {
            std::string l2 = xor_and_to_hex(line, 'k');
            file2 << l2 << "\n";
        }
        std::cout << "Encrypted -> Encrypted.txt\n";
    }

    return 0;
}
