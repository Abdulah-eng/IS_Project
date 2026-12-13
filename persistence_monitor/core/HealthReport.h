#pragma once

#include "IPersistenceChecker.h"

#include <string>

struct HealthSnapshot {
    bool file_present = false;
    bool process_alive = false;
    bool persistence_alive = false;
};

std::string JsonEscape(const std::string& value);

std::string BuildHealthReportJson(const IPersistenceChecker& checker,
                                  const std::wstring& payload_path,
                                  const HealthSnapshot& health);