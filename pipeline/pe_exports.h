#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace pipeline {

struct NamedExport {
    std::string name;
    std::uint16_t ordinal = 0;
};

std::wstring resolveAbsoluteDllPath(const std::wstring& dllPath);
std::vector<NamedExport> readNamedExports(const std::wstring& dllPath);

} // namespace pipeline
