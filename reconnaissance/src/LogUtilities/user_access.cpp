// run this using
// g++ -std=c++17 check.cpp -o check.exe

#include <windows.h>
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <filesystem>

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

// Function implementations
bool CheckDirectoryAccess(const std::wstring& rawFilePath, DWORD desiredAccess) {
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

bool IsUserWritableDirectory(const std::string& path) {
    return CheckDirectoryAccess(ToWideString(path), FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY);
}

bool CanUserDeleteInDirectory(const std::string& path) {
    return CheckDirectoryAccess(ToWideString(path), FILE_DELETE_CHILD);
}

bool CanUserDeleteDirectoryItself(const std::string& path) {
    return CheckDirectoryAccess(ToWideString(path), DELETE);
}

bool IsUserExecutableDirectory(const std::string& path) {
    return CheckDirectoryAccess(ToWideString(path), FILE_TRAVERSE);
}

bool IsUserReadableDirectory(const std::string& path) {
    return CheckDirectoryAccess(ToWideString(path), FILE_LIST_DIRECTORY);
}

// Helper to print test results cleanly
void RunAccessTest(const std::string& path) {
    std::cout << "---------------------------------------------------------\n";
    std::cout << "Raw Path   : " << path << "\n";
    std::cout << "---------------------------------------------------------\n";
    
    std::cout << std::left << std::setw(30) << "Readable?" 
              << (IsUserReadableDirectory(path) ? "[YES]" : "[NO]") << "\n";
    std::cout << std::left << std::setw(30) << "Writable?" 
              << (IsUserWritableDirectory(path) ? "[YES]" : "[NO]") << "\n";
    std::cout << std::left << std::setw(30) << "Can Delete Children?" 
              << (CanUserDeleteInDirectory(path) ? "[YES]" : "[NO]") << "\n";
    std::cout << std::left << std::setw(30) << "Can Delete Folder Itself?" 
              << (CanUserDeleteDirectoryItself(path) ? "[YES]" : "[NO]") << "\n";
    std::cout << std::left << std::setw(30) << "Executable / Traverse?" 
              << (IsUserExecutableDirectory(path) ? "[YES]" : "[NO]") << "\n\n";
}

int main() {
    RunAccessTest("%LOCALAPPDATA%\\Temp");
}