// console.cpp — Trello Automation Agent console
// Compile: see ../build.txt

#define NOMINMAX
#include "devices.h"
#include "session.h"

#include <windows.h>
#include <string>
#include <iostream>
#include <thread>
#include <chrono>
#include <vector>
#include <limits>

int main(int argc, char* argv[]) {
    if (argc >= 5 && std::string(argv[1]) == "--interactive") {
        std::string deviceKey = argv[2];
        std::string cmdListId = argv[3];
        std::string resListId = argv[4];
        int pollIntervalSecs  = (argc >= 6) ? std::stoi(argv[5]) : 5;
        RunInteractiveSession(deviceKey, cmdListId, resListId, pollIntervalSecs);
        return 0;
    }

    while (true) {
        std::cout << "--- Connected Devices ---" << std::endl;
        std::cout << "----------------------------------------" << std::endl;

        NewMachineRegistrations();


        std::cout << "Refreshing devices..." << std::endl;
        std::cout << "----------------------------------------" << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(10));

        DiscoverExistingDevices();

        if (devices.empty()) {
            std::cout << "[!] No devices found. Exiting...\n";
            exit(1);
        }

        int idx = 1;
        std::vector<std::string> keys;
        for (const auto& pair : devices) {
            const Device& device = pair.second;
            std::cout << "  " << idx << ". " << pair.first
                      << "  [" << device.activeStatus << "] (last: " << device.lastHeartbeat << ")\n";
            keys.push_back(pair.first);
            ++idx;
        }
        std::cout << "----------------------------------------" << std::endl;
        std::cout << "  R. Refresh devices\n";
        std::cout << "  D. Delete a device\n";
        std::cout << "  0. Quit\n";
        std::cout << "----------------------------------------" << std::endl;
        std::cout << "Select device (1-" << keys.size() << "), R to refresh, D to delete, 0 to quit: ";

        std::string choiceStr;
        std::cin >> choiceStr;

        if (choiceStr == "R" || choiceStr == "r") {
            continue;
        }

        if (choiceStr == "D" || choiceStr == "d") {
            std::cout << "Enter device number to delete (1-" << keys.size() << "): ";
            int delChoice;
            std::cin >> delChoice;
            if (delChoice >= 1 && delChoice <= (int)keys.size()) {
                std::string key = keys[delChoice - 1];
                std::cout << "Delete " << key << "? (yes/no): ";
                std::string confirm;
                std::cin >> confirm;
                if (confirm == "yes") {
                    DeleteDevice(devices[key], key);
                    devices.erase(key);
                    std::cout << "[+] Device deleted.\n";
                }
            }
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            continue;
        }

        int choice;
        try {
            choice = std::stoi(choiceStr);
        } catch (...) {
            std::cout << "[!] Invalid choice.\n";
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            continue;
        }

        if (choice == 0) {
            break;
        }
        if (choice < 1 || choice > (int)keys.size()) {
            std::cout << "[!] Invalid choice.\n";
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            continue;
        }

        std::string selectedKey = keys[choice - 1];
        Device& device = devices[selectedKey];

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
            std::cout << "[*] Interactive session started in a new window for "
                      << selectedKey << "\n\n";
        } else {
            std::cout << "[-] Failed to launch interactive session. Error: "
                      << GetLastError() << "\n\n";
        }

        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }

    std::cout << "Goodbye.\n";
    return 0;
}
