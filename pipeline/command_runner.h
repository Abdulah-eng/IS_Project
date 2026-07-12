#pragma once

#include <filesystem>
#include <string>

namespace pipeline {

int runCommand(const std::wstring& command,
               const std::filesystem::path& workDir,
               std::string& combinedOutput);

void logCommandOutput(const std::string& label, const std::string& output);
void ensureToolOnPath(const wchar_t* toolName);
void ensureMsvcTargetsX64();

} // namespace pipeline
