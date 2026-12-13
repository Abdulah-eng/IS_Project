#pragma once

#include "HealthReport.h"
#include "IPersistenceChecker.h"

#include <string>

class IReportSink {
public:
    virtual ~IReportSink() = default;
    virtual bool Publish(const IPersistenceChecker& checker,
                         const std::wstring& payload_path,
                         const HealthSnapshot& health) = 0;
};