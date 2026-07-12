#pragma once

#include <string>

namespace pipeline {

std::string trim(std::string text);
std::wstring trimW(std::wstring text);
std::string upperAscii(std::string text);
bool iequals(const std::string& a, const std::string& b);

std::wstring utf8ToWide(const std::string& text);
std::string wideToUtf8(const std::wstring& text);
std::wstring expandEnvironmentVariables(const std::wstring& input);

} // namespace pipeline
