#include "candidate.h"

#include "csv.h"
#include "text_utils.h"

#include <fstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace pipeline {

// parse the candidate input from the input file
CandidateInput parseCandidateInput(const fs::path& inputPath) {
    std::ifstream input(inputPath, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open input file: " + inputPath.string());

    std::string record;
    if (!readCsvRecord(input, record)) {
        throw std::runtime_error("Input file is empty: " + inputPath.string());
    }

    const std::vector<std::string> fields = parseCsvRecord(record);
    if (fields.size() < 4) {
        throw std::runtime_error(
            "Input row must contain 4 CSV fields "
            "(Process, PID, HKCU Path, DLL Path).");
    }

    CandidateInput candidate;
    candidate.process = trim(fields[0]);
    candidate.pid = trim(fields[1]);
    candidate.hkcuPath = trim(fields[2]);
    candidate.dllPath = trim(fields[3]);

    if (candidate.hkcuPath.empty()) {
        throw std::runtime_error("HKCU Missing Path is empty in input row.");
    }
    if (candidate.dllPath.empty()) {
        throw std::runtime_error("DLL Path is empty in input row.");
    }
    return candidate;
}

// resolve the DLL path from the raw DLL path
std::wstring resolveDllPath(const std::string& rawDllPath) {
    const std::wstring expanded = expandEnvironmentVariables(utf8ToWide(rawDllPath));
    const fs::path resolved = fs::weakly_canonical(fs::absolute(expanded));
    if (!fs::exists(resolved)) {
        throw std::runtime_error("Original DLL not found: " + wideToUtf8(resolved.wstring()));
    }
    return resolved.wstring();
}

// get the base name of the DLL
// the base name is the name of the DLL without the extension
std::string getDllBaseName(const std::string& dllPath) {
    fs::path path = fs::path(utf8ToWide(dllPath)).filename();
    std::string name = wideToUtf8(path.wstring());
    if (name.size() >= 4 && iequals(name.substr(name.size() - 4), ".dll")) {
        name.resize(name.size() - 4);
    }
    if (name.empty()) {
        throw std::runtime_error("Could not determine DLL base name from path: " + dllPath);
    }
    return name;
}

} // namespace pipeline
