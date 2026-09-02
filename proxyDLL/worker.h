#pragma once
#include <windows.h>
#include <string>
#include <iostream>

static std::wstring GetPayloadExePath(HMODULE hModule, const wchar_t* exeName)
{
    WCHAR dllPath[MAX_PATH] = {0};
    if (GetModuleFileNameW(hModule, dllPath, MAX_PATH) == 0)
        return L"";

    std::wstring fullPath(dllPath);
    size_t pos = fullPath.find_last_of(L"\\");
    if (pos != std::wstring::npos)
        fullPath.erase(pos + 1);      // keep the trailing backslash
    else
        return L"";

    fullPath += exeName;
    return fullPath;
}

int RunWorker(HMODULE hModule){
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;

    std::wstring appName = GetPayloadExePath(hModule, L"Update.exe");
    if (appName.empty())
        return 1;

    // Attempt to create the process
    bool success = CreateProcessW(
        appName.c_str(),      // Application name
        NULL,         // Command line arguments
        NULL,         // Process handle not inheritable
        NULL,         // Thread handle not inheritable
        FALSE,        // Set handle inheritance to FALSE
        0,            // No creation flags
        NULL,         // Use parent's environment block
        NULL,         // Use parent's starting directory 
        &si,          // Pointer to STARTUPINFO
        &pi           // Pointer to PROCESS_INFORMATION
    );

    if (success) {        
        // IMPORTANT: Close the handles if you don't need to track the process.
        // Failing to do this causes a resource leak in your application.
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    } else {
        std::cerr << "Failed to launch calculator. Error: " << GetLastError() << std::endl;
    }
    return 0;
}