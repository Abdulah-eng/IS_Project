#pragma once

#include <string>

bool FileExists(const std::wstring& path);
std::wstring GetFileName(const std::wstring& fullPath);
bool IsProcessRunning(const std::wstring& exeName);
std::string WideToUtf8(const std::wstring& wide);
std::wstring Utf8ToWide(const std::string& utf8);