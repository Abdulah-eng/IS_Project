#pragma once

#include <windows.h>
#include <string>
#include "config.h"

inline bool RegisterCOMServer(const char* dllFullPath) {
    std::string regPath = "Software\\Classes\\CLSID\\";
    regPath += CLSID_GUID;
    regPath += "\\InprocServer32";

    HKEY hKey = NULL;

    // 1. Check if the key already exists
    LONG lResult = RegOpenKeyExA(HKEY_CURRENT_USER, regPath.c_str(), 0, KEY_READ, &hKey);
    if (lResult == ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return true; // Already registered, skip write operations
    }

    // 2. Key does not exist; proceed with creation and write operations
    lResult = RegCreateKeyExA(
        HKEY_CURRENT_USER,
        regPath.c_str(),
        0,
        NULL,
        REG_OPTION_NON_VOLATILE,
        KEY_WRITE,
        NULL,
        &hKey,
        NULL
    );
    if (lResult != ERROR_SUCCESS) return false;

    lResult = RegSetValueExA(hKey, NULL, 0, REG_SZ,
                             (const BYTE*)dllFullPath,
                             (DWORD)(strlen(dllFullPath) + 1));
    if (lResult != ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return false;
    }

    const char* threadingModel = "Both";
    lResult = RegSetValueExA(hKey, "ThreadingModel", 0, REG_SZ,
                             (const BYTE*)threadingModel,
                             (DWORD)(strlen(threadingModel) + 1));
    RegCloseKey(hKey);
    return (lResult == ERROR_SUCCESS);
}