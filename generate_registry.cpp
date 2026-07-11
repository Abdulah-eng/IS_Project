#include <windows.h>
#include <stdio.h>
#include <string>

// Helper: remove leading "HKCU\" or "HKCU:\" (case-insensitive)
std::wstring NormalizeSubkey(const wchar_t* input) {
    std::wstring path = input;
    // Check for "HKCU\" or "HKCU:\" at the beginning
    const wchar_t* prefixes[] = { L"HKCU\\", L"HKCU:\\", L"hkcu\\", L"hkcu:\\" };
    for (const auto& prefix : prefixes) {
        if (path.find(prefix) == 0) {
            path.erase(0, wcslen(prefix));
            break;
        }
    }
    return path;
}

int wmain(int argc, wchar_t* argv[])
{
    if (argc != 3) {
        wprintf(L"Usage: %ls <RegistrySubkeyPath> <DllPath>\n", argv[0]);
        wprintf(L"Example: %ls \"Software\\Classes\\CLSID\\{0968e258-16c7-4dba-aa86-462dd61e31a3}\\InprocServer32\" \"C:\\path\\to\\MyDemoDll.dll\"\n", argv[0]);
        wprintf(L"  (The leading \"HKCU\\\" or \"HKCU:\\\" is optional and will be stripped.)\n");
        return 1;
    }

    std::wstring subkey = NormalizeSubkey(argv[1]);
    const wchar_t* dllPath = argv[2];

    HKEY hKey;
    LONG result = RegCreateKeyExW(
        HKEY_CURRENT_USER,
        subkey.c_str(),
        0,
        NULL,
        REG_OPTION_NON_VOLATILE,
        KEY_SET_VALUE | KEY_CREATE_SUB_KEY,
        NULL,
        &hKey,
        NULL
    );

    if (result != ERROR_SUCCESS) {
        wprintf(L"Failed to create/open registry key. Error: %lu\n", result);
        return 1;
    }

    // Set default value to DLL path
    result = RegSetValueExW(
        hKey,
        NULL,
        0,
        REG_SZ,
        (const BYTE*)dllPath,
        (DWORD)((wcslen(dllPath) + 1) * sizeof(wchar_t))
    );

    if (result != ERROR_SUCCESS) {
        wprintf(L"Failed to set default value. Error: %lu\n", result);
        RegCloseKey(hKey);
        return 1;
    }

    // Set ThreadingModel = "Both"
    const wchar_t* threadingModel = L"Both";
    result = RegSetValueExW(
        hKey,
        L"ThreadingModel",
        0,
        REG_SZ,
        (const BYTE*)threadingModel,
        (DWORD)((wcslen(threadingModel) + 1) * sizeof(wchar_t))
    );

    if (result != ERROR_SUCCESS) {
        wprintf(L"Failed to set ThreadingModel. Error: %lu\n", result);
        RegCloseKey(hKey);
        return 1;
    }

    RegCloseKey(hKey);

    wprintf(L"[+] Registry entries created successfully.\n");
    wprintf(L"    Subkey (relative) : %ls\n", subkey.c_str());
    wprintf(L"    Default value     : %ls\n", dllPath);
    wprintf(L"    ThreadingModel    : Both\n");

    return 0;
}