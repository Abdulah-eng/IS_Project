#pragma once

#include <string>
#include <windows.h>

class PathUtils {
public:
    // Extracts the file path from Procmon's "Detail" column (e.g., "Data: C:\Path\file.dll")
    static std::string ExtractPathFromDetail(const std::string& detail);

    static bool CheckDirectoryAccess(const std::wstring& rawFilePath, DWORD desiredAccess);

    static bool IsUserWritableDirectory(const std::string& path);
    static bool CanUserDeleteInDirectory(const std::string& path);
    static bool CanUserDeleteDirectoryItself(const std::string& path);
    static bool IsUserExecutableDirectory(const std::string& path);
    static bool IsUserReadableDirectory(const std::string& path);
};
