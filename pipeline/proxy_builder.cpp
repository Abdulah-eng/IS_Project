#include "proxy_builder.h"

#include "candidate.h"
#include "command_runner.h"
#include "pe_exports.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace pipeline {

namespace {

std::string escapeBackslashes(const std::string& path) {
    std::string escaped;
    escaped.reserve(path.size());
    for (char ch : path) {
        if (ch == '\\') escaped += "\\\\";
        else escaped.push_back(ch);
    }
    return escaped;
}

void writeDefFile(const fs::path& path,
                  const std::string& dllName,
                  const std::vector<NamedExport>& exports) {
    std::ofstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Failed to write " + path.string());

    file << "LIBRARY " << dllName << "\nEXPORTS\n";
    for (const NamedExport& exportEntry : exports) {
        file << "    " << exportEntry.name << " @" << exportEntry.ordinal << "\n";
    }
}

void writeProxyCpp(const fs::path& path,
                   const std::string& realDllPath,
                   const std::vector<NamedExport>& exports) {
    std::ofstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Failed to write " + path.string());

    const std::string escapedPath = escapeBackslashes(realDllPath);
    const std::size_t exportCount = exports.size();

    file << "#include <windows.h>\n\n";
    file << "extern \"C\" FARPROC proxy_fns[" << exportCount << "];\n\n";
    file << "FARPROC proxy_fns[" << exportCount << "] = { 0 };\n\n";
    file << "static HMODULE realDll = NULL;\n\n";
    file << "DWORD WINAPI LabThread(LPVOID)\n";
    file << "{\n";
    file << "    MessageBoxA(NULL, \"Proxy DLL loaded successfully\", \"Proxy Lab\", MB_OK);\n";
    file << "    return 0;\n";
    file << "}\n\n";
    file << "BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved)\n";
    file << "{\n";
    file << "    if (reason == DLL_PROCESS_ATTACH)\n";
    file << "    {\n";
    file << "        DisableThreadLibraryCalls(hModule);\n\n";
    file << "        realDll = LoadLibraryA(\"" << escapedPath << "\");\n\n";
    file << "        if (!realDll)\n";
    file << "        {\n";
    file << "            return FALSE;\n";
    file << "        }\n\n";

    for (std::size_t index = 0; index < exports.size(); ++index) {
        file << "        proxy_fns[" << index << "] = GetProcAddress(realDll, \""
             << exports[index].name << "\");\n";
    }

    file << "\n        CreateThread(NULL, 0, LabThread, NULL, 0, NULL);\n";
    file << "    }\n\n";
    file << "    if (reason == DLL_PROCESS_DETACH)\n";
    file << "    {\n";
    file << "        if (realDll)\n";
    file << "        {\n";
    file << "            FreeLibrary(realDll);\n";
    file << "        }\n";
    file << "    }\n\n";
    file << "    return TRUE;\n";
    file << "}\n";
}

void writeStubsAsm(const fs::path& path, const std::vector<NamedExport>& exports) {
    std::ofstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Failed to write " + path.string());

    file << "EXTERN proxy_fns:QWORD\n";
    file << ".code\n\n";

    for (std::size_t index = 0; index < exports.size(); ++index) {
        const std::size_t offset = index * 8;
        file << "PUBLIC " << exports[index].name << "\n";
        file << exports[index].name << " PROC\n";
        file << "    jmp QWORD PTR [proxy_fns + " << offset << "]\n";
        file << exports[index].name << " ENDP\n\n";
    }

    file << "END\n";
}

} // namespace

void generateProxySources(const fs::path& buildDir,
                          const std::wstring& originalDllPath,
                          const std::string& dllBaseName) {
    fs::create_directories(buildDir);

    const std::vector<NamedExport> exports = readNamedExports(originalDllPath);
    const std::wstring absoluteDllPath = resolveAbsoluteDllPath(originalDllPath);
    const std::string realDllPath = wideToUtf8(absoluteDllPath);

    writeDefFile(buildDir / (dllBaseName + ".def"), dllBaseName, exports);
    writeProxyCpp(buildDir / "proxy.cpp", realDllPath, exports);
    writeStubsAsm(buildDir / "stubs.asm", exports);

    std::cout << "[+] Generated proxy.cpp\n";
    std::cout << "[+] Generated stubs.asm\n";
    std::cout << "[+] Generated " << dllBaseName << ".def\n";
    std::cout << "[+] Total exports: " << exports.size() << '\n';
    std::cout << "[+] Real DLL path embedded: " << realDllPath << '\n';
}

fs::path buildProxyDll(const fs::path& buildDir, const std::string& dllBaseName) {
    std::string output;
    int exitCode = runMsvcCommand(L"ml64.exe /nologo /c stubs.asm /Fo stubs.obj", buildDir, output);
    logCommandOutput("[ml64]", output);
    if (exitCode != 0) {
        throw std::runtime_error("ml64.exe failed with exit code " + std::to_string(exitCode));
    }

    std::wostringstream linkCommand;
    linkCommand << L"cl.exe /LD /nologo proxy.cpp stubs.obj"
                << L" /Fe:" << utf8ToWide(dllBaseName) << L".dll"
                << L" /link /DEF:" << utf8ToWide(dllBaseName) << L".def"
                << L" /MACHINE:X64 /SUBSYSTEM:WINDOWS user32.lib";

    output.clear();
    exitCode = runMsvcCommand(linkCommand.str(), buildDir, output);
    logCommandOutput("[cl]", output);
    if (exitCode != 0) {
        throw std::runtime_error("cl.exe failed with exit code " + std::to_string(exitCode));
    }

    const fs::path proxyDll = buildDir / (dllBaseName + ".dll");
    if (!fs::exists(proxyDll)) {
        throw std::runtime_error("Proxy DLL was not produced: " + proxyDll.string());
    }
    return fs::weakly_canonical(proxyDll);
}

} // namespace pipeline
