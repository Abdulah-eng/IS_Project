#include "options.h"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace pipeline {

PipelineOptions parseArgs(int argc, char* argv[]) {
    PipelineOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--input" && i + 1 < argc) {
            options.inputPath = argv[++i];
        } else if (arg == "--output-dir" && i + 1 < argc) {
            options.outputDir = argv[++i];
        } else if (arg == "--python" && i + 1 < argc) {
            options.pythonExe = argv[++i];
        } else if (arg == "--skip-build") {
            options.skipBuild = true;
        } else if (arg == "--skip-registry") {
            options.skipRegistry = true;
        } else if (arg == "--help" || arg == "-h") {
            std::cout
                << "Usage: " << argv[0] << " [options] [input.txt]\n"
                << "  --input <file>       Candidate row file (default: input.txt)\n"
                << "  --output-dir <dir>   Proxy build directory (default: build)\n"
                << "  --python <exe>       Python executable (default: python)\n"
                << "  --skip-build         Only run generate_proxy.py\n"
                << "  --skip-registry      Build proxy DLL but do not write HKCU key\n";
            std::exit(0);
        } else if (!arg.empty() && arg[0] == '-') {
            throw std::runtime_error("Unknown option: " + arg);
        } else if (options.inputPath == "input.txt") {
            options.inputPath = arg;
        } else {
            throw std::runtime_error("Unexpected argument: " + arg);
        }
    }
    return options;
}

} // namespace pipeline
