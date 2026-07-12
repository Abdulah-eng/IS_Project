#pragma once

#include <filesystem>
#include <string>

namespace pipeline {

struct CandidateInput {
    std::string process;
    std::string pid;
    std::string hkcuPath;
    std::string dllPath;
};

struct PipelineOptions {
    std::filesystem::path inputPath = "input.txt";
    std::filesystem::path outputDir = "build";
    std::string pythonExe = "python";
    bool skipBuild = false;
    bool skipRegistry = false;
};

} // namespace pipeline
