#include "command_runner.h"

#include "text_utils.h"

#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <vector>

#include <windows.h>

namespace pipeline {

int runCommand(const std::wstring& command,
               const std::filesystem::path& workDir,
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

void ensureToolOnPath(const wchar_t* toolName) {
    wchar_t buffer[MAX_PATH];
    const DWORD found = SearchPathW(nullptr, toolName, nullptr, MAX_PATH, buffer, nullptr);
    if (found == 0 || found >= MAX_PATH) {
        std::ostringstream message;
        message << "Required tool not found on PATH: " << wideToUtf8(toolName)
                << ". Run this from the x64 Native Tools Command Prompt for VS.";
        throw std::runtime_error(message.str());
    }
}

void ensureMsvcTargetsX64() {
    wchar_t arch[32]{};
    const DWORD size = GetEnvironmentVariableW(
        L"VSCMD_ARG_TGT_ARCH", arch, static_cast<DWORD>(std::size(arch)));
    if (size > 0 && _wcsicmp(arch, L"x64") != 0) {
        throw std::runtime_error(
            "MSVC is targeting " + wideToUtf8(arch) +
            ", but stubs.asm is assembled with ml64.exe. Open the x64 Native Tools "
            "Command Prompt for Visual Studio, or run: "
            "cmd /k \"\"%ProgramFiles%\\Microsoft Visual Studio\\18\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat\"\"");
    }
}

} // namespace pipeline
