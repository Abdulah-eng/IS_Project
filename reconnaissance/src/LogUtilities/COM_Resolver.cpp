// use this command to compile
// g++ -std=c++17 -Ireconnaissance/src -Ireconnaissance/src/utils -Ireconnaissance/src/core -Ireconnaissance/src/LogUtilities reconnaissance/src/LogUtilities/COM_Resolver.cpp reconnaissance/src/utils/StringUtils.cpp reconnaissance/src/utils/pathUtils.cpp reconnaissance/src/utils/registryUtils.cpp reconnaissance/src/core/LogParser.cpp -o .\build\COM_Resolver.exe

// .\build\COM_Resolver.exe "HKCU\Software\Classes\CLSID\{F83E1FE0-BE37-4462-A7E9-EC05D25A9BD4}\LocalServer32" "C:\Users\abdul\Downloads\projects\Auto-COM\reconnaissance\data\VM_Bootlog\Logfile.CSV"

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <regex>
#include <algorithm>
#include <cctype>
#include <StringUtils.h>
#include <PathUtils.h>
#include <RegistryUtils.h>
#include <logParser.h>

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cout << "Usage: " << argv[0] << " <Registry_Key_or_CLSID> <Procmon_CSV_File>\n";
        std::cout << "Example: " << argv[0] << " \"HKCU\\Software\\Classes\\CLSID\\{00021400-0000-0000-C000-00000000046}\\InprocServer32\" log.csv\n";
        return 1;
    }

    std::string rawKeyInput = argv[1];
    std::string logFilePath = argv[2];

    // Extract CLSID from input argument using the shared helper
    std::string clsid = StringUtils::ExtractCLSID(rawKeyInput);
    if (clsid.empty()) {
        std::cerr << "[-] Error: Could not extract a valid {CLSID} from input: " << rawKeyInput << "\n";
        return 1;
    }

    std::string lowerClsid = StringUtils::ToLower(clsid);
    std::cout << "[*] Target CLSID: " << clsid << "\n";
    std::cout << "[*] Parsing log file: " << logFilePath << "...\n";

    // Use LogParser to parse the entire CSV into a vector of ProcmonEvent structs
    std::vector<ProcmonEvent> events = LogParser::ParseCSV(logFilePath);

    if (events.empty()) {
        std::cerr << "[-] Error: Log file is empty or could not be parsed.\n";
        return 1;
    }

    bool found = false;

// Iterate through the parsed events
    for (const auto& ev : events) {
        // Filter for successful RegQueryValue operations
        if (ev.result == "SUCCESS" && ev.operation.find("RegQueryValue") != std::string::npos) {
            std::string normPath = StringUtils::ToLower(ev.path);

            // Strip WOW6432Node to handle 32-bit redirection seamlessly
            size_t wowPos = normPath.find("\\wow6432node\\");
            if (wowPos != std::string::npos) {
                normPath.replace(wowPos, 13, "\\");
            }

            // Check: HKLM or HKCR hive + Target CLSID + InprocServer32 subkey
            bool isFallbackHive = (RegistryUtils::IsHKLM(normPath) || RegistryUtils::IsHKCR(normPath));
            bool isTargetClsid  = (normPath.find(lowerClsid) != std::string::npos);
            // bool isInprocServer = (normPath.find("\\inprocserver32") != std::string::npos || normPath.find("\\localserver32") != std::string::npos);
            bool isInproc = normPath.find("\\inprocserver32") != std::string::npos;
            bool isLocal  = normPath.find("\\localserver32") != std::string::npos;

            if (isFallbackHive && isTargetClsid && (isInproc || isLocal)) {
                //std::string dllPath = PathUtils::ExtractPathFromDetail(ev.detail);
                std::cout << "\n[+] FALLBACK RESOLUTION FOUND:\n";
                std::cout << "    Process  : " << ev.processName << " (PID: " << ev.pid << ")\n";
                std::cout << "    Hive/Key : " << ev.path << "\n";
                std::cout << "    Details : " << ev.detail << "\n";
                found = true;
                break; // Stop at first successful match
            }
        }
    }

    if (!found) {
        std::cout << "[-] No HKLM or HKCR resolution found in the log file for CLSID " << clsid << "\n";
    }

    return 0;
}