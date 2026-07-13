#include "proxy_builder.h"

#include "command_runner.h"
#include "candidate.h"

#include <filesystem>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace pipeline {

// function first creates the build directory if it does not exist.
// It then checks that the project contains the proxy Python package. After that, it runs:
// python -m proxy.cli with the original DLL path and DLL base name.

void generateProxySources(const fs::path& projectRoot,
                          const fs::path& buildDir,
                          const std::wstring& originalDllPath,
                          const std::string& dllBaseName,
                          const std::string& pythonExe) {
    fs::create_directories(buildDir);

    const fs::path proxyPackage = projectRoot / "proxy";
    if (!fs::exists(proxyPackage)) {
        throw std::runtime_error("Missing proxy/ package in project root.");
    }

    std::wostringstream command;
    command << L"set PYTHONPATH=" << projectRoot.wstring()
            << L"&& " << utf8ToWide(pythonExe)
            << L" -m proxy.cli"
            << L" \"" << originalDllPath << L'"'
            << L' ' << utf8ToWide(dllBaseName);

    std::string output;
    const int exitCode = runCommand(command.str(), buildDir, output);
    logCommandOutput("[proxy.cli]", output);
    if (exitCode != 0) {
        throw std::runtime_error("proxy.cli failed with exit code " + std::to_string(exitCode));
    }

    const fs::path defFile = buildDir / (dllBaseName + ".def");
    const fs::path proxyCpp = buildDir / "proxy.cpp";
    const fs::path stubsAsm = buildDir / "stubs.asm";
    if (!fs::exists(defFile) || !fs::exists(proxyCpp) || !fs::exists(stubsAsm)) {
        throw std::runtime_error("Proxy generation did not produce expected source files.");
    }
}

// This function checks that the required Microsoft tools are available:
// ml64.exe
// cl.exe   
// It also verifies that the Visual Studio environment is configured for 64-bit compilation.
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
