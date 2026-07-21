#pragma once

#include "IDetector.h"
#include "registryUtils.h"
#include "StringUtils.h"

class InprocServerDetector : public IDetector {
public:
    std::string GetName() const override;
    void ProcessEvent(const ProcmonEvent& event, std::vector<DetectionResult>& results) override;
};