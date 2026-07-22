#include <iostream>
#include <fstream>
#include "LogParser.h"
#include "DetectorEngine.h"

namespace {
std::string EscapeCSV(const std::string& value) {
    std::string escaped = "\"";
    for (char character : value) {
        if (character == '"') {
            escaped += "\"\"";
        } else {
            escaped += character;
        }
    }
    escaped += '"';
    return escaped;
}
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "Usage: com_hijack_detector <path_to_procmon_csv> [output_csv]" << std::endl;
        return 1;
    }

    std::string csvPath = argv[1];
    std::string outputPath = argc >= 3 ? argv[2] : "candidate.csv";
    std::cout << "[*] Parsing log file: " << csvPath << std::endl;

    // 1. Parse Procmon CSV
    std::vector<ProcmonEvent> events = LogParser::ParseCSV(csvPath);
    std::cout << "[*] Filtered " << events.size() << " Registry events." << std::endl;

    // 2. Initialize Engine & Run Analysis
    DetectorEngine engine;
    std::cout << "[*] Analyzing events for hijackable paths..." << std::endl;
    std::vector<DetectionResult> detections = engine.Analyze(events);

    // 3. Write detections to CSV
    std::ofstream outputFile(outputPath);
    if (!outputFile.is_open()) {
        std::cerr << "[!] Failed to open output file: " << outputPath << std::endl;
        return 1;
    }

    outputFile << "RuleName,Process,PID,Path,Operation,Result,Detail,Description\n";
    for (const auto& detection : detections) {
        outputFile<< EscapeCSV(detection.ruleName) << ','
                   << EscapeCSV(detection.triggerEvent.processName) << ','
                   << detection.triggerEvent.pid << ','
                   << EscapeCSV(detection.triggerEvent.path) << ','
                   << EscapeCSV(detection.triggerEvent.operation) << ','
                   << EscapeCSV(detection.triggerEvent.result) << ','
                   << EscapeCSV(detection.triggerEvent.detail) << '\n';
    }

    std::cout << "[*] Total hijackable paths detected: " << detections.size() << std::endl;
    std::cout << "[*] Results written to: " << outputPath << std::endl;
    return 0;
}