// worker.cpp — CPL / rundll32 entry points
// Compile: see ../build.txt

#include "runtime.h"

#include <windows.h>
// #include <cpl.h>
#include <cstring>

// #ifndef CPL_DEFICON
// #define CPL_DEFICON 0
// #define CPL_DEFNAME (-1)
// #define CPL_DEFINFO (-2)
// #endif

// #ifndef CPL_STARTWPARMSA
// #define CPL_STARTWPARMSA 9
// #define CPL_STARTWPARMSW 10
// #endif

// extern "C" __declspec(dllexport) void CALLBACK Start(
//     HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow) {
//     (void)hwnd;
//     (void)hinst;
//     (void)lpszCmdLine;
//     (void)nCmdShow;
//     // Must block here — if Start returns, rundll32 exits and unloads this DLL,
//     // which kills any detached worker threads before they finish.
//     RunWorker();
// }

// static bool IsRundll32Invocation(UINT uMsg) {
//     // Control Panel sends small CPL_* ids (1-10, 200); rundll32 passes HINSTANCE as arg 2.
//     return uMsg >= 0x10000;
// }

// static void FillNewCplInfo(LPNEWCPLINFOW info) {
//     if (!info) return;
//     info->dwSize = sizeof(NEWCPLINFOW);
//     info->dwFlags = 0;
//     info->dwHelpContext = 0;
//     info->lData = 0;
//     info->hIcon = LoadIcon(nullptr, IDI_APPLICATION);
//     wcscpy(info->szName, L"Trello Sync");
//     wcscpy(info->szInfo, L"Connects this PC to your Trello board");
//     info->szHelpFile[0] = L'\0';
// }

// extern "C" __declspec(dllexport) LRESULT CALLBACK CPlApplet(
//     HWND hwndCPl,
//     UINT uMsg,
//     LPARAM lParam1,
//     LPARAM lParam2
// ) {
//     if (IsRundll32Invocation(uMsg)) {
//         (void)hwndCPl;
//         (void)lParam1;
//         (void)lParam2;
//         RunWorker();
//         return 0;
//     }

//     switch (uMsg) {
//         case CPL_INIT:
//             return TRUE;

//         case CPL_GETCOUNT:
//             return 1;

//         case CPL_INQUIRE: {
//             LPCPLINFO lpCPlInfo = (LPCPLINFO)lParam2;
//             lpCPlInfo->idIcon = CPL_DEFICON;
//             lpCPlInfo->idName = CPL_DEFNAME;
//             lpCPlInfo->idInfo = CPL_DEFINFO;
//             lpCPlInfo->lData = 0;
//             break;
//         }

//         case CPL_NEWINQUIRE: {
//             FillNewCplInfo(reinterpret_cast<LPNEWCPLINFOW>(lParam2));
//             break;
//         }

//         case CPL_DBLCLK:
//         case CPL_STARTWPARMSA:
//         case CPL_STARTWPARMSW: {
//             RunWorker();
//             break;
//         }

//         case CPL_STOP:
//         case CPL_EXIT:
//             break;
//     }
//     return 0;
// }

#pragma comment(linker, "/SUBSYSTEM:windows /ENTRY:mainCRTStartup")
#include "runtime.h"
int main() {
    RunWorker();
    return 0;
}