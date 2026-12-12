#include "core/PersistenceMonitor.h"
#include "core/Reporter.h"
#include "techniques/ComPersistenceChecker.h"
#include "techniques/StartupPersistenceChecker.h"

#include <iostream>
#include <limits>
#include <memory>
#include <string>

int wmain() {
    std::wstring technique;
    std::wcout << L"Enter persistence technique (startup / com): ";
    std::getline(std::wcin, technique);

    std::wstring persistence_arg;
    if (_wcsicmp(technique.c_str(), L"startup") == 0) {
        std::wcout << L"Enter Startup folder path (e.g. ...\\Programs\\Startup): ";
        std::getline(std::wcin, persistence_arg);
    } else if (_wcsicmp(technique.c_str(), L"com") == 0) {
        std::wcout << L"Enter COM CLSID (e.g. {12345678-1234-1234-1234-1234567890AB}): ";
        std::getline(std::wcin, persistence_arg);
    } else {
        std::wcerr << L"Unsupported technique. Use 'startup' or 'com'.\n";
        return 1;
    }

    std::wstring payload_path;
    std::wcout << L"Enter exact payload file path on disk: ";
    std::getline(std::wcin, payload_path);

    std::unique_ptr<IPersistenceChecker> checker;
    if (_wcsicmp(technique.c_str(), L"startup") == 0) {
        checker = std::make_unique<StartupPersistenceChecker>(persistence_arg, payload_path);
    } else {
        checker = std::make_unique<ComPersistenceChecker>(persistence_arg);
    }

    std::string remote_ip;
    int remote_port = 0;
    std::cout << "Enter remote IP address: ";
    std::getline(std::cin, remote_ip);
    std::cout << "Enter remote TCP port: ";
    std::cin >> remote_port;
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

    Reporter reporter(std::move(remote_ip), remote_port);
    PersistenceMonitor monitor(std::move(payload_path), std::move(checker), std::move(reporter));
    monitor.Run();
    return 0;
}