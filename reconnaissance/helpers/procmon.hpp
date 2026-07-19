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

// sameProcess is true if the two ProcmonRow structs have the same process and pid.
inline bool sameProcess(const ProcmonRow& a, const ProcmonRow& b) {
    const std::string aPid = trim(a.pid);
    const std::string bPid = trim(b.pid);
    if (!aPid.empty() && !bPid.empty() && aPid != bPid) return false;
    return iequals(a.process, b.process);
}

// isDefaultValueTail is true if the tailUpper string is empty, or is equal to "\\(DEFAULT)" or "\\@".
inline bool isDefaultValueTail(const std::string& tailUpper) {
    return tailUpper.empty() || tailUpper == "\\(DEFAULT)" || tailUpper == "\\@";
}

// extractDataFromDetail extracts the data from the detail string.
inline std::string extractDataFromDetail(const std::string& detail) {
    const std::string upper = upperAscii(detail);
    const std::string token = "DATA:";
    const std::size_t pos = upper.find(token);
    if (pos == std::string::npos) return {};

    std::string data = trim(detail.substr(pos + token.size()));
    data = stripSurroundingQuotes(trim(data));
    if (iequals(data, "(NULL)") || iequals(data, "NULL") || iequals(data, "(EMPTY)")) return {};
    return data;
}

// A RegQueryValue/RegQueryValueEx can succeed (the value exists) while
// carrying no payload at all -- Length: 0, or an explicit "(empty)"/"" Data
// field. This is distinct from extractDataFromDetail() returning an empty
// string because the "Data:" token was simply absent from Detail; here we
// look for positive evidence that the value itself is empty.
inline bool isEmptyValueDetail(const std::string& detail) {
    const std::string upper = upperAscii(detail);
    if (upper.find("LENGTH: 0") != std::string::npos) return true;
    if (upper.find("DATA: (EMPTY)") != std::string::npos) return true;
    if (upper.find("DATA: \"\"") != std::string::npos) return true;
    if (upper.find("DATA:\"\"") != std::string::npos) return true;
    return false;
}
// loadProcmonLog loads the Procmon log from the input file.
inline std::vector<ProcmonRow> loadProcmonLog(const std::string& inputPath) {
    // open the input file
    std::ifstream input(inputPath, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open input file: " + inputPath);

    // read the first record
    std::string record;
    if (!readCsvRecord(input, record)) throw std::runtime_error("The CSV file is empty");
    // parse the headers
    std::vector<std::string> headers = parseCsvRecord(record);
    // if the first header is a UTF-8 BOM, remove it
    if (!headers.empty() && headers[0].size() >= 3 &&
        static_cast<unsigned char>(headers[0][0]) == 0xEF &&
        static_cast<unsigned char>(headers[0][1]) == 0xBB &&
        static_cast<unsigned char>(headers[0][2]) == 0xBF) {
        headers[0].erase(0, 3);
    }

    // create a map of column names to column indices
    std::unordered_map<std::string, std::size_t> columns;
    for (std::size_t i = 0; i < headers.size(); ++i) {
        columns[upperAscii(trim(headers[i]))] = i;
    }

    // find the column indices for the time, process, pid, operation, path, and result columns
    const std::size_t timeCol = findColumn(columns, {"Time of Day", "Time"}, false);
    const std::size_t processCol = findColumn(columns, {"Process Name", "Process"}, false);
    const std::size_t pidCol = findColumn(columns, {"PID", "Process ID"}, false);
    const std::size_t operationCol = findColumn(columns, {"Operation"}, true);
    const std::size_t pathCol = findColumn(columns, {"Path"}, true);
    const std::size_t resultCol = findColumn(columns, {"Result"}, true);
    const std::size_t detailCol = findColumn(columns, {"Detail", "Details"}, false);

    // create a vector of ProcmonRow structs
    std::vector<ProcmonRow> rows;
    // initialize the row index
    std::size_t rowIndex = 0;
    // read the records
    while (readCsvRecord(input, record)) {
        // if the record is empty, skip it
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
