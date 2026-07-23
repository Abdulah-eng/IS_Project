#pragma once

#include "IDetector.h"

class LocalServerDetector : public IDetector {
public:

    void ProcessEvent(const ProcmonEvent& event, std::vector<DetectionResult>& results) override;
};