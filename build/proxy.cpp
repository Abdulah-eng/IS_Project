#include <windows.h>

extern "C" FARPROC proxy_fns[3];

FARPROC proxy_fns[3] = { 0 };

static HMODULE realDll = NULL;

DWORD WINAPI LabThread(LPVOID)
{
    MessageBoxA(NULL, "Proxy DLL loaded successfully", "Proxy Lab", MB_OK);
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hModule);

        realDll = LoadLibraryA("C:\\WINDOWS\\System32\\twinui.appcore.dll");

        if (!realDll)
        {
            return FALSE;
        }

        proxy_fns[0] = GetProcAddress(realDll, "DllCanUnloadNow");
        proxy_fns[1] = GetProcAddress(realDll, "DllGetActivationFactory");
        proxy_fns[2] = GetProcAddress(realDll, "DllGetClassObject");

        CreateThread(NULL, 0, LabThread, NULL, 0, NULL);
    }

    if (reason == DLL_PROCESS_DETACH)
    {
        if (realDll)
        {
            FreeLibrary(realDll);
        }
    }

    return TRUE;
}
