#pragma once

#include "types.h"

#include <filesystem>
#include <string>

namespace pipeline {

CandidateInput parseCandidateInput(const std::filesystem::path& inputPath);
std::wstring resolveDllPath(const std::string& rawDllPath);
std::string getDllBaseName(const std::string& dllPath);

} // namespace pipeline
