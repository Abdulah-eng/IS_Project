#include <string>
#include <algorithm>
#include <regex>
#include <cctype>
#include "StringUtils.h"

// Converts a string to lowercase for case-insensitive comparisons

/*
ToLower(std::string str)
Purpose: Windows registry paths are case-insensitive. Converting strings to lowercase standardizes them for comparisons.

Example:

C++

std::string path = "HKCU\\Software\\Classes\\CLSID\\{1234...}\\InprocServer32";
std::string clean = StringUtils::ToLower(path);
// Output: "hkcu\software\classes\clsid\{1234...}\inprocserver32"
*/
std::string StringUtils::ToLower(std::string str) {
    std::transform(str.begin(), str.end(), str.begin(), 
        [](unsigned char c){ return std::tolower(c); });
    return str;
}

// Checks if a string contains a substring (case-insensitive)

/*
ContainsIgnoreCase(mainStr, subStr)
Purpose: Performs a case-insensitive check to see if a substring exists inside a larger string without mutating the original variable.

Example:

C++:
bool result = StringUtils::ContainsIgnoreCase(
    "HKCU\\Software\\Classes\\CLSID\\{...}", 
    "\\clsid\\"
);
// Output: true
*/ 
bool StringUtils::ContainsIgnoreCase(const std::string& mainStr, const std::string& subStr) {
    std::string mainLower = ToLower(mainStr);
    std::string subLower = ToLower(subStr);
    return mainLower.find(subLower) != std::string::npos;
}

// Extracts a CLSID from a registry path.
// E.g., HKCU\Software\Classes\CLSID\{1234...-5678}\InprocServer32 -> {1234...}

/*
ExtractCLSID(std::string path)
Purpose: Extracts standard 128-bit GUID/CLSID strings formatted as {8-4-4-4-12} from anywhere in a registry key path using Regular Expressions (Regex).

Why it matters: In Procmon logs, CLSIDs are buried inside long key paths. Extracting just the CLSID allows you to track and cross-reference that object across different registry operations.

Example:

C++
std::string path = "HKCU\\Software\\Classes\\CLSID\\{ABCDEF01-1234-5678-90AB-CDEF12345678}\\InprocServer32";
std::string clsid = StringUtils::ExtractCLSID(path);
// Output: "{ABCDEF01-1234-5678-90AB-CDEF12345678}"
*/ 
std::string StringUtils::ExtractCLSID(const std::string& path) {
    // Regex for standard CLSID format: {8-4-4-4-12 hex chars}
    static const std::regex clsidRegex(R"(\{[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}\})");
    std::smatch match;
    
    if (std::regex_search(path, match, clsidRegex)) {
        return match.str(0); // Returns the matched {CLSID}
    }
    return "";
}

// Checks if a command line path is unquoted and contains spaces
bool StringUtils::IsUnquotedWithSpaces(const std::string& cmdLine) {
    if (cmdLine.empty()) return false;
    
    std::string trimmed = cmdLine;
    // Trim leading spaces
    trimmed.erase(0, trimmed.find_first_not_of(" \t\r\n"));

    // If it starts with a quote, it's properly quoted
    if (trimmed.front() == '"') {
        return false;
    }

    // Check if there are spaces in the path prior to arguments or .exe extension
    size_t exePos = StringUtils::ToLower(trimmed).find(".exe");
    if (exePos != std::string::npos) {
        std::string pathPart = trimmed.substr(0, exePos + 4);
        return pathPart.find(' ') != std::string::npos;
    }

    return trimmed.find(' ') != std::string::npos;
}

// Checks if a path is relative (doesn't start with drive letter C:\ or UNC \\)
bool StringUtils::IsRelativePath(const std::string& path) {
    if (path.empty()) return false;
    
    std::string trimmed = path;
    trimmed.erase(0, trimmed.find_first_not_of("\" \t\r\n"));

    if (trimmed.length() >= 3 && std::isalpha(trimmed[0]) && trimmed[1] == ':' && (trimmed[2] == '\\' || trimmed[2] == '/')) {
        return false; // Absolute drive path (e.g., C:\)
    }
    if (trimmed.length() >= 2 && trimmed[0] == '\\' && trimmed[1] == '\\') {
        return false; // Network UNC path (e.g., \\server\share)
    }

    return true;
}
