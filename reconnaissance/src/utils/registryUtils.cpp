#include "registryUtils.h"
#include "StringUtils.h"

// Strips WOW6432Node to normalize 32-bit and 64-bit registry paths

    /*
    NormalizePath(std::string rawPath)
    Purpose: Converts the path to lowercase and strips \wow6432node\.

    Why it matters: On 64-bit Windows, 32-bit applications write to HKLM\Software\WOW6432Node\Classes\CLSID\... instead of HKLM\Software\Classes\CLSID\.... Without normalization, you would need to write two separate detection rules for every technique. Normalization collapses them into one format.

    Example:

    C++
    std::string raw32BitPath = "HKLM\\Software\\WOW6432Node\\Classes\\CLSID\\{1234-5678}\\InprocServer32";
    std::string normalized = RegistryUtils::NormalizePath(raw32BitPath);
    // Output: "hklm\software\classes\clsid\{1234-5678}\inprocserver32"

    */ 
std::string RegistryUtils::NormalizePath(const std::string& rawPath) {
    std::string path = StringUtils::ToLower(rawPath);

    // Remove wow6432node to treat 32-bit and 64-bit paths identically.
    const std::string redirectedSegment = "\\wow6432node\\";
    const size_t pos = path.find(redirectedSegment);
    if (pos != std::string::npos) {
        path.replace(pos, redirectedSegment.size(), "\\");
    }
    return path;
}

bool RegistryUtils::IsHKCU(const std::string& path) {
    return StringUtils::ToLower(path).rfind("hkcu\\", 0) == 0;
}

bool RegistryUtils::IsHKLM(const std::string& path) {
    return StringUtils::ToLower(path).rfind("hklm\\", 0) == 0;
}

// HKCR is a merged view. Writes to HKCR usually redirect to HKLM,
// but a standard user writing to HKCR redirects to HKCU.
bool RegistryUtils::IsHKCR(const std::string& path) {
    return StringUtils::ToLower(path).rfind("hkcr\\", 0) == 0;
}
