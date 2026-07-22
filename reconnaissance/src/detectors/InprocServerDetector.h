#pragma once
#include "IDetector.h"
#include "RegistryUtils.h"
#include "StringUtils.h"
#include "../include/Event.h"
#include "../include/IDetector.h"
#include <vector>
#include <string>

class InprocServerDetector : public IDetector {
public:
    std::string GetName() const override;
    void ProcessEvent(const ProcmonEvent& event, std::vector<DetectionResult>& results) override;
};