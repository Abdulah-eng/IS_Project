// loader.cpp
#include <windows.h>
#include <iostream>
#include <vector>
#include <string>

int main() {
    // Load the proxy DLL (adjust path if needed)
    HMODULE hProxy = LoadLibraryA("proxy.dll");
    if (!hProxy) {
        std::cerr << "Failed to load proxy.dll, error: " << GetLastError() << std::endl;
        return 1;
    }
    std::cout << "proxy.dll loaded successfully.\n" << std::endl;

    // List of forwarded exports to verify
    const std::vector<std::string> exports = {
        "AtlThunk_AllocateData",
        "AtlThunk_DataToCode",
        "AtlThunk_FreeData",
        "AtlThunk_InitData"
    };

    bool allResolved = true;
    for (const auto& name : exports) {
        FARPROC addr = GetProcAddress(hProxy, name.c_str());
        if (addr) {
            std::cout << "[OK] " << name << " resolved (address: " << addr << ")" << std::endl;
        } else {
            std::cerr << "[FAIL] " << name << " could not be resolved. Error: " << GetLastError() << std::endl;
            allResolved = false;
        }
    }

    if (!allResolved) {
        std::cerr << "\nSome forwarded exports are missing. Check that atlthunk.dll exists and the proxy was built correctly." << std::endl;
        FreeLibrary(hProxy);
        return 1;
    }

    std::cout << "\nAll forwarded exports resolved successfully." << std::endl;
    std::cout << "Keeping process alive. Press Ctrl+C to exit." << std::endl;

    // Keep the process alive so the payload thread continues running
    while (true) {
        Sleep(1000);
    }

    // Unreachable in this example
    FreeLibrary(hProxy);
    return 0;
}