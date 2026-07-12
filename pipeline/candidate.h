#pragma once

#include "types.h"

#include <filesystem>
#include <string>

namespace pipeline {

// Text and path helpers
std::string trim(std::string text);
std::wstring trimW(std::wstring text);
std::string upperAscii(std::string text);
bool iequals(const std::string& a, const std::string& b);
std::wstring utf8ToWide(const std::string& text);
std::string wideToUtf8(const std::wstring& text);
std::wstring expandEnvironmentVariables(const std::wstring& input);

// Candidate input parsing
CandidateInput parseCandidateInput(const std::filesystem::path& inputPath);
std::wstring resolveDllPath(const std::string& rawDllPath);
std::string getDllBaseName(const std::string& dllPath);

} // namespace pipeline
