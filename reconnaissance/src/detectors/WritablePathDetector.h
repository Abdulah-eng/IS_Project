#pragma once

#include "IDetector.h"
#include <string>
#include <vector>

class WritablePathDetector : public IDetector {
public:
    void ProcessEvent(const ProcmonEvent& event, std::vector<DetectionResult>& results) override;
};