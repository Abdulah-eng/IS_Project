#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "LogParser.h"
#include "DetectorEngine.h"

namespace {
std::string EscapeCSV(const std::string& value) {
    std::string escaped = "\"";
    for (const char character : value) {
        if (character == '"') {
            escaped += "\"\"";
        } else {
            escaped += character;
        }
    }
    escaped += '"';
    return escaped;
}
} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "Usage: com_hijack_detector <path_to_procmon_csv>" << std::endl;
        return 1;
    }

    std::string csvPath = argv[1];
    std::cout << "[*] Parsing log file: " << csvPath << std::endl;

    // 1. Parse Procmon CSV
    std::vector<ProcmonEvent> events = LogParser::ParseCSV(csvPath);
    std::cout << "[*] Filtered " << events.size() << " Registry events." << std::endl;

    // 2. Initialize Engine & Run Analysis
    DetectorEngine engine;
    std::cout << "[*] Analyzing events for hijackable paths..." << std::endl;
    std::vector<DetectionResult> detections = engine.Analyze(events);

    // 3. Write detections to CSV
    const std::string outputPath = "candidate.csv";
    std::ofstream output(outputPath);
    if (!output.is_open()) {
        std::cerr << "Failed to create output file: " << outputPath << std::endl;
        return 1;
    }

    output << "Status,Rule,Process,PID,Path,Description\n";
    for (const auto& detection : detections) {
        output << EscapeCSV(detection.isHijackable ? "HIJACKABLE" : "NOT HIJACKABLE") << ','
               << EscapeCSV(detection.ruleName) << ','
               << EscapeCSV(detection.triggerEvent.processName) << ','
               << detection.triggerEvent.pid << ','
               << EscapeCSV(detection.triggerEvent.path) << ','
               << EscapeCSV(detection.description) << '\n';
    }

    std::cout << "[*] Wrote " << detections.size()
              << " detection(s) to " << outputPath << std::endl;
    return 0;
}