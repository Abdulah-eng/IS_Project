#pragma once

#include <windows.h>
#include <aclapi.h>
#include <string>
#include <iostream>
#include <filesystem> // Required for parsing parent directories

#pragma comment(lib, "advapi32.lib")

enum class Writability { UserWritable, ProtectedSystem, Unknown };

inline std::wstring stringToWstring(const std::string& str) {
    if (str.empty()) return std::wstring();
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), NULL, 0);
    std::wstring wstrTo(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), &wstrTo[0], size_needed);
    return wstrTo;
}

inline std::string writabilityToString(Writability w) {
    switch (w) {
        case Writability::UserWritable:    return "User-Writable (Verified via ACL)";
        case Writability::ProtectedSystem: return "Protected (Access Denied)";
        default:                           return "Unknown (Path unreadable/missing)";
    }
}

inline Writability classifyPathWritability(const std::string& rawPath) {
    if (rawPath.empty()) return Writability::Unknown;

    std::wstring currentPath = stringToWstring(rawPath);
    PACL pDacl = NULL;
    PSECURITY_DESCRIPTOR pSD = NULL;
    DWORD dwRes = ERROR_SUCCESS;

    // 1. Walk up the directory tree until we find a path that exists
    while (!currentPath.empty()) {
        dwRes = GetNamedSecurityInfoW(
            currentPath.c_str(),
            SE_FILE_OBJECT,
            DACL_SECURITY_INFORMATION,
            NULL, NULL, &pDacl, NULL, &pSD
        );

        if (dwRes == ERROR_SUCCESS) {
            break; // We found an existing file/folder and read its ACL
        }

        // If the error is anything OTHER than "file/path not found", abort.
        // E.g., ERROR_ACCESS_DENIED means we don't even have permission to read the ACL.
        if (dwRes != ERROR_FILE_NOT_FOUND && dwRes != ERROR_PATH_NOT_FOUND) {
            return Writability::Unknown;
        }

        // Use std::filesystem to safely get the parent directory
        std::filesystem::path fsPath(currentPath);
        std::filesystem::path parentFsPath = fsPath.parent_path();

        // If there is no parent (e.g., bare filename like "evil.dll") 
        // or we hit the root drive (e.g., "C:\"), stop looking.
        if (parentFsPath.empty() || parentFsPath == fsPath) {
            return Writability::Unknown;
        }

        // Update the path to the parent directory and try again
        currentPath = parentFsPath.wstring();
    }

    // If we exhausted the loop without success, fail safely.
    if (dwRes != ERROR_SUCCESS) {
        return Writability::Unknown;
    }

    // 2. Get the current process token
    HANDLE hToken = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
        LocalFree(pSD);
        return Writability::Unknown;
    }

    // 3. Get the SID of the current user
    DWORD tokenInfoLength = 0;
    GetTokenInformation(hToken, TokenUser, NULL, 0, &tokenInfoLength);
    PTOKEN_USER pTokenUser = (PTOKEN_USER)malloc(tokenInfoLength);
    
    if (!GetTokenInformation(hToken, TokenUser, pTokenUser, tokenInfoLength, &tokenInfoLength)) {
        free(pTokenUser);
        CloseHandle(hToken);
        LocalFree(pSD);
        return Writability::Unknown;
    }

    // 4. Ask Windows what rights this specific SID has on the DACL
    TRUSTEE_W trustee = {0};
    BuildTrusteeWithSidW(&trustee, pTokenUser->User.Sid);

    ACCESS_MASK accessRights = 0;
    GetEffectiveRightsFromAclW(pDacl, &trustee, &accessRights);

    // 5. Clean up memory allocations
    free(pTokenUser);
    CloseHandle(hToken);
    LocalFree(pSD);

    // 6. Check for write permissions
    // Note: For folders, FILE_WRITE_DATA maps to FILE_ADD_FILE, which is exactly
    // what we need to confirm if a user can drop a payload/file into that folder.
    if ((accessRights & FILE_WRITE_DATA) == FILE_WRITE_DATA || 
        (accessRights & GENERIC_WRITE) == GENERIC_WRITE) {
        return Writability::UserWritable;
    }

    return Writability::ProtectedSystem;
}