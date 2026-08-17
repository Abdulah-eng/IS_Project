// Add near the top of both files
#include <sstream>
#include <iomanip>

// Shared XOR key - must be identical in target.cpp and attacker.cpp
static const unsigned char ENC_KEY = 0x5A;

std::string EncryptString(const std::string& input) {
    std::string raw;
    raw.resize(input.size());
    for (size_t i = 0; i < input.size(); ++i) {
        raw[i] = input[i] ^ ENC_KEY;
    }

    std::ostringstream oss;
    oss << std::hex << std::uppercase << std::setfill('0');
    for (unsigned char c : raw) {
        oss << std::setw(2) << static_cast<int>(c);
    }
    return oss.str();
}

std::string DecryptString(const std::string& hex) {
    if (hex.size() % 2 != 0) return "";

    std::string out;
    for (size_t i = 0; i < hex.size(); i += 2) {
        std::string byteStr = hex.substr(i, 2);
        unsigned char c = static_cast<unsigned char>(std::stoi(byteStr, nullptr, 16));
        out.push_back(static_cast<char>(c ^ ENC_KEY));
    }
    return out;
}