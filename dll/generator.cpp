#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <windows.h>

#include "config.h"

static std::string stripDllExtension(const std::string& dllPath) {
    std::string moduleBase = dllPath;
    const auto dot = moduleBase.rfind('.');
    if (dot != std::string::npos) {
        moduleBase.erase(dot);
    }
    return moduleBase;
}

// MinGW ld treats "C:\..." in .def files as multiple tokens (colon is special).
static std::string toForwardSlashes(const std::string& path) {
    std::string out = path;
    for (char& ch : out) {
        if (ch == '\\') {
            ch = '/';
        }
    }
    return out;
}

std::vector<std::string> getExportedFunctions(const char* dllPath) {
    HANDLE hFile = CreateFileA(dllPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return {};

    HANDLE hMapping = CreateFileMappingA(hFile, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!hMapping) { CloseHandle(hFile); return {}; }

    LPVOID pMappedFile = MapViewOfFile(hMapping, FILE_MAP_READ, 0, 0, 0);
    if (!pMappedFile) { CloseHandle(hMapping); CloseHandle(hFile); return {}; }

    PIMAGE_DOS_HEADER pDosHeader = (PIMAGE_DOS_HEADER)pMappedFile;
    if (pDosHeader->e_magic != IMAGE_DOS_SIGNATURE) {
        UnmapViewOfFile(pMappedFile); CloseHandle(hMapping); CloseHandle(hFile);
        return {};
    }

    PIMAGE_NT_HEADERS pNtHeaders = (PIMAGE_NT_HEADERS)((PBYTE)pMappedFile + pDosHeader->e_lfanew);
    if (pNtHeaders->Signature != IMAGE_NT_SIGNATURE) {
        UnmapViewOfFile(pMappedFile); CloseHandle(hMapping); CloseHandle(hFile);
        return {};
    }

    IMAGE_OPTIONAL_HEADER imageOptionalHeader = pNtHeaders->OptionalHeader;
    IMAGE_DATA_DIRECTORY exportDir = imageOptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (exportDir.VirtualAddress == 0 || exportDir.Size == 0) {
        UnmapViewOfFile(pMappedFile); CloseHandle(hMapping); CloseHandle(hFile);
        return {};
    }

    PIMAGE_EXPORT_DIRECTORY pImageExportDir = (PIMAGE_EXPORT_DIRECTORY)((PBYTE)pMappedFile + exportDir.VirtualAddress);
    DWORD dwNumberOfNames = pImageExportDir->NumberOfNames;
    if (dwNumberOfNames == 0) {
        UnmapViewOfFile(pMappedFile); CloseHandle(hMapping); CloseHandle(hFile);
        return {};
    }

    PDWORD pFunctionNames = (PDWORD)((PBYTE)pMappedFile + pImageExportDir->AddressOfNames);

    std::vector<std::string> exportedFunctions;
    exportedFunctions.reserve(dwNumberOfNames);
    for (DWORD i = 0; i < dwNumberOfNames; i++) {
        DWORD dwFunctionNameRVA = pFunctionNames[i];
        PCHAR pFunctionName = (PCHAR)((PBYTE)pMappedFile + dwFunctionNameRVA);
        exportedFunctions.push_back(std::string(pFunctionName));
    }

    UnmapViewOfFile(pMappedFile);
    CloseHandle(hMapping);
    CloseHandle(hFile);

    return exportedFunctions;
}

int main() {
    std::vector<std::string> exports = getExportedFunctions(ORIGINAL_DLL_PATH);
    if (exports.empty()) {
        std::cerr << "Failed to parse target DLL exports (missing or empty export table)." << std::endl;
        return 1;
    }

    const std::string moduleBase = toForwardSlashes(stripDllExtension(ORIGINAL_DLL_PATH));
    const std::string libraryName = stripDllExtension(PROXY_DLL_NAME);

    std::ofstream outFile("forwarders.def");
    outFile << "; Auto-generated export forwarders (MSVC + MinGW)\n";
    outFile << "LIBRARY " << libraryName << "\n";
    outFile << "EXPORTS\n";
    outFile << "    CPlApplet\n";

    for (const auto& func : exports) {
        const std::string forwardTo = moduleBase + "." + func;
        outFile << "    " << func << "=" << forwardTo << "\n";
    }

    outFile.close();
    std::cout << "Successfully generated forwarders.def with " << exports.size()
              << " forwarded exports (+ CPlApplet)." << std::endl;
    return 0;
}
