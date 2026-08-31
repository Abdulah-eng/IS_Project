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

#ifndef CPL_DEFICON
#define CPL_DEFICON 0
#define CPL_DEFNAME (-1)
#define CPL_DEFINFO (-2)
#endif

static const char kPayloadMutexName[] = "Local\\AutoCOM_ProxyPayload_Once";

// control.exe has no console; attach one so std::cout is visible while debugging.
static void EnsureDebugConsole() {
    static bool attached = false;
    if (attached) {
        return;
    }
    attached = true;

    if (!AllocConsole()) {
        return;
    }

    FILE* stream = nullptr;
    freopen_s(&stream, "CONOUT$", "w", stdout);
    freopen_s(&stream, "CONOUT$", "w", stderr);
    freopen_s(&stream, "CONIN$", "r", stdin);
    std::ios::sync_with_stdio(true);
    SetConsoleTitleA("Auto-COM CPL Debug");
}

static std::string GetSelfModulePathA(HMODULE hModule) {
    char path[MAX_PATH]{};
    if (GetModuleFileNameA(hModule, path, MAX_PATH) == 0) {
        return {};
    }
    std::cout << "Self module path: " << path << std::endl;
    return path;
}

static void PinSelfModule(HMODULE hModule) {
    HMODULE pinned = nullptr;
    GetModuleHandleExA(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCSTR>(hModule),
        &pinned);
}

static DWORD WINAPI LabThread(LPVOID lpParam) {
    HMODULE hModule = static_cast<HMODULE>(lpParam);
    PinSelfModule(hModule);

    const std::string selfPath = GetSelfModulePathA(hModule);
    std::cout << "Self module path: " << selfPath << std::endl;
    if (!selfPath.empty()) {
        std::cout << "Registering COM server for " << selfPath << std::endl;
        RegisterCOMServer(selfPath.c_str());
    }

    // Blocks forever; keeps this process (and the pinned module) alive.
    std::cout << "Running worker" << std::endl;
    RunWorker();
    return 0;
}

static void TryRunPayloadOnce(HMODULE hModule) {
    EnsureDebugConsole();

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

static bool IsRundll32Invocation(UINT uMsg) {
    // control.exe sends small CPL_* ids (1-10, 200); rundll32 passes HINSTANCE as arg 2.
    return uMsg >= 0x10000;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
    }
    return TRUE;
}

extern "C" __declspec(dllexport) LONG CALLBACK CPlApplet(
    HWND hwndCPl,
    UINT uMsg,
    LPARAM lParam1,
    LPARAM lParam2) {
    (void)hwndCPl;
    (void)lParam1;

    if (IsRundll32Invocation(uMsg)) {
        (void)lParam2;
        TryRunPayloadOnce(reinterpret_cast<HMODULE>(uMsg));
        RunWorker();
        return 0;
    }

    switch (uMsg) {
    case CPL_INIT:
        // Run after DllMain returns so we are not holding the loader lock.
        TryRunPayloadOnce(reinterpret_cast<HMODULE>(lParam1));
        return TRUE;

    case CPL_GETCOUNT:
        return 1;

    case CPL_INQUIRE: {
        auto* info = reinterpret_cast<LPCPLINFO>(lParam2);
        if (info) {
            info->idIcon = CPL_DEFICON;
            info->idName = CPL_DEFNAME;
            info->idInfo = CPL_DEFINFO;
            info->lData = 0;
        }
        break;
    }

    case CPL_DBLCLK:
        // Applet icon double-click in Control Panel.
        TryRunPayloadOnce(reinterpret_cast<HMODULE>(lParam1));
        break;

    case CPL_EXIT:
        break;

    default:
        break;
    }

    return 0;
}
