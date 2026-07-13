#include "command_runner.h"

#include "candidate.h"

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

#include <windows.h>

namespace fs = std::filesystem;

namespace pipeline {

namespace {

std::wstring expandKnownEnvVars(const std::wstring& input) {
    wchar_t buffer[MAX_PATH]{};
    const DWORD size = ExpandEnvironmentStringsW(input.c_str(), buffer, MAX_PATH);
    if (size == 0 || size > MAX_PATH) {
        throw std::runtime_error("Failed to expand environment variable in path.");
    }
    return buffer;
}

} // namespace

int runCommand(const std::wstring& command,
               const fs::path& workDir,
               std::string& combinedOutput) {
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE readPipe = nullptr;
    HANDLE writePipe = nullptr;
    if (!CreatePipe(&readPipe, &writePipe, &sa, 0)) {
        throw std::runtime_error("CreatePipe failed.");
    }
    SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = writePipe;
    si.hStdError = writePipe;

    PROCESS_INFORMATION pi{};
    std::wstring cmdLine = L"cmd.exe /c " + command;
    std::vector<wchar_t> mutableCmdLine(cmdLine.begin(), cmdLine.end());
    mutableCmdLine.push_back(L'\0');

    const BOOL created = CreateProcessW(
        nullptr,
        mutableCmdLine.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW,
        nullptr,
        workDir.empty() ? nullptr : workDir.wstring().c_str(),
        &si,
        &pi);

    CloseHandle(writePipe);
    if (!created) {
        CloseHandle(readPipe);
        throw std::runtime_error("CreateProcess failed for command: " + wideToUtf8(command));
    }

    combinedOutput.clear();
    char buffer[4096];
    DWORD bytesRead = 0;
    while (ReadFile(readPipe, buffer, sizeof(buffer), &bytesRead, nullptr) && bytesRead > 0) {
        combinedOutput.append(buffer, buffer + bytesRead);
    }

    CloseHandle(readPipe);
    WaitForSingleObject(pi.hProcess, INFINITE);

    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return static_cast<int>(exitCode);
}

void logCommandOutput(const std::string& label, const std::string& output) {
    if (output.empty()) return;
    std::cerr << label << ":\n" << output << '\n';
}

std::wstring findVcVars64() {
    static const std::wstring cached = []() -> std::wstring {
        const std::wstring vswhere = expandKnownEnvVars(
            L"%ProgramFiles(x86)%\\Microsoft Visual Studio\\Installer\\vswhere.exe");

        if (!fs::exists(vswhere)) {
            throw std::runtime_error(
                "Visual Studio installer (vswhere.exe) not found. Install Visual Studio with "
                "the \"Desktop development with C++\" workload.");
        }

        std::wostringstream locateVs;
        locateVs << L'"' << vswhere << L'"'
                 << L" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64"
                 << L" -property installationPath";

        std::string output;
        const int exitCode = runCommand(locateVs.str(), fs::path{}, output);
        if (exitCode != 0) {
            throw std::runtime_error("vswhere failed to locate a Visual Studio installation.");
        }

        std::string installPath = trim(output);
        while (!installPath.empty() &&
               (installPath.back() == '\n' || installPath.back() == '\r')) {
            installPath.pop_back();
        }
        if (installPath.empty()) {
            throw std::runtime_error(
                "No Visual Studio installation with C++ build tools was found. Install the "
                "\"Desktop development with C++\" workload.");
        }

        const fs::path vcvars = fs::path(utf8ToWide(installPath)) / "VC" / "Auxiliary" / "Build" / "vcvars64.bat";
        if (!fs::exists(vcvars)) {
            throw std::runtime_error(
                "Found Visual Studio at " + installPath +
                ", but vcvars64.bat is missing. Install the MSVC x64 build tools.");
        }
        return vcvars.wstring();
    }();

    return cached;
}

int runMsvcCommand(const std::wstring& command,
                   const fs::path& workDir,
                   std::string& combinedOutput) {
    const std::wstring vcvars64 = findVcVars64();
    std::wostringstream wrapped;
    wrapped << L"call \"" << vcvars64 << L"\" >nul && " << command;
    return runCommand(wrapped.str(), workDir, combinedOutput);
}

} // namespace pipeline
