#include <string>
#include <algorithm>
#include <regex>

class StringUtils {
public:
    // Converts a string to lowercase for case-insensitive comparisons

    /*
    ToLower(std::string str)
    Purpose: Windows registry paths are case-insensitive (InprocServer32, inprocserver32, and INPROCSERVER32 all refer to the same key). Converting strings to lowercase standardizes them for comparisons.
    
    Example:
    
    C++
    
    std::string path = "HKCU\\Software\\Classes\\CLSID\\{1234...}\\InprocServer32";
    std::string clean = StringUtils::ToLower(path);
    // Output: "hkcu\software\classes\clsid\{1234...}\inprocserver32"
    */
    
    static std::string ToLower(std::string str) {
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
    static bool ContainsIgnoreCase(const std::string& mainStr, const std::string& subStr) {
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

    std::string nonClsidPath = "HKLM\\Software\\Policies";
    std::string emptyResult = StringUtils::ExtractCLSID(nonClsidPath);
    // Output: ""
    */ 

    static std::string ExtractCLSID(const std::string& path) {
        // Regex for standard CLSID format: {8-4-4-4-12 hex chars}
        static const std::regex clsidRegex(R"(\{[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}\})");
        std::smatch match;
        
        if (std::regex_search(path, match, clsidRegex)) {
            return match.str(0); // Returns the matched {CLSID}
        }
        return "";
    }
    
};