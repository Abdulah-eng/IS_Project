// console.cpp — Trello Automation Agent console
// Compile: see ../build.txt

#define NOMINMAX
#include "devices.h"
#include "session.h"
#include "ui.h"
#include "../common/trello_api.h"
#include "../config.h"

#include <windows.h>
#include <string>
#include <iostream>
#include <vector>
#include <limits>
#include <cctype>

static bool ConfirmYes(const std::string& input) {
    if (input.empty()) return false;
    char c = static_cast<char>(std::tolower(static_cast<unsigned char>(input[0])));
    return c == 'y';
}

int main(int argc, char* argv[]) {
    if (argc >= 5 && std::string(argv[1]) == "--interactive") {
        std::string deviceKey = argv[2];
        std::string cmdListId = argv[3];
        std::string resListId = argv[4];
        int pollIntervalSecs  = (argc >= 6) ? std::stoi(argv[5]) : 5;
        RunInteractiveSession(deviceKey, cmdListId, resListId, pollIntervalSecs);
        return 0;
    }

    PrintBanner();

    while (true) {
        PrintSection("Connected Devices");

        NewMachineRegistrations();
        CountdownWait(5);
        DiscoverExistingDevices();

        if (devices.empty()) {
            std::cout << "[!!] No devices found. Retrying...\n";
            Sleep(5000);
            continue;
        }

        int onlineCount = 0;
        int offlineCount = 0;
        for (const auto& pair : devices) {
            if (pair.second.activeStatus == "Online") {
                ++onlineCount;
            } else {
                ++offlineCount;
            }
        }

        PrintDeviceTableHeader();

        std::vector<std::string> keys = SortDeviceKeys(devices);
        int idx = 1;
        for (const std::string& key : keys) {
            PrintDeviceLine(idx, key, devices[key]);
            ++idx;
        }

        PrintDeviceSummary(static_cast<int>(keys.size()), onlineCount, offlineCount);
        PrintRule();
        std::cout << "  R. Refresh devices\n";
        std::cout << "  D. Delete a device\n";
        std::cout << "  C. Clean up the board\n";
        std::cout << "  0. Quit\n";
        PrintRule();
        std::cout << "Select device (1-" << keys.size() << "), R to refresh, D to delete, 0 to quit: ";

        std::string choiceStr;
        std::cin >> choiceStr;

        if (choiceStr == "R" || choiceStr == "r") {
            continue;
        }

        if (choiceStr == "C" || choiceStr == "c") {
            std::cout << "Are you sure you want to clean up the board? [y/N]: ";
            std::string confirm;
            std::cin >> confirm;
            if (ConfirmYes(confirm)) {
                CleanUpBoard(BOARD_ID);
                std::cout << "[OK] Board cleaned up.\n";
            } else {
                std::cout << "[!!] Board not cleaned up.\n";
            }
            continue;
        }

        if (choiceStr == "D" || choiceStr == "d") {
            std::cout << "Enter device number to delete (1-" << keys.size() << "): ";
            int delChoice;
            std::cin >> delChoice;
            if (delChoice >= 1 && delChoice <= (int)keys.size()) {
                std::string key = keys[delChoice - 1];
                std::cout << "Delete device " << delChoice << " (" << key << ")? [y/N]: ";
                std::string confirm;
                std::cin >> confirm;
                if (ConfirmYes(confirm)) {
                    DeleteDevice(devices[key], key);
                    devices.erase(key);
                    std::cout << "[OK] Device deleted.\n";
                }
            }
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            continue;
        }

        int choice;
        try {
            choice = std::stoi(choiceStr);
        } catch (...) {
            std::cout << "[!!] Invalid choice.\n";
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            continue;
        }

        if (choice == 0) {
            break;
        }
        if (choice < 1 || choice > (int)keys.size()) {
            std::cout << "[!!] Invalid choice.\n";
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            continue;
        }

        std::string selectedKey = keys[choice - 1];
        Device& device = devices[selectedKey];

        std::string matchingKey = CheckForExistingSession(device.systemName, device.userName, device.pid);
        if (!matchingKey.empty()) {
            Device& matchingDevice = devices[matchingKey];
            std::cout << "[!!] A session already exists for this device.\n";
            std::cout << "Do you want to delete the previous session? [y/N]: ";
            std::string confirm;
            std::cin >> confirm;
            if (ConfirmYes(confirm)) {
                DeleteDevice(matchingDevice, matchingKey);
                devices.erase(matchingKey);
                std::cout << "[OK] Previous session deleted.\n";
            } else {
                std::cout << "[!!] Previous session not deleted.\n";
            }
        } else {
            std::cout << "[OK] No session found for this device. Proceeding with session creation.\n";
        }

        std::string cmdLine = "TrelloAgent.exe --interactive \"" + selectedKey + "\" \"" +
                              device.cmdListId + "\" \"" + device.resListId + "\" " +
                              std::to_string(device.pollIntervalSecs);

        std::vector<char> cmdBuffer(cmdLine.begin(), cmdLine.end());
        cmdBuffer.push_back('\0');

        STARTUPINFO si = { sizeof(si) };
        PROCESS_INFORMATION pi;
        if (CreateProcess(NULL, cmdBuffer.data(), NULL, NULL, FALSE,
                          CREATE_NEW_CONSOLE, NULL, NULL, &si, &pi)) {
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
            std::cout << "[OK] Session opened for "
                      << FormatDeviceLabel(ParseDeviceKey(selectedKey)) << "\n\n";
        } else {
            std::cout << "[ERR] Failed to launch interactive session. Error: "
                      << GetLastError() << "\n\n";
        }

        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }

    std::cout << "Goodbye.\n";
    return 0;
}
