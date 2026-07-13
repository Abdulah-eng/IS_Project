#pragma once

#include <filesystem>
#include <string>

namespace pipeline {

int runCommand(const std::wstring& command,
               const std::filesystem::path& workDir,
               std::string& combinedOutput);

void logCommandOutput(const std::string& label, const std::string& output);

std::wstring findVcVars64();
int runMsvcCommand(const std::wstring& command,
                   const std::filesystem::path& workDir,
                   std::string& combinedOutput);

} // namespace pipeline
