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

namespace {

bool readCsvRecord(std::istream& input, std::string& record) {
    record.clear();
    std::string line;
    bool inQuotes = false;
    bool gotAnything = false;

    while (std::getline(input, line)) {
        gotAnything = true;
        if (!record.empty()) record.push_back('\n');
        record += line;

        for (std::size_t i = 0; i < line.size(); ++i) {
            if (line[i] != '"') continue;
            if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') {
                ++i;
            } else {
                inQuotes = !inQuotes;
            }
        }
        if (!inQuotes) return true;
    }
    return gotAnything;
}

std::vector<std::string> parseCsvRecord(const std::string& record) {
    std::vector<std::string> fields;
    std::string field;
    bool inQuotes = false;

    for (std::size_t i = 0; i < record.size(); ++i) {
        const char ch = record[i];
        if (inQuotes) {
            if (ch == '"') {
                if (i + 1 < record.size() && record[i + 1] == '"') {
                    field.push_back('"');
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                field.push_back(ch);
            }
        } else if (ch == '"') {
            inQuotes = true;
        } else if (ch == ',') {
            fields.push_back(field);
            field.clear();
        } else {
            field.push_back(ch);
        }
    }
    fields.push_back(field);
    return fields;
}

} // namespace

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

CandidateInput parseCandidateInput(const fs::path& inputPath) {
    std::ifstream input(inputPath, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open input file: " + inputPath.string());

    std::string record;
    if (!readCsvRecord(input, record)) {
        throw std::runtime_error("Input file is empty: " + inputPath.string());
    }

    const std::vector<std::string> fields = parseCsvRecord(record);
    if (fields.size() < 4) {
        throw std::runtime_error(
            "Input row must contain 4 CSV fields "
            "(Process, PID, HKCU Path, DLL Path).");
    }

    CandidateInput candidate;
    candidate.process = trim(fields[0]);
    candidate.pid = trim(fields[1]);
    candidate.hkcuPath = trim(fields[2]);
    candidate.dllPath = trim(fields[3]);

    if (candidate.hkcuPath.empty()) {
        throw std::runtime_error("HKCU Missing Path is empty in input row.");
    }
    if (candidate.dllPath.empty()) {
        throw std::runtime_error("DLL Path is empty in input row.");
    }
    return candidate;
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
