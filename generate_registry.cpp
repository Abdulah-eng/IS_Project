#include "pipeline/registry.h"

#include <cstdio>
#include <exception>

int wmain(int argc, wchar_t* argv[]) {
    if (argc != 3) {
        wprintf(L"Usage: %ls <RegistrySubkeyPath> <DllPath>\n", argv[0]);
        wprintf(
            L"Example: %ls \"Software\\Classes\\CLSID\\{0968e258-16c7-4dba-aa86-462dd61e31a3}\\InprocServer32\" "
            L"\"C:\\path\\to\\MyDemoDll.dll\"\n",
            argv[0]);
        wprintf(L"  (The leading \"HKCU\\\" or \"HKCU:\\\" is optional and will be stripped.)\n");
        return 1;
    }

    try {
        pipeline::createHijackRegistry(argv[1], argv[2]);
        return 0;
    } catch (const std::exception& ex) {
        wprintf(L"[-] Error: %hs\n", ex.what());
        return 1;
    }
}
