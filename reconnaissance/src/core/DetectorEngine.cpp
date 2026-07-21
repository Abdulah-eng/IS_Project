#include "DetectorEngine.h"
#include "InprocServerDetector.h"

#include <memory>
#include <utility>
#include <vector>

// Polymorphism: By storing pointers to the base class IDetector, this vector can hold any detector you write in the future (InprocServerDetector, LocalServerDetector, AppIdDetector, etc.).
// std::unique_ptr: This handles memory management automatically. You don't need to write custom destructors or manual delete calls—when the DetectorEngine is destroyed, all registered detectors are safely deleted from RAM.
//std::move: Since std::unique_ptr cannot be copied (it enforces single ownership), std::move transfers ownership of the detector into the detectors vector.
//Modular Growth: When you build other Techniques (LocalServerDetector), you simply add RegisterDetector(std::make_unique<LocalServerDetector>()); inside the constructor without changing any other logic in the file.

DetectorEngine::DetectorEngine() {
    RegisterDetector(std::make_unique<InprocServerDetector>());
}

void DetectorEngine::RegisterDetector(std::unique_ptr<IDetector> detector) {
    detectors.push_back(std::move(detector));
}

// Analyzes parsed Procmon log events and returns flagged results
std::vector<DetectionResult> DetectorEngine::Analyze(const std::vector<ProcmonEvent>& events) {
    std::vector<DetectionResult> detectedResults;

    for (const auto& event : events) {
        // Pass event through registered detectors

        // It passes the exact same ProcmonEvent to every detector currently in the detectors vector.

        // If a detector finds a match, it appends a DetectionResult directly into detectedResults.
        for (const auto& detector : detectors) {
            detector->ProcessEvent(event, detectedResults);
        }
    }

    return detectedResults;
}