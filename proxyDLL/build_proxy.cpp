#include <windows.h>

#include <algorithm>
#include <cctype>
#include <exception>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

constexpr const char* kDefaultOutputDir = "build";
constexpr const char* kDefaultPythonExe = "py";

void printUsage(const char* exeName) {
    std::cerr
        << "Usage: " << exeName << " <original_dll_path> [output_dir] [dll_base_name]\n"
        << "\n"
        << "Generates proxy sources and builds a proxy DLL that forwards exports\n"
        << "to the original DLL.\n"
        << "\n"
        << "Arguments:\n"
        << "  original_dll_path  Path to the real DLL to proxy (required).\n"
        << "  output_dir         Build directory (default: " << kDefaultOutputDir << ").\n"
        << "  dll_base_name      Output DLL base name without .dll\n"
        << "                     (default: taken from original file name).\n"
        << "\n"
        << "Requires: py (with pefile), and x64 Native Tools (ml64.exe, cl.exe).\n";
}

std::string trim(std::string text) {
    auto notSpace = [](unsigned char ch) { return !std::isspace(ch); };
    text.erase(text.begin(), std::find_if(text.begin(), text.end(), notSpace));
    text.erase(std::find_if(text.rbegin(), text.rend(), notSpace).base(), text.end());
    return text;
}

std::string upperAscii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    return text;
}

bool iequals(const std::string& a, const std::string& b) {
    return upperAscii(trim(a)) == upperAscii(trim(b));
}

std::wstring utf8ToWide(const std::string& text) {
    if (text.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (size <= 0) throw std::runtime_error("Failed to convert UTF-8 to wide string.");
    std::wstring out(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out.data(), size);
    if (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

std::string wideToUtf8(const std::wstring& text) {
    if (text.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (size <= 0) throw std::runtime_error("Failed to convert wide string to UTF-8.");
    std::string out(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, out.data(), size, nullptr, nullptr);
    if (!out.empty() && out.back() == '\0') out.pop_back();
    return out;
}

std::wstring expandEnvironmentVariables(const std::wstring& input) {
    if (input.empty()) return input;
    DWORD required = ExpandEnvironmentStringsW(input.c_str(), nullptr, 0);
    if (required == 0) throw std::runtime_error("ExpandEnvironmentStringsW failed.");
    std::wstring out(required, L'\0');
    const DWORD written = ExpandEnvironmentStringsW(input.c_str(), out.data(), required);
    if (written == 0 || written > required) {
        throw std::runtime_error("ExpandEnvironmentStringsW failed while expanding path.");
    }
    if (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

std::wstring resolveDllPath(const std::string& rawDllPath) {
    const std::wstring expanded = expandEnvironmentVariables(utf8ToWide(rawDllPath));
    const fs::path resolved = fs::weakly_canonical(fs::absolute(expanded));
    if (!fs::exists(resolved)) {
        throw std::runtime_error("Original DLL not found: " + wideToUtf8(resolved.wstring()));
    }
    return resolved.wstring();
}

std::string getDllBaseName(const std::string& dllPath) {
    fs::path path = fs::path(utf8ToWide(dllPath)).filename();
    std::string name = wideToUtf8(path.wstring());
    if (name.size() >= 4 && iequals(name.substr(name.size() - 4), ".dll")) {
        name.resize(name.size() - 4);
    }
    if (name.empty()) {
        throw std::runtime_error("Could not determine DLL base name from path: " + dllPath);
    }
    return name;
}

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

void generateProxySources(const fs::path& projectRoot,
                          const fs::path& buildDir,
                          const std::wstring& originalDllPath,
                          const std::string& dllBaseName,
                          const std::string& pythonExe) {
    fs::create_directories(buildDir);

    const fs::path proxyScript = projectRoot / "generate_proxy.py";
    if (!fs::exists(proxyScript)) {
        throw std::runtime_error("Missing generate_proxy.py in project root.");
    }

    std::wostringstream command;
    command << utf8ToWide(pythonExe)
            << L" \"" << proxyScript.wstring() << L'"'
            << L" \"" << originalDllPath << L'"'
            << L' ' << utf8ToWide(dllBaseName);

    std::string output;
    const int exitCode = runCommand(command.str(), buildDir, output);
    logCommandOutput("[generate_proxy.py]", output);
    if (exitCode != 0) {
        throw std::runtime_error("generate_proxy.py failed with exit code " + std::to_string(exitCode));
    }

    const fs::path defFile = buildDir / (dllBaseName + ".def");
    const fs::path proxyCpp = buildDir / "proxy.cpp";
    const fs::path stubsAsm = buildDir / "stubs.asm";
    if (!fs::exists(defFile) || !fs::exists(proxyCpp) || !fs::exists(stubsAsm)) {
        throw std::runtime_error("Proxy generation did not produce expected source files.");
    }
}

fs::path buildProxyDll(const fs::path& buildDir, const std::string& dllBaseName) {
    ensureToolOnPath(L"ml64.exe");
    ensureToolOnPath(L"cl.exe");
    ensureMsvcTargetsX64();

    std::string output;
    int exitCode = runCommand(L"ml64.exe /nologo /c stubs.asm /Fo stubs.obj", buildDir, output);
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
    exitCode = runCommand(linkCommand.str(), buildDir, output);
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

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc < 2 || argc > 4) {
            printUsage(argc > 0 ? argv[0] : "build_proxy.exe");
            return 1;
        }

        const std::string rawDllPath = argv[1];
        const fs::path projectRoot = fs::current_path();
        const fs::path buildDir = fs::absolute(argc >= 3 ? argv[2] : kDefaultOutputDir);

        const std::wstring originalDllPath = resolveDllPath(rawDllPath);
        const std::string dllBaseName = argc >= 4 ? argv[3] : getDllBaseName(rawDllPath);

        if (dllBaseName.empty()) {
            throw std::runtime_error("dll_base_name must not be empty.");
        }

        std::wcout << L"[+] Original DLL     : " << originalDllPath << L'\n';
        std::wcout << L"[+] Output directory : " << buildDir.wstring() << L'\n';
        std::wcout << L"[+] Proxy base name  : " << utf8ToWide(dllBaseName) << L'\n';

        std::cout << "[*] Generating proxy sources...\n";
        generateProxySources(
            projectRoot, buildDir, originalDllPath, dllBaseName, kDefaultPythonExe);

        std::cout << "[*] Building proxy DLL...\n";
        const fs::path proxyDllPath = buildProxyDll(buildDir, dllBaseName);

        std::wcout << L"[+] Proxy DLL built  : " << proxyDllPath.wstring() << L'\n';
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "[-] Error: " << ex.what() << '\n';
        return 1;
    }
}
