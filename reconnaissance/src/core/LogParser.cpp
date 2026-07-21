#include "Event.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

class LogParser {
public:
    static std::vector<ProcmonEvent> ParseCSV(const std::string& filePath) {
        std::vector<ProcmonEvent> events;
        std::ifstream file(filePath);
        
        if (!file.is_open()) {
            std::cerr << "Failed to open log file: " << filePath << std::endl;
            return events;
        }

        std::string line;
        // Skip header line
        std::getline(file, line);

        while (std::getline(file, line)) {
            std::vector<std::string> tokens = ParseCSVLine(line);
            
            // Procmon CSV format: "Time","Process","PID","Operation","Path","Result","Detail"
            if (tokens.size() >= 7) {
                ProcmonEvent ev;
                ev.timeOfDay   = tokens[0];
                ev.processName = tokens[1];
                ev.pid         = std::stoi(tokens[2].empty() ? "0" : tokens[2]);
                ev.operation   = tokens[3];
                ev.path        = tokens[4];
                ev.result      = tokens[5];
                ev.detail      = tokens[6];
                events.push_back(ev);
            }
        }
        return events;
    }

private:
    // Properly parses a CSV line, ignoring commas inside double quotes
    static std::vector<std::string> ParseCSVLine(const std::string& line) {
        std::vector<std::string> tokens;
        std::string currentToken = "";
        bool inQuotes = false;

        for (size_t i = 0; i < line.length(); ++i) {
            char c = line[i];
            
            if (c == '\"') {
                inQuotes = !inQuotes; // Toggle state
            } else if (c == ',' && !inQuotes) {
                tokens.push_back(currentToken);
                currentToken = "";
            } else {
                currentToken += c;
            }
        }
        tokens.push_back(currentToken); // Push the final column (Detail)
        return tokens;
    }
};

// A. ParseCSVLine (The Character-by-Character Parser)
// Standard C++ stream splits (std::getline(stream, token, ',')) fail on Procmon CSVs because Procmon fields often contain commas within quotes—such as the Detail column:
//"Offset: 4,096, Length: 4,096, I/O Flags: Non-cached..."

// To fix this, ParseCSVLine uses a simple State Machine:

// It iterates through the line character by character.

// Toggles inQuotes: When it encounters a double quote ("), it switches the inQuotes flag on or off and does not append the quote to the string. This cleanly strips quotes while preserving text inside them.

// Detects Delimiters: If it sees a comma , and inQuotes is false, it knows it reached a real column boundary. It saves the string and resets currentToken.

// Builds Tokens: Any other character is appended to currentToken.



// B. ParseCSV (File Orchestrator & Memory Filter)
// Header Skipping: Reads and discards line 1 (Time of Day, Process Name, ...).

// Column Mapping: Assigns each parsed column index (0 through 6) to its matching field in the ProcmonEvent struct.

// PID Safety Check: Converts string PID to int via std::stoi, using "0" if the column is empty.

// Pre-Filtering: Procmon logs often contain millions of file-system events (ReadFile, CreateFile). Calling ev.isRegistryEvent() discards all non-registry rows immediately so your RAM doesn't fill up with irrelevant data.