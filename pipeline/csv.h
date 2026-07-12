#pragma once

#include <istream>
#include <string>
#include <vector>

namespace pipeline {

bool readCsvRecord(std::istream& input, std::string& record);
std::vector<std::string> parseCsvRecord(const std::string& record);

} // namespace pipeline
