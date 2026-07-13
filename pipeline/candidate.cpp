#include "candidate.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cwctype>
#include <fstream>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace pipeline {

std::string trim(std::string text) {
    auto notSpace = [](unsigned char ch) { return !std::isspace(ch); };
    text.erase(text.begin(), std::find_if(text.begin(), text.end(), notSpace));
    text.erase(std::find_if(text.rbegin(), text.rend(), notSpace).base(), text.end());
    return text;
}

std::wstring trimW(std::wstring text) {
    auto notSpace = [](wchar_t ch) { return !::iswspace(ch); };
    text.erase(text.begin(), std::find_if(text.begin(), text.end(), notSpace));
    text.erase(std::find_if(text.rbegin(), text.rend(), notSpace).base(), text.end());
    return text;
}

std::string upperAscii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    return text;
}

bool iequals(const std::string& a, const std::string& b) {
    return upperAscii(trim(a)) == upperAscii(trim(b));
}

std::wstring utf8ToWide(const std::string& text) {
    if (text.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (size <= 0) throw std::runtime_error("Failed to convert UTF-8 to wide string.");
    std::wstring out(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out.data(), size);
    if (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

std::string wideToUtf8(const std::wstring& text) {
    if (text.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (size <= 0) throw std::runtime_error("Failed to convert wide string to UTF-8.");
    std::string out(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, out.data(), size, nullptr, nullptr);
    if (!out.empty() && out.back() == '\0') out.pop_back();
    return out;
}

std::wstring expandEnvironmentVariables(const std::wstring& input) {
    if (input.empty()) return input;
    DWORD required = ExpandEnvironmentStringsW(input.c_str(), nullptr, 0);
    if (required == 0) throw std::runtime_error("ExpandEnvironmentStringsW failed.");
    std::wstring out(required, L'\0');
    const DWORD written = ExpandEnvironmentStringsW(input.c_str(), out.data(), required);
    if (written == 0 || written > required) {
        throw std::runtime_error("ExpandEnvironmentStringsW failed while expanding path.");
    }
    if (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

std::wstring resolveDllPath(const std::string& rawDllPath) {
    const std::wstring expanded = expandEnvironmentVariables(utf8ToWide(rawDllPath));
    const fs::path resolved = fs::weakly_canonical(fs::absolute(expanded));
    if (!fs::exists(resolved)) {
        throw std::runtime_error("Original DLL not found: " + wideToUtf8(resolved.wstring()));
    }
    return resolved.wstring();
}

std::string getDllBaseName(const std::string& dllPath) {
    fs::path path = fs::path(utf8ToWide(dllPath)).filename();
    std::string name = wideToUtf8(path.wstring());
    if (name.size() >= 4 && iequals(name.substr(name.size() - 4), ".dll")) {
        name.resize(name.size() - 4);
    }
    if (name.empty()) {
        throw std::runtime_error("Could not determine DLL base name from path: " + dllPath);
    }
    return name;
}

} // namespace pipeline
