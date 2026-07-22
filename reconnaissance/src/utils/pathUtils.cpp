#include "PathUtils.h"
#include "StringUtils.h"
#include <vector>
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <string>
#include <memory>
#include <unordered_map>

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

bool PathUtils::IsUserWritableDirectory(const std::string& rawFilePath) {
    static std::unordered_map<std::string, bool> writableCache;

    auto cachedResult = writableCache.find(rawFilePath);
    if (cachedResult != writableCache.end()) {
        return cachedResult->second;
    }

    DWORD expandedSize = ExpandEnvironmentStringsA(
        rawFilePath.c_str(),
        nullptr,
        0
    );

    if (expandedSize == 0) {
        // Failed to expand environment variables.
        writableCache[rawFilePath] = false;
        return false;
    }

    std::vector<char> expandedPath(expandedSize);

    // Expand the environment variables into the dynamically sized buffer.
    if (ExpandEnvironmentStringsA(
            rawFilePath.c_str(),
            expandedPath.data(),
            expandedSize
        ) == 0) {
        writableCache[rawFilePath] = false;
        return false;
    }

    DWORD fullPathSize = GetFullPathNameA(
        expandedPath.data(),
        0,
        nullptr,
        nullptr
    );

    if (fullPathSize == 0) {
        writableCache[rawFilePath] = false;
        return false;
    }

    // Allocate enough space for the complete path.
    std::vector<char> fullPath(fullPathSize + 1);

    DWORD actualPathLength = GetFullPathNameA(
        expandedPath.data(),
        static_cast<DWORD>(fullPath.size()),
        fullPath.data(),
        nullptr
    );

    if (actualPathLength == 0) {
        writableCache[rawFilePath] = false;
        return false;
    }

    // Extract directory portion
    std::string dirPath(fullPath.data());
    size_t lastSlash = dirPath.find_last_of("\\/");

    if (lastSlash == std::string::npos) {
        writableCache[rawFilePath] = false;
        return false; // no directory component
    }

    dirPath = dirPath.substr(0, lastSlash);

    DWORD attrs = GetFileAttributesA(dirPath.c_str());

    if (attrs == INVALID_FILE_ATTRIBUTES ||
        !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        writableCache[rawFilePath] = false;
        return false;
    }


    PACL pDacl = nullptr;
    PSECURITY_DESCRIPTOR pSD = nullptr;

    DWORD result = GetNamedSecurityInfoA(
        dirPath.c_str(),
        SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION,
        nullptr,
        nullptr,
        &pDacl,
        nullptr,
        &pSD
    );

    if (result != ERROR_SUCCESS) {
        if (pSD) {
            LocalFree(pSD);
        }

        writableCache[rawFilePath] = false;
        return false;
    }

    if (pDacl == nullptr) {
        if (pSD) {
            LocalFree(pSD);
        }

        // If no DACL, the object is unprotected -> full access for everyone
        writableCache[rawFilePath] = true;
        return true; // true because the DACL imposes no access restrictions
    }


    HANDLE hToken = nullptr;

    if (!OpenProcessToken(
            GetCurrentProcess(),
            TOKEN_QUERY,
            &hToken
        )) {

        LocalFree(pSD);
        writableCache[rawFilePath] = false;
        return false;
    }

    std::unique_ptr<void, decltype(&CloseHandle)> tokenHandle(
        hToken,
        &CloseHandle
    );

    DWORD tokenUserSize = 0;

    GetTokenInformation(
        hToken,
        TokenUser,
        nullptr,
        0,
        &tokenUserSize
    );

    if (tokenUserSize == 0) {
        LocalFree(pSD);
        writableCache[rawFilePath] = false;
        return false;
    }

    std::vector<BYTE> tokenUserBuffer(tokenUserSize);

    TOKEN_USER* pTokenUser =
        reinterpret_cast<TOKEN_USER*>(tokenUserBuffer.data());

    // Retrieve the actual TOKEN_USER information.
    if (!GetTokenInformation(
            hToken,
            TokenUser,
            pTokenUser,
            tokenUserSize,
            &tokenUserSize
        )) {

        LocalFree(pSD);
        writableCache[rawFilePath] = false;
        return false;
    }

    // Validate that the SID obtained from the token is valid
    // before using it in the security APIs.
    if (pTokenUser->User.Sid == nullptr ||
        !IsValidSid(pTokenUser->User.Sid)) {

        LocalFree(pSD);
        writableCache[rawFilePath] = false;
        return false;
    }


    TRUSTEEW trustee = {};

    trustee.TrusteeForm = TRUSTEE_IS_SID;
    trustee.TrusteeType = TRUSTEE_IS_USER;

    trustee.ptstrName =
        reinterpret_cast<LPWSTR>(pTokenUser->User.Sid);

    ACCESS_MASK accessMask = 0;

    if (GetEffectiveRightsFromAclW(
            pDacl,
            &trustee,
            &accessMask
        ) != ERROR_SUCCESS) {

        LocalFree(pSD);
        writableCache[rawFilePath] = false;
        return false;
    }

    // The security descriptor is no longer needed after the
    // effective access rights have been calculated.
    LocalFree(pSD);

    const ACCESS_MASK neededRights =
        FILE_ADD_FILE | FILE_DELETE_CHILD;

    bool isWritable = (accessMask & neededRights) == neededRights;
    writableCache[rawFilePath] = isWritable;
    return isWritable;
}
