// g++ -std=c++17 -Ireconnaissance/src -Ireconnaissance/src/utils -Ireconnaissance/src/core -Ireconnaissance/src/LogUtilities reconnaissance/src/LogUtilities/Batch_COM_Resolver.cpp reconnaissance/src/utils/StringUtils.cpp reconnaissance/src/utils/pathUtils.cpp reconnaissance/src/utils/registryUtils.cpp reconnaissance/src/core/LogParser.cpp -o .\build\Batch_COM_Resolver.exe

// .\build\Batch_COM_Resolver.exe "C:\Users\abdul\Downloads\projects\Auto-COM\reconnaissance\candidate.csv" "C:\Users\abdul\Downloads\projects\Auto-COM\reconnaissance\data\VM_Bootlog\Logfile.CSV" "resolved_candidates.csv"

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <set>
#include <unordered_map>
#include <StringUtils.h>
#include <PathUtils.h>
#include <RegistryUtils.h>
#include <logParser.h>

struct CandidateRecord {
    std::string ruleName;
    std::string processName;
    std::string pid;
    std::string rawPath;
    std::string clsid;
};

struct ResolvedRecord {
    CandidateRecord candidate;
    bool resolved = false;
    std::string resolvedProcess;
    std::string resolvedPid;
    std::string resolvedHiveKey;
    std::string resolvedDetail;
};

// Simple helper to parse CSV lines while respecting double quotes
std::vector<std::string> ParseCsvLine(const std::string& line) {
    std::vector<std::string> tokens;
    std::string token = "";
    bool inQuotes = false;

    for (char c : line) {
        if (c == '\"') {
            inQuotes = !inQuotes;
        } else if (c == ',' && !inQuotes) {
            tokens.push_back(token);
            token.clear();
        } else {
            token += c;
        }
    }
    tokens.push_back(token);
    return tokens;
}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        std::cout << "Usage: " << argv[0] << " <candidate_csv> <procmon_csv> <output_csv>\n";
        std::cout << "Example: " << argv[0] << " candidate.csv Logfile.CSV resolved_candidates.csv\n";
        return 1;
    }

    std::string candidatePath = argv[1];
    std::string logFilePath    = argv[2];
    std::string outputPath     = argv[3];

    // -------------------------------------------------------------
    // Step 1: Parse candidate.csv
    // -------------------------------------------------------------
    std::cout << "[*] Reading candidate file: " << candidatePath << "...\n";
    std::ifstream candFile(candidatePath);
    if (!candFile.is_open()) {
        std::cerr << "[-] Error: Could not open candidate CSV file.\n";
        return 1;
    }

    std::vector<CandidateRecord> candidates;
    std::string line;
    std::getline(candFile, line); // Skip CSV header

    while (std::getline(candFile, line)) {
        if (line.empty()) continue;
        auto tokens = ParseCsvLine(line);

        // Expecting at least: RuleName, Process, PID, Path
        if (tokens.size() >= 4) {
            std::string ruleName = tokens[0];

            // Filter for NAME NOT FOUND candidate paths
            if (ruleName.find("NAME NOT FOUND") != std::string::npos || 
                ruleName.find("Candidate Path") != std::string::npos) {
                
                std::string clsid = StringUtils::ExtractCLSID(tokens[3]);
                if (!clsid.empty()) {
                    CandidateRecord rec;
                    rec.ruleName    = tokens[0];
                    rec.processName = tokens[1];
                    rec.pid         = tokens[2];
                    rec.rawPath     = tokens[3];
                    rec.clsid       = StringUtils::ToLower(clsid);
                    candidates.push_back(rec);
                }
            }
        }
    }
    candFile.close();

    std::cout << "[+] Found " << candidates.size() << " candidate entries for resolution.\n";

    if (candidates.empty()) {
        std::cout << "[!] No matching candidate rules found to resolve.\n";
        return 0;
    }

    // -------------------------------------------------------------
    // Step 2: Parse Procmon Logfile.CSV ONCE
    // -------------------------------------------------------------
    std::cout << "[*] Parsing main Procmon log file: " << logFilePath << "...\n";
    std::vector<ProcmonEvent> events = LogParser::ParseCSV(logFilePath);

    if (events.empty()) {
        std::cerr << "[-] Error: Main log file is empty or could not be parsed.\n";
        return 1;
    }
    std::cout << "[+] Successfully loaded " << events.size() << " log events into memory.\n";

    // -------------------------------------------------------------
    // Step 3: Map & Resolve CLSIDs
    // -------------------------------------------------------------
    std::cout << "[*] Resolving fallback paths for all candidate CLSIDs...\n";
    std::vector<ResolvedRecord> results;

    for (const auto& cand : candidates) {
        ResolvedRecord res;
        res.candidate = cand;

        for (const auto& ev : events) {
            // Must be a successful RegQueryValue operation
            if (ev.result == "SUCCESS" && ev.operation.find("RegQueryValue") != std::string::npos) {
                std::string normPath = StringUtils::ToLower(ev.path);

                // Strip WOW6432Node
                size_t wowPos = normPath.find("\\wow6432node\\");
                if (wowPos != std::string::npos) {
                    normPath.replace(wowPos, 13, "\\");
                }

                bool isFallbackHive = (RegistryUtils::IsHKLM(normPath) || RegistryUtils::IsHKCR(normPath));
                bool isTargetClsid  = (normPath.find(cand.clsid) != std::string::npos);
                bool isInproc       = normPath.find("\\inprocserver32") != std::string::npos;
                bool isLocal        = normPath.find("\\localserver32") != std::string::npos;

                if (isFallbackHive && isTargetClsid && (isInproc || isLocal)) {
                    res.resolved        = true;
                    res.resolvedProcess = ev.processName;
                    res.resolvedPid     = std::to_string(ev.pid);
                    res.resolvedHiveKey = ev.path;
                    res.resolvedDetail  = ev.detail;
                    break; // Stop at first successful match for this candidate
                }
            }
        }
        results.push_back(res);
    }

    // -------------------------------------------------------------
    // Step 4: Export to Output CSV
    // -------------------------------------------------------------
    std::cout << "[*] Writing resolved results to: " << outputPath << "...\n";
    std::ofstream outFile(outputPath);
    if (!outFile.is_open()) {
        std::cerr << "[-] Error: Could not open output file for writing.\n";
        return 1;
    }

    // Write Header
    outFile << "\"RuleName\",\"TriggerProcess\",\"TriggerPID\",\"CLSID\",\"OriginalHKCUPath\",\"ResolvedStatus\",\"FallbackProcess\",\"FallbackHiveKey\",\"FallbackDetails\"\n";

    int resolvedCount = 0;
    for (const auto& res : results) {
        outFile << "\"" << res.candidate.ruleName << "\","
                << "\"" << res.candidate.processName << "\","
                << "\"" << res.candidate.pid << "\","
                << "\"" << res.candidate.clsid << "\","
                << "\"" << res.candidate.rawPath << "\","
                << "\"" << (res.resolved ? "RESOLVED" : "UNRESOLVED") << "\","
                << "\"" << (res.resolved ? res.resolvedProcess : "N/A") << "\","
                << "\"" << (res.resolved ? res.resolvedHiveKey : "N/A") << "\","
                << "\"" << (res.resolved ? res.resolvedDetail : "N/A") << "\"\n";

        if (res.resolved) resolvedCount++;
    }

    outFile.close();

    std::cout << "\n==================================================\n";
    std::cout << "[+] BATCH RESOLUTION COMPLETE!\n";
    std::cout << "    Total Candidates Processed : " << results.size() << "\n";
    std::cout << "    Successfully Resolved     : " << resolvedCount << "\n";
    std::cout << "    Output Saved To           : " << outputPath << "\n";
    std::cout << "==================================================\n";

    return 0;
}