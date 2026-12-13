#pragma once

#include "IReportSink.h"
#include "IPersistenceChecker.h"

#include <chrono>
#include <memory>
#include <string>

class PersistenceMonitor {
public:
    static constexpr std::chrono::seconds kInterval{30};

    PersistenceMonitor(std::wstring payload_path,
                       std::unique_ptr<IPersistenceChecker> checker,
                       std::unique_ptr<IReportSink> sink);

    void Run();

private:
    HealthSnapshot CollectHealth() const;

    std::wstring payload_path_;
    std::wstring exe_name_;
    std::unique_ptr<IPersistenceChecker> checker_;
    std::unique_ptr<IReportSink> sink_;
};