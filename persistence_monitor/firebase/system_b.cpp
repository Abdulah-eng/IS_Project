// system_b.cpp — client: local health checks -> Firebase /clients/<uid>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "client_config.h"
#include "config.h"
#include "firebase_winhttp.h"
#include "FirebaseReportSink.h"

#include "../core/PersistenceMonitor.h"
#include "../techniques/ComPersistenceChecker.h"
#include "../techniques/StartupPersistenceChecker.h"

#include <iostream>
#include <memory>
#include <string>

std::string GetMachineName() {
    char name[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD size = sizeof(name);
    if (GetComputerNameA(name, &size)) {
        return std::string(name);
    }
    return "UNKNOWN-PC";
}

int main() {
    std::cout << "[System B] Signing in anonymously...\n";
    FirebaseAuthSession auth = SignInAnonymously(FIREBASE_API_KEY);
    if (auth.idToken.empty()) {
        std::cerr << "Authentication failed. Enable Anonymous Auth in Firebase Console.\n";
        return 1;
    }

    const std::string client_base = "/clients/" + auth.localId;
    const std::string hostname = GetMachineName();
    std::cout << "[System B] UID: " << auth.localId << " (" << hostname << ")\n";

    const std::wstring payload_path(kPayloadPath);
    std::unique_ptr<IPersistenceChecker> checker;
    if (kUseStartup) {
        checker = std::make_unique<StartupPersistenceChecker>(kStartupFolder, payload_path);
    } else {
        checker = std::make_unique<ComPersistenceChecker>(kComClsid);
    }

    auto sink = std::make_unique<FirebaseReportSink>(FIREBASE_DB_HOST, client_base, auth.idToken,
                                                     hostname);
    PersistenceMonitor monitor(payload_path, std::move(checker), std::move(sink));

    std::cout << "[System B] Reporting health every "
              << PersistenceMonitor::kInterval.count() << "s via Firebase\n";
    monitor.Run();
    return 0;
}