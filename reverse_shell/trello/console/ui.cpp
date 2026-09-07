#include "ui.h"

#include <windows.h>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <iomanip>
#include <thread>

void PrintBanner() {
    std::cout << "\n";
    std::cout << "  Trello Automation Agent\n";
    std::cout << "  Console v1.0\n";
    PrintRule();
    std::cout << "\n";
}

void PrintRule() {
    std::cout << "------------------------------------------------------------------------\n";
}

void PrintSection(const std::string& title) {
    std::cout << "\n" << title << "\n";
    PrintRule();
}

void CountdownWait(int seconds) {
    for (int i = seconds; i >= 1; --i) {
        std::cout << "[..] Syncing devices... " << i << "\n";
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    std::cout << "\n";
}

void SetWindowTitle(const std::string& title) {
    SetConsoleTitleA(title.c_str());
}

DeviceIdentity ParseDeviceKey(const std::string& deviceKey) {
    DeviceIdentity id;
    size_t first = deviceKey.find('|');
    size_t second = deviceKey.find('|', first + 1);
    if (first == std::string::npos || second == std::string::npos) {
        id.host = deviceKey;
        return id;
    }
    id.host = deviceKey.substr(0, first);
    id.user = deviceKey.substr(first + 1, second - first - 1);
    id.pid  = deviceKey.substr(second + 1);
    return id;
}

std::string FormatDeviceLabel(const DeviceIdentity& id) {
    if (id.user.empty() && id.pid.empty()) {
        return id.host;
    }
    if (id.pid.empty()) {
        return id.host + " | " + id.user;
    }
    return id.host + " | " + id.user + " (PID " + id.pid + ")";
}

std::string FormatSessionPrompt(const std::string& deviceKey) {
    DeviceIdentity id = ParseDeviceKey(deviceKey);
    if (id.host.empty()) {
        return "agent> ";
    }
    return id.host + "> ";
}

void PrintDeviceTableHeader() {
    std::cout << std::left
              << std::setw(4)  << "#"
              << std::setw(20) << "Host"
              << std::setw(10) << "User"
              << std::setw(8)  << "PID"
              << std::setw(10) << "Status"
              << "Last seen"
              << "\n";
    PrintRule();
}

void PrintDeviceLine(int index, const std::string& deviceKey, const Device& device) {
    DeviceIdentity id = ParseDeviceKey(deviceKey);
    std::cout << std::left
              << std::setw(4)  << index
              << std::setw(20) << id.host
              << std::setw(10) << id.user
              << std::setw(8)  << id.pid
              << std::setw(10) << device.activeStatus
              << device.lastHeartbeat
              << "\n";
}

void PrintDeviceSummary(int total, int online, int offline) {
    std::cout << "\nDevices: " << total << " total ("
              << online << " online, " << offline << " offline)\n";
}

std::vector<std::string> SortDeviceKeys(const std::map<std::string, Device>& deviceMap) {
    std::vector<std::string> keys;
    keys.reserve(deviceMap.size());
    for (const auto& pair : deviceMap) {
        keys.push_back(pair.first);
    }

    std::sort(keys.begin(), keys.end(), [&](const std::string& a, const std::string& b) {
        const Device& da = deviceMap.at(a);
        const Device& db = deviceMap.at(b);
        bool aOnline = da.activeStatus == "Online";
        bool bOnline = db.activeStatus == "Online";
        if (aOnline != bOnline) {
            return aOnline > bOnline;
        }
        return a < b;
    });

    return keys;
}

void PrintSessionHelp() {
    std::cout << "\nCommands\n";
    PrintRule();
    std::cout << "Session:\n";
    std::cout << "  exit                    End this session\n";
    std::cout << "  set_poll <seconds>      Change device poll interval\n";
    
    std::cout << "\nFiles:\n";
    std::cout << "  download <path>         Pull a file from the device (saved under downloads\\)\n";
    std::cout << "  upload <local-path>     Push a local file to the device working directory\n";
    std::cout << "  copy \"<src>\" \"<dest>\"       Copy a file on the device (source to destination)\n";
    std::cout << "  unzip \"<zip_file>\" \"<destination_directory>\" Extract a zip file\n";
    std::cout << "  download_file_winhttp   \"<url>\" \"<save_path>\" Download a file from the internet using WinHTTP\n";
    std::cout << "  type <file_path>        Display the contents of a file\n";

    std::cout << "\nDevice:\n";
    std::cout << "  dir                     List current working directory on the device\n";
    std::cout << "  cd <path>               Change working directory on the device\n";
    std::cout << "  tasklist                List running processes on the device\n";
    std::cout << "  execute <command>       Run a program or command on the device\n";
    std::cout << "\n";
}
