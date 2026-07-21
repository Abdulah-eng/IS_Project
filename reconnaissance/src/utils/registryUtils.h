#pragma once

#include <string>

class RegistryUtils {
public:
    static std::string NormalizePath(const std::string& rawPath);
    static bool IsHKCU(const std::string& path);
    static bool IsHKLM(const std::string& path);
    static bool IsHKCR(const std::string& path);
};