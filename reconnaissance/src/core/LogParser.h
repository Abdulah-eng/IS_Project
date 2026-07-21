#pragma once
#include <string>
#include <vector>
#include "ProcmonEvent.h"

class LogParser {
public:
    static std::vector<ProcmonEvent> ParseCSV(const std::string& filePath);

private:
    static std::vector<std::string> ParseCSVLine(const std::string& line);
};