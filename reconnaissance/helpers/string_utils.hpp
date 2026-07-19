#pragma once

#include <algorithm>
#include <cctype>
#include <string>

inline std::string trim(std::string s) {
    auto notSpace = [](unsigned char ch) { return !std::isspace(ch); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

inline std::string upperAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    return s;
}

inline bool iequals(const std::string& a, const std::string& b) {
    return upperAscii(trim(a)) == upperAscii(trim(b));
}

// True if `hay` contains `needleUpper` (needleUpper must already be uppercase).
inline bool containsUpper(const std::string& hay, const std::string& needleUpper) {
    return upperAscii(hay).find(needleUpper) != std::string::npos;
}

inline std::string stripSurroundingQuotes(std::string s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        s = s.substr(1, s.size() - 2);
    }
    return s;
}
