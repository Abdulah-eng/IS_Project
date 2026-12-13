#include "PersistenceMonitor.h"
#include "Utils.h"

#include <ctime>
#include <iostream>
#include <thread>

PersistenceMonitor::PersistenceMonitor(std::wstring payload_path,
                                       std::unique_ptr<IPersistenceChecker> checker,
                                       std::unique_ptr<IReportSink> sink)
    : payload_path_(std::move(payload_path)),
      exe_name_(GetFileName(payload_path_)),
      checker_(std::move(checker)),
      sink_(std::move(sink)) {}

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

        if (sink_->Publish(*checker_, payload_path_, health)) {
            std::cout << "[+] Report sent at " << std::time(nullptr) << "\n";
        } else {
            std::cerr << "[-] Failed to send report\n";
        }

        std::this_thread::sleep_for(kInterval);
    }
}