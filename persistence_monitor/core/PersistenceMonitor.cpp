#include "PersistenceMonitor.h"
#include "Utils.h"

#include <ctime>
#include <iostream>
#include <thread>

PersistenceMonitor::PersistenceMonitor(std::wstring payload_path,
                                       std::unique_ptr<IPersistenceChecker> checker,
                                       Reporter reporter)
    : payload_path_(std::move(payload_path)),
      exe_name_(GetFileName(payload_path_)),
      checker_(std::move(checker)),
      reporter_(std::move(reporter)) {}

HealthSnapshot PersistenceMonitor::CollectHealth() const {
    HealthSnapshot health;
    health.file_present = FileExists(payload_path_);
    health.process_alive = IsProcessRunning(exe_name_);
    health.persistence_alive = checker_->IsPersistenceActive();
    return health;
}

void PersistenceMonitor::Run() {
    while (true) {
        HealthSnapshot health = CollectHealth();
        std::string json_body = reporter_.BuildJson(*checker_, payload_path_, health);

        if (reporter_.Send(json_body)) {
            std::cout << "[+] Report sent at " << std::time(nullptr) << "\n";
        } else {
            std::cerr << "[-] Failed to send report\n";
        }

        std::this_thread::sleep_for(kInterval);
    }
}