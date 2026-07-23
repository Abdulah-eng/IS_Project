#include "PathUtils.h"
#include "StringUtils.h"
#include <vector>
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <string>
#include <memory>
#include <unordered_map>
#include <filesystem>

// this function is already present in stringUtils.cpp as well
std::string PathUtils::ExtractPathFromDetail(const std::string& detail) {
    // Match "Data: <path>"
    size_t dataPos = detail.find("Data: ");
    if (dataPos != std::string::npos) {
        std::string path = detail.substr(dataPos + 6);
        // Trim trailing quotes or spaces if any exist
        size_t endPos = path.find_first_of(",\r\n");
        if (endPos != std::string::npos) {
            path = path.substr(0, endPos);
        }
        return path;
    }
    return "";
}

namespace {
std::wstring ToWideString(const std::string& value) {
    if (value.empty()) {
        return L"";
    }

    int size = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
    if (size == 0) {
        size = MultiByteToWideChar(CP_ACP, 0, value.c_str(), -1, nullptr, 0);
        if (size == 0) {
            return L"";
        }

        std::wstring wideValue(size - 1, L'\0');
        MultiByteToWideChar(CP_ACP, 0, value.c_str(), -1, wideValue.data(), size);
        return wideValue;
    }

    std::wstring wideValue(size - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, wideValue.data(), size);
    return wideValue;
}

std::wstring GetDirectoryPath(const std::wstring& rawPath) {
    std::wstring path = rawPath;

    while (!path.empty() && (path.front() == L'"' || path.front() == L' ' || path.front() == L'\t')) {
        path.erase(path.begin());
    }

    size_t quotePos = path.find(L'"');
    if (quotePos != std::wstring::npos) {
        path = path.substr(0, quotePos);
    }

    std::filesystem::path filesystemPath(path);
    if (std::filesystem::is_directory(filesystemPath)) {
        return filesystemPath.wstring();
    }

    return filesystemPath.parent_path().wstring();
}
}

bool PathUtils::CheckDirectoryAccess(const std::wstring& rawFilePath, DWORD desiredAccess) {
    // 1. Expand environment variables (e.g., %LOCALAPPDATA%\Temp)
    std::wstring directoryPath = GetDirectoryPath(rawFilePath);
    if (directoryPath.empty()) {
        return false;
    }

    DWORD expandedSize = ExpandEnvironmentStringsW(directoryPath.c_str(), nullptr, 0);
    if (expandedSize == 0) return false;

    std::wstring expandedPath(expandedSize, L'\0');
    if (ExpandEnvironmentStringsW(directoryPath.c_str(), &expandedPath[0], expandedSize) == 0) {
        return false;
    }
    
    // Resize to strip trailing null character allocated by standard sizing
    expandedPath.resize(expandedSize - 1);

    // 2. Validate path exists and is indeed a directory
    std::filesystem::path p(expandedPath);
    if (!std::filesystem::exists(p) || !std::filesystem::is_directory(p)) {
        return false;
    }

    // 3. Ask Windows if the current user process has the requested rights
    HANDLE hDir = CreateFileW(
        p.c_str(),
        desiredAccess,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS, // Mandatory flag required to open directories
        nullptr
    );

    if (hDir == INVALID_HANDLE_VALUE) {
        return false; // ERROR_ACCESS_DENIED or insufficient rights
    }

    // Access granted! Safely close the handle.
    CloseHandle(hDir);
    return true;
}

// Specialized Access Check Functions

/**
 * Checks if the current user can create new files or subfolders inside the target directory.
 */
bool PathUtils::IsUserWritableDirectory(const std::string& path) {
    return CheckDirectoryAccess(ToWideString(path), FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY);
}

/**
 * Checks if the current user can delete files or subfolders inside this directory.
 * Note: Uses FILE_DELETE_CHILD, which is specific to directories in Windows.
 */
bool PathUtils::CanUserDeleteInDirectory(const std::string& path) {
    return CheckDirectoryAccess(ToWideString(path), FILE_DELETE_CHILD);
}

/**
 * Checks if the current user can delete the directory ITSELF.
 */
bool PathUtils::CanUserDeleteDirectoryItself(const std::string& path) {
    return CheckDirectoryAccess(ToWideString(path), DELETE);
}

/**
 * Checks if the current user can traverse through the directory path and 
 * execute binary files contained within it.
 */
bool PathUtils::IsUserExecutableDirectory(const std::string& path) {
    return CheckDirectoryAccess(ToWideString(path), FILE_TRAVERSE);
}

/**
 * Checks if the current user can list files/subdirectories inside the target directory.
 */
bool PathUtils::IsUserReadableDirectory(const std::string& path) {
    return CheckDirectoryAccess(ToWideString(path), FILE_LIST_DIRECTORY);
}
