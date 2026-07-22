#pragma once

#include <string>

class PathUtils {
public:
    // Extracts the file path from Procmon's "Detail" column (e.g., "Data: C:\Path\file.dll")
    static std::string ExtractPathFromDetail(const std::string& detail);

    // Checks if a path points to standard user-writable locations in Windows
    static bool IsUserWritableDirectory(const std::string& rawFilePath);
};