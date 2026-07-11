#include <algorithm>
#include <cctype>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

std::string trim(std::string s) {
    auto notSpace = [](unsigned char ch) { return !std::isspace(ch); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

std::string upperAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    return s;
}

bool iequals(const std::string& a, const std::string& b) {
    return upperAscii(trim(a)) == upperAscii(trim(b));
}


std::string normalizeRegistryPath(std::string path) {
    path = trim(path);
    std::replace(path.begin(), path.end(), '/', '\\');

    std::string out;
    out.reserve(path.size());
    bool previousSlash = false;
    for (char ch : path) {
        if (ch == '\\') {
            if (!previousSlash) out.push_back(ch);
            previousSlash = true;
        } else {
            out.push_back(ch);
            previousSlash = false;
        }
    }
    while (!out.empty() && out.back() == '\\') out.pop_back();
    return out;
}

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
                ++i; // Escaped quote inside a quoted field.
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

std::string csvEscape(const std::string& value) {
    std::string out = "\"";
    for (char ch : value) {
        if (ch == '"') out += "\"\"";
        else out.push_back(ch);
    }
    out += '"';
    return out;
}

enum class Hive { Other, HKCU, HKLM, HKCR };

struct RegPathInfo {
    Hive hive = Hive::Other;
    std::string hiveName;
    std::string keyIdentity;       // View-neutral, uppercase path through InprocServer32.
    std::string tailAfterKeyUpper; // Empty, \\(DEFAULT), \\THREADINGMODEL, etc.
    bool containsInprocServer32 = false;
    bool exactInprocServer32Key = false;
};

RegPathInfo analyzeRegistryPath(const std::string& rawPath) {
    const std::string path = normalizeRegistryPath(rawPath);
    const std::string upper = upperAscii(path);

    struct Prefix { const char* text; Hive hive; const char* name; };
    static const Prefix prefixes[] = {
        {"HKEY_CURRENT_USER\\SOFTWARE\\CLASSES\\", Hive::HKCU, "HKCU"},
        {"HKCU\\SOFTWARE\\CLASSES\\",              Hive::HKCU, "HKCU"},
        {"HKEY_LOCAL_MACHINE\\SOFTWARE\\CLASSES\\", Hive::HKLM, "HKLM"},
        {"HKLM\\SOFTWARE\\CLASSES\\",              Hive::HKLM, "HKLM"},
        {"HKEY_CLASSES_ROOT\\", Hive::HKCR, "HKCR"},
        {"HKCR\\",              Hive::HKCR, "HKCR"}
    };

    RegPathInfo info;
    std::string relative;
    for (const auto& p : prefixes) {
        const std::string prefixUpper = upperAscii(p.text);
        if (upper.rfind(prefixUpper, 0) == 0) {
            info.hive = p.hive;
            info.hiveName = p.name;
            relative = path.substr(prefixUpper.size());
            break;
        }
    }
    if (info.hive == Hive::Other) return info;

    // Treat the 32-bit registry view as the same COM class identity for correlation.
    // The actual source path is still preserved in the output.
    std::string relativeUpper = upperAscii(relative);
    const std::string wowPrefix = "WOW6432NODE\\";
    if (relativeUpper.rfind(wowPrefix, 0) == 0) {
        relative = relative.substr(wowPrefix.size());
        relativeUpper = upperAscii(relative);
    }

    const std::string marker = "\\INPROCSERVER32";
    std::size_t markerPos = relativeUpper.find(marker);
    if (markerPos == std::string::npos) return info;

    const std::size_t keyEnd = markerPos + marker.size();
    if (keyEnd < relativeUpper.size() && relativeUpper[keyEnd] != '\\') {
        return info; // e.g. InprocServer32Something, not the registry key segment.
    }

    info.containsInprocServer32 = true;
    info.keyIdentity = relativeUpper.substr(0, keyEnd);
    info.tailAfterKeyUpper = relativeUpper.substr(keyEnd);
    info.exactInprocServer32Key = info.tailAfterKeyUpper.empty();
    return info;
}

struct Row {
    std::size_t index = 0;
    std::string time;
    std::string process;
    std::string pid;
    std::string operation;
    std::string path;
    std::string result;
    std::string detail;
    RegPathInfo reg;
};

bool sameProcess(const Row& a, const Row& b) {
    const std::string aPid = trim(a.pid);
    const std::string bPid = trim(b.pid);
    if (!aPid.empty() && !bPid.empty() && aPid != bPid) return false;
    return iequals(a.process, b.process);
}

bool isDefaultValueTail(const std::string& tailUpper) {
    return tailUpper.empty() || tailUpper == "\\(DEFAULT)" || tailUpper == "\\@";
}

std::string extractDataFromDetail(const std::string& detail) {
    const std::string upper = upperAscii(detail);
    const std::string token = "DATA:";
    const std::size_t pos = upper.find(token);
    if (pos == std::string::npos) return {};

    std::string data = trim(detail.substr(pos + token.size()));
    if (iequals(data, "(NULL)") || iequals(data, "NULL")) return {};
    return data;
}

std::size_t findColumn(const std::unordered_map<std::string, std::size_t>& columns,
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

std::string getField(const std::vector<std::string>& fields, std::size_t index) {
    if (index == static_cast<std::size_t>(-1) || index >= fields.size()) return {};
    return fields[index];
}

struct Candidate {
    std::string process;
    std::string pid;
    std::string missingTime;
    std::string hkcuPath;
    std::string fallbackTime;
    std::string fallbackHive;
    std::string fallbackKeyPath;
    std::string dllPath;
};

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc < 2) {
            std::cerr
                << "Usage: " << argv[0]
                << " <procmon.csv> [output.csv] [--max-gap N] [--require-dll] [--no-dedupe]\n";
            return 1;
        }

        std::string inputPath;
        std::string outputPath;
        std::size_t maxGap = 5000;
        bool requireDll = false;
        bool dedupe = true;

        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--require-dll") {
                requireDll = true;
            } else if (arg == "--no-dedupe") {
                dedupe = false;
            } else if (arg == "--max-gap") {
                if (i + 1 >= argc) throw std::runtime_error("--max-gap requires a number");
                maxGap = static_cast<std::size_t>(std::stoull(argv[++i]));
            } else if (inputPath.empty()) {
                inputPath = arg;
            } else if (outputPath.empty()) {
                outputPath = arg;
            } else {
                throw std::runtime_error("Unexpected argument: " + arg);
            }
        }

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

        std::vector<Row> rows;
        std::size_t rowIndex = 0;
        while (readCsvRecord(input, record)) {
            if (record.empty()) continue;
            const std::vector<std::string> fields = parseCsvRecord(record);
            Row row;
            row.index = rowIndex++;
            row.time = getField(fields, timeCol);
            row.process = getField(fields, processCol);
            row.pid = getField(fields, pidCol);
            row.operation = trim(getField(fields, operationCol));
            row.path = trim(getField(fields, pathCol));
            row.result = trim(getField(fields, resultCol));
            row.detail = getField(fields, detailCol);
            row.reg = analyzeRegistryPath(row.path);
            rows.push_back(std::move(row));
        }

        std::vector<Candidate> candidates;
        std::set<std::string> seen;

        for (std::size_t i = 0; i < rows.size(); ++i) {
            const Row& missing = rows[i];
            if (!iequals(missing.operation, "RegOpenKey") ||
                !iequals(missing.result, "NAME NOT FOUND") ||
                missing.reg.hive != Hive::HKCU ||
                !missing.reg.exactInprocServer32Key) {
                continue;
            }

            const Row* fallback = nullptr;
            std::size_t fallbackIndex = 0;
            const std::size_t end = maxGap == 0
                ? rows.size()
                : std::min(rows.size(), i + maxGap + 1);

            for (std::size_t j = i + 1; j < end; ++j) {
                const Row& row = rows[j];
                if (!sameProcess(missing, row)) continue;
                if (!iequals(row.operation, "RegOpenKey") || !iequals(row.result, "SUCCESS")) continue;
                if (row.reg.hive != Hive::HKCR && row.reg.hive != Hive::HKLM) continue;
                if (!row.reg.exactInprocServer32Key) continue;
                if (row.reg.keyIdentity != missing.reg.keyIdentity) continue;

                fallback = &row;
                fallbackIndex = j;
                break;
            }
            if (!fallback) continue;

            std::string dllPath = extractDataFromDetail(fallback->detail);
            if (dllPath.empty()) {
                for (std::size_t k = fallbackIndex; k < end; ++k) {
                    const Row& row = rows[k];
                    if (!sameProcess(missing, row)) continue;
                    const std::string opUpper = upperAscii(trim(row.operation));
                    if (opUpper != "REGQUERYVALUE" && opUpper != "REGQUERYVALUEEX") continue;
                    if (!iequals(row.result, "SUCCESS")) continue;
                    if (row.reg.hive != Hive::HKCR && row.reg.hive != Hive::HKLM) continue;
                    if (!row.reg.containsInprocServer32) continue;
                    if (row.reg.keyIdentity != missing.reg.keyIdentity) continue;
                    if (!isDefaultValueTail(row.reg.tailAfterKeyUpper)) continue;

                    dllPath = extractDataFromDetail(row.detail);
                    if (!dllPath.empty()) break;
                }
            }

            if (requireDll && dllPath.empty()) continue;

            Candidate candidate{
                missing.process,
                missing.pid,
                missing.time,
                missing.path,
                fallback->time,
                fallback->reg.hiveName,
                fallback->path,
                dllPath
            };

            const std::string dedupeKey =
                upperAscii(candidate.process) + "|" + trim(candidate.pid) + "|" +
                upperAscii(normalizeRegistryPath(candidate.hkcuPath)) + "|" +
                upperAscii(normalizeRegistryPath(candidate.fallbackKeyPath)) + "|" +
                upperAscii(candidate.dllPath);

            if (!dedupe || seen.insert(dedupeKey).second) {
                candidates.push_back(std::move(candidate));
            }
        }

        std::ofstream outputFile;
        std::ostream* output = &std::cout;
        if (!outputPath.empty()) {
            outputFile.open(outputPath, std::ios::binary);
            if (!outputFile) throw std::runtime_error("Cannot open output file: " + outputPath);
            output = &outputFile;
        }

        *output << "Process Name,PID,Missing Time,HKCU Missing Path,Fallback Time,Fallback Hive,Fallback Key Path,DLL Path\n";
        for (const auto& c : candidates) {
            *output << csvEscape(c.process) << ','
                    << csvEscape(c.pid) << ','
                    << csvEscape(c.missingTime) << ','
                    << csvEscape(c.hkcuPath) << ','
                    << csvEscape(c.fallbackTime) << ','
                    << csvEscape(c.fallbackHive) << ','
                    << csvEscape(c.fallbackKeyPath) << ','
                    << csvEscape(c.dllPath) << '\n';
        }

        std::cerr << "Analyzed " << rows.size() << " Procmon rows; found "
                  << candidates.size() << " correlated candidate(s).\n";
        if (!requireDll) {
            std::cerr << "Rows with an empty DLL Path had a successful fallback key open, "
                         "but no successful default-value RegQueryValue was captured.\n";
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << '\n';
        return 1;
    }
}
