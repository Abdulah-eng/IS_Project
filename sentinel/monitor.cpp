// persistence_monitor.cpp
// Compile with: cl /EHsc /std:c++17 persistence_monitor.cpp ws2_32.lib
// Requires nlohmann/json.hpp (single header) to be available in include path.

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <ws2tcpip.h>

#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <filesystem>
#include <nlohmann/json.hpp>

#pragma comment(lib, "ws2_32.lib")

using json = nlohmann::json;
namespace fs = std::filesystem;

// ---------- Helper: check if a file exists ----------
bool FileExists(const std::wstring& path) {
    DWORD attrs = GetFileAttributesW(path.c_str());
    return (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY));
}

// ---------- Helper: extract filename from full path ----------
std::wstring GetFileName(const std::wstring& fullPath) {
    size_t pos = fullPath.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return fullPath;
    return fullPath.substr(pos + 1);
}

// ---------- Check if a process with the given executable name is running ----------
bool IsProcessRunning(const std::wstring& exeName) {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return false;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (!Process32FirstW(hSnap, &pe)) {
        CloseHandle(hSnap);
        return false;
    }

    bool found = false;
    do {
        if (_wcsicmp(pe.szExeFile, exeName.c_str()) == 0) {
            found = true;
            break;
        }
    } while (Process32NextW(hSnap, &pe));

    CloseHandle(hSnap);
    return found;
}

// ---------- Check Startup-folder persistence ----------
// The persistence is considered alive if either the payload file itself
// or a .lnk shortcut with the same base name exists inside the Startup folder.
bool IsStartupPersistenceActive(const std::wstring& startupFolder,
                                const std::wstring& payloadPath) {
    std::wstring fileName = GetFileName(payloadPath);
    std::wstring directPath = startupFolder + L"\\" + fileName;
    if (FileExists(directPath)) return true;

    // Also check for a .lnk shortcut (common when persistence uses a shortcut)
    std::wstring lnkPath = startupFolder + L"\\" +
                           fs::path(fileName).stem().wstring() + L".lnk";
    return FileExists(lnkPath);
}

// ---------- Check COM CLSID persistence ----------
// Opens HKEY_CLASSES_ROOT\CLSID\{CLSID}\InprocServer32. If the key exists,
// persistence is considered present.
bool IsComPersistenceActive(const std::wstring& clsid) {
    std::wstring regPath = L"CLSID\\" + clsid + L"\\InprocServer32";
    HKEY hKey = nullptr;
    LONG result = RegOpenKeyExW(HKEY_CLASSES_ROOT, regPath.c_str(), 0,
                                KEY_READ, &hKey);
    if (result == ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return true;
    }
    return false;
}

// ---------- Send a JSON string over TCP ----------
bool SendJsonReport(const std::string& jsonStr,
                    const std::string& serverIP,
                    int serverPort) {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::wcerr << L"WSAStartup failed\n";
        return false;
    }

    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        WSACleanup();
        return false;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(static_cast<u_short>(serverPort));
    inet_pton(AF_INET, serverIP.c_str(), &serverAddr.sin_addr);

    if (connect(sock, reinterpret_cast<sockaddr*>(&serverAddr),
                sizeof(serverAddr)) == SOCKET_ERROR) {
        closesocket(sock);
        WSACleanup();
        return false;
    }

    int totalSent = 0;
    int toSend = static_cast<int>(jsonStr.size());
    while (totalSent < toSend) {
        int sent = send(sock, jsonStr.c_str() + totalSent,
                        toSend - totalSent, 0);
        if (sent == SOCKET_ERROR) break;
        totalSent += sent;
    }

    closesocket(sock);
    WSACleanup();
    return (totalSent == toSend);
}

// ---------- Main ----------
int wmain() {
    // --- 1. Gather input ---
    std::wstring technique;
    std::wcout << L"Enter persistence technique (startup / com): ";
    std::getline(std::wcin, technique);

    std::wstring persistenceArg;   // Startup folder path OR CLSID
    std::wstring payloadPath;      // Full path to the payload file on disk

    if (_wcsicmp(technique.c_str(), L"startup") == 0) {
        std::wcout << L"Enter Startup folder path (e.g. C:\\Users\\<user>\\AppData\\Roaming\\Microsoft\\Windows\\Start Menu\\Programs\\Startup): ";
        std::getline(std::wcin, persistenceArg);
    } else if (_wcsicmp(technique.c_str(), L"com") == 0) {
        std::wcout << L"Enter COM CLSID (e.g. {12345678-1234-1234-1234-1234567890AB}): ";
        std::getline(std::wcin, persistenceArg);
    } else {
        std::wcerr << L"Unsupported technique. Use 'startup' or 'com'.\n";
        return 1;
    }

    std::wcout << L"Enter exact payload file path on disk: ";
    std::getline(std::wcin, payloadPath);

    // --- 2. Remote report destination ---
    std::string remoteIP;
    int remotePort;
    std::cout << "Enter remote IP address: ";
    std::getline(std::cin, remoteIP);
    std::cout << "Enter remote TCP port: ";
    std::cin >> remotePort;
    std::cin.ignore(); // consume newline

    // --- 3. Derive executable name for process check ---
    std::wstring exeName = GetFileName(payloadPath);

    // --- 4. Periodic monitoring loop ---
    while (true) {
        // 4a. Check file existence
        bool filePresent = FileExists(payloadPath);

        // 4b. Check process alive
        bool processAlive = IsProcessRunning(exeName);

        // 4c. Check persistence
        bool persistenceAlive = false;
        if (_wcsicmp(technique.c_str(), L"startup") == 0) {
            persistenceAlive = IsStartupPersistenceActive(persistenceArg, payloadPath);
        } else {
            persistenceAlive = IsComPersistenceActive(persistenceArg);
        }

        // 4d. Build JSON report
        json report;
        report["timestamp"] = std::time(nullptr);
        report["technique"] = std::string(technique.begin(), technique.end());
        report["persistence_target"] = std::string(persistenceArg.begin(), persistenceArg.end());
        report["payload_path"] = std::string(payloadPath.begin(), payloadPath.end());
        report["file_present"] = filePresent;
        report["process_alive"] = processAlive;
        report["persistence_alive"] = persistenceAlive;

        std::string jsonStr = report.dump();

        // 4e. Send report
        if (SendJsonReport(jsonStr, remoteIP, remotePort)) {
            std::cout << "[+] Report sent at "
                      << std::time(nullptr) << "\n";
        } else {
            std::cerr << "[-] Failed to send report\n";
        }

        // 4f. Wait 30 seconds
        std::this_thread::sleep_for(std::chrono::seconds(30));
    }

    return 0;
}