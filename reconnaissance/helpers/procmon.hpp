#pragma once

#include <cstddef>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include "csv.hpp"
#include "string_utils.hpp"

struct ProcmonRow {
    std::size_t index = 0;
    std::string time;
    std::string process;
    std::string pid;
    std::string operation;
    std::string path;
    std::string result;
    std::string detail;
};

inline bool sameProcess(const ProcmonRow& a, const ProcmonRow& b) {
    const std::string aPid = trim(a.pid);
    const std::string bPid = trim(b.pid);
    if (!aPid.empty() && !bPid.empty() && aPid != bPid) return false;
    return iequals(a.process, b.process);
}

inline bool isDefaultValueTail(const std::string& tailUpper) {
    return tailUpper.empty() || tailUpper == "\\(DEFAULT)" || tailUpper == "\\@";
}

inline std::string extractDataFromDetail(const std::string& detail) {
    const std::string upper = upperAscii(detail);
    const std::string token = "DATA:";
    const std::size_t pos = upper.find(token);
    if (pos == std::string::npos) return {};

    std::string data = trim(detail.substr(pos + token.size()));
    if (iequals(data, "(NULL)") || iequals(data, "NULL")) return {};
    return data;
}

inline std::vector<ProcmonRow> loadProcmonLog(const std::string& inputPath) {
    std::ifstream input(inputPath, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open input file: " + inputPath);

    std::string record;
    if (!readCsvRecord(input, record)) throw std::runtime_error("The CSV file is empty");
    std::vector<std::string> headers = parseCsvRecord(record);
    if (!headers.empty() && headers[0].size() >= 3 &&
        static_cast<unsigned char>(headers[0][0]) == 0xEF &&
        static_cast<unsigned char>(headers[0][1]) == 0xBB &&
        static_cast<unsigned char>(headers[0][2]) == 0xBF) {
        headers[0].erase(0, 3);
    }

    std::unordered_map<std::string, std::size_t> columns;
    for (std::size_t i = 0; i < headers.size(); ++i) {
        columns[upperAscii(trim(headers[i]))] = i;
    }

    const std::size_t timeCol = findColumn(columns, {"Time of Day", "Time"}, false);
    const std::size_t processCol = findColumn(columns, {"Process Name", "Process"}, false);
    const std::size_t pidCol = findColumn(columns, {"PID", "Process ID"}, false);
    const std::size_t operationCol = findColumn(columns, {"Operation"}, true);
    const std::size_t pathCol = findColumn(columns, {"Path"}, true);
    const std::size_t resultCol = findColumn(columns, {"Result"}, true);
    const std::size_t detailCol = findColumn(columns, {"Detail", "Details"}, false);

    std::vector<ProcmonRow> rows;
    std::size_t rowIndex = 0;
    while (readCsvRecord(input, record)) {
        if (record.empty()) continue;
        const std::vector<std::string> fields = parseCsvRecord(record);
        ProcmonRow row;
        row.index = rowIndex++;
        row.time = getField(fields, timeCol);
        row.process = getField(fields, processCol);
        row.pid = getField(fields, pidCol);
        row.operation = trim(getField(fields, operationCol));
        row.path = trim(getField(fields, pathCol));
        row.result = trim(getField(fields, resultCol));
        row.detail = getField(fields, detailCol);
        rows.push_back(std::move(row));
    }
    return rows;
}
