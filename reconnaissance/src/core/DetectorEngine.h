#pragma once
#include "IDetector.h"
#include "../include/Event.h"
#include "../include/IDetector.h"
#include <vector>
#include <memory>
#include <string>

class DetectorEngine {
public:
    DetectorEngine();
    void RegisterDetector(std::unique_ptr<IDetector> detector);
    std::vector<DetectionResult> Analyze(const std::vector<ProcmonEvent>& events);
private:
    std::vector<std::unique_ptr<IDetector>> detectors;
};