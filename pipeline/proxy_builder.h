#pragma once

#include <filesystem>
#include <string>

namespace pipeline {

void generateProxySources(const std::filesystem::path& projectRoot,
                          const std::filesystem::path& buildDir,
                          const std::wstring& originalDllPath,
                          const std::string& dllBaseName,
                          const std::string& pythonExe);

std::filesystem::path buildProxyDll(const std::filesystem::path& buildDir,
                                      const std::string& dllBaseName);

} // namespace pipeline
