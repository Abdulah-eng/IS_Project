#pragma once

#include "ProcmonEvent.h"

#include <string>

struct DetectionResult {
    std::string ruleName;
    bool isHijackable{};
    std::string description;
    ProcmonEvent triggerEvent;
};
