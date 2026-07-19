#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "helpers/csv.hpp"
#include "helpers/procmon.hpp"
#include "techniques/inproc_server32/correlator.hpp"
#include "techniques/technique.hpp"

namespace {

std::unique_ptr<ITechnique> makeTechnique(const std::string& name) {
    if (name.empty() || name == "inproc-server32" || name == "inproc") {
        return std::make_unique<InprocServer32Technique>();
    }
    throw std::runtime_error(
        "Unknown technique: " + name +
        "\nAvailable: inproc-server32");
}

void writeTechniqueResult(std::ostream& output, const TechniqueResult& result) {
    for (std::size_t i = 0; i < result.csvHeaders.size(); ++i) {
        if (i) output << ',';
        output << csvEscape(result.csvHeaders[i]);
    }
    output << '\n';

    for (const auto& row : result.csvRows) {
        for (std::size_t i = 0; i < row.size(); ++i) {
            if (i) output << ',';
            output << csvEscape(row[i]);
        }
        output << '\n';
    }
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc < 2) {
            std::cerr
                << "Usage: " << argv[0]
                << " <procmon.csv> [output.csv] [--technique NAME]\n"
                << "       [--max-gap N] [--require-dll] [--no-dedupe]\n"
                << "       [--check-signatures] [--min-repeat N]\n"
                << "       [--no-active-shadow] [--no-empty-default]\n"
                << "Techniques: inproc-server32 (default)\n"
                << "\n"
                << "  --require-dll         Drop findings where no DLL path could be resolved.\n"
                << "  --no-dedupe           Keep every raw match instead of deduplicating.\n"
                << "  --max-gap N           Rows to scan forward when correlating (0 = unbounded).\n"
                << "  --check-signatures    Live Authenticode check (Windows only, needs the\n"
                << "                        DLL still reachable at its recorded path).\n"
                << "  --min-repeat N        Threshold for the empty-default repeated-activation\n"
                << "                        check (default 3).\n"
                << "  --no-active-shadow    Skip the \"HKCU already present\" shadow check.\n"
                << "  --no-empty-default    Skip the repeated empty-default-value check.\n";
            return 1;
        }

        std::string inputPath;
        std::string outputPath;
        std::string techniqueName = "inproc-server32";
        TechniqueOptions opts;

        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--require-dll") {
                opts.requirePayload = true;
            } else if (arg == "--no-dedupe") {
                opts.dedupe = false;
            } else if (arg == "--max-gap") {
                if (i + 1 >= argc) throw std::runtime_error("--max-gap requires a number");
                opts.maxGap = static_cast<std::size_t>(std::stoull(argv[++i]));
            } else if (arg == "--check-signatures") {
                opts.checkSignatures = true;
            } else if (arg == "--min-repeat") {
                if (i + 1 >= argc) throw std::runtime_error("--min-repeat requires a number");
                opts.minRepeat = static_cast<std::size_t>(std::stoull(argv[++i]));
            } else if (arg == "--no-active-shadow") {
                opts.includeActiveShadow = false;
            } else if (arg == "--no-empty-default") {
                opts.includeEmptyDefault = false;
            } else if (arg == "--technique") {
                if (i + 1 >= argc) throw std::runtime_error("--technique requires a name");
                techniqueName = argv[++i];
            } else if (inputPath.empty()) {
                inputPath = arg;
            } else if (outputPath.empty()) {
                outputPath = arg;
            } else {
                throw std::runtime_error("Unexpected argument: " + arg);
            }
        }

        const auto technique = makeTechnique(techniqueName);
        const std::vector<ProcmonRow> rows = loadProcmonLog(inputPath);
        const TechniqueResult result = technique->analyze(rows, opts);

        std::ofstream outputFile;
        std::ostream* output = &std::cout;
        if (!outputPath.empty()) {
            outputFile.open(outputPath, std::ios::binary);
            if (!outputFile) throw std::runtime_error("Cannot open output file: " + outputPath);
            output = &outputFile;
        }

        writeTechniqueResult(*output, result);

        std::cerr << "[" << technique->name() << "] Analyzed " << result.rowsAnalyzed
                  << " Procmon rows; found " << result.candidatesFound
                  << " correlated candidate(s).\n";
        if (!result.notes.empty()) {
            std::cerr << result.notes << '\n';
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << '\n';
        return 1;
    }
}
