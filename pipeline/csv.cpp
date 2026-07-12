#include "csv.h"

namespace pipeline {

bool readCsvRecord(std::istream& input, std::string& record) {
    record.clear();
    std::string line;
    bool inQuotes = false;
    bool gotAnything = false;

    while (std::getline(input, line)) {
        gotAnything = true;
        if (!record.empty()) record.push_back('\n');
        record += line;

        for (std::size_t i = 0; i < line.size(); ++i) {
            if (line[i] != '"') continue;
            if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') {
                ++i;
            } else {
                inQuotes = !inQuotes;
            }
        }
        if (!inQuotes) return true;
    }
    return gotAnything;
}

std::vector<std::string> parseCsvRecord(const std::string& record) {
    std::vector<std::string> fields;
    std::string field;
    bool inQuotes = false;

    for (std::size_t i = 0; i < record.size(); ++i) {
        const char ch = record[i];
        if (inQuotes) {
            if (ch == '"') {
                if (i + 1 < record.size() && record[i + 1] == '"') {
                    field.push_back('"');
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                field.push_back(ch);
            }
        } else if (ch == '"') {
            inQuotes = true;
        } else if (ch == ',') {
            fields.push_back(field);
            field.clear();
        } else {
            field.push_back(ch);
        }
    }
    fields.push_back(field);
    return fields;
}

} // namespace pipeline
