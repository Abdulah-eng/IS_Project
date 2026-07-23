#pragma once
#include <string>

class StringUtils {
public:
    static std::string ToLower(std::string str);
    static bool ContainsIgnoreCase(const std::string& str, const std::string& search);
    static std::string ExtractCLSID(const std::string& path);
    static std::string ExtractDataFromDetail(const std::string& detail);
    static bool IsUnquotedWithSpaces(const std::string& path);
    static bool IsRelativePath(const std::string& path);
};
