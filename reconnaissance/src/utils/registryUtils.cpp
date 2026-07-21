#include "StringUtils.h"
#include <string>

class RegistryUtils {
public:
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
    static std::string NormalizePath(const std::string& rawPath) {
        std::string path = StringUtils::ToLower(rawPath);
        
        // Remove wow6432node\ to treat 32/64 bit paths identically
        size_t pos = path.find("\\wow6432node\\");
        if (pos != std::string::npos) {
            path.replace(pos, 13, "\\"); // replace \wow6432node\ with \
        
        }
        return path;
    }

    static bool IsHKCU(const std::string& path) {
        return path.find("HKCU\\") == 0 || path.find("hkcu\\") == 0;
    }

    static bool IsHKLM(const std::string& path) {
        return path.find("HKLM\\") == 0 || path.find("hklm\\") == 0;
    }

    // HKCR is a merged view. Writes to HKCR usually redirect to HKLM, 
    // but a standard user writing to HKCR redirects to HKCU.
    static bool IsHKCR(const std::string& path) {
        return path.find("HKCR\\") == 0 || path.find("hkcr\\") == 0;
    }

};