#pragma once

#include "IPersistenceChecker.h"
#include "Reporter.h"

#include <chrono>
#include <memory>
#include <string>

class PersistenceMonitor {
public:
    static constexpr std::chrono::seconds kInterval{30};

    PersistenceMonitor(std::wstring payload_path,
                       std::unique_ptr<IPersistenceChecker> checker,
                       Reporter reporter);

    void Run();

private:
    HealthSnapshot CollectHealth() const;

    std::wstring payload_path_;
    std::wstring exe_name_;
    std::unique_ptr<IPersistenceChecker> checker_;
    Reporter reporter_;
};