#pragma once

#include "DetectionResult.h"
#include "ProcmonEvent.h"

#include <string>
#include <vector>

class IDetector {
public:
    virtual ~IDetector() = default;
    
    // Evaluates an event and appends results if a hijack condition is met
    virtual void ProcessEvent(const ProcmonEvent& event, std::vector<DetectionResult>& results) = 0;
    
    virtual std::string GetName() const = 0;
};