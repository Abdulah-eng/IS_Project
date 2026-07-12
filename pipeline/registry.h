#pragma once

#include <string>

namespace pipeline {

std::wstring normalizeRegistrySubkey(std::wstring path);

void createHijackRegistry(const std::wstring& hkcuPath,
                          const std::wstring& proxyDllPath,
                          bool verbose = true);

} // namespace pipeline
