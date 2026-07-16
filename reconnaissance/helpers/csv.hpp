#pragma once

#include <cstddef>
#include <istream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include "string_utils.hpp"

inline bool readCsvRecord(std::istream& input, std::string& record) {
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
                ++i; // Escaped quote inside a quoted field.
            } else {
                inQuotes = !inQuotes;
            }
        }
        if (!inQuotes) return true;
    }
    return gotAnything;
}

inline std::vector<std::string> parseCsvRecord(const std::string& record) {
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
        } else {
            if (ch == '"') {
                inQuotes = true;
            } else if (ch == ',') {
                fields.push_back(field);
                field.clear();
            } else {
                field.push_back(ch);
            }
        }
    }
    fields.push_back(field);
    return fields;
}

inline std::string csvEscape(const std::string& value) {
    std::string out = "\"";
    for (char ch : value) {
        if (ch == '"') out += "\"\"";
        else out.push_back(ch);
    }
    out += '"';
    return out;
}

inline std::size_t findColumn(const std::unordered_map<std::string, std::size_t>& columns,
                              const std::vector<std::string>& aliases,
                              bool required) {
    for (const auto& alias : aliases) {
        const auto it = columns.find(upperAscii(trim(alias)));
        if (it != columns.end()) return it->second;
    }
    if (required) {
        std::ostringstream message;
        message << "Missing required CSV column. Expected one of: ";
        for (std::size_t i = 0; i < aliases.size(); ++i) {
            if (i) message << ", ";
            message << aliases[i];
        }
        throw std::runtime_error(message.str());
    }
    return static_cast<std::size_t>(-1);
}

inline std::string getField(const std::vector<std::string>& fields, std::size_t index) {
    if (index == static_cast<std::size_t>(-1) || index >= fields.size()) return {};
    return fields[index];
}
