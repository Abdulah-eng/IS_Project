#include "DetectorEngine.h"
#include "InprocServerDetector.h"
#include "WritablePathDetector.h"
#include "LocalServerDetector.h"
#include "hkcrDetector.h"
#include <chrono>
#include <iostream>

// Polymorphism: By storing pointers to the base class IDetector, this vector can hold any detector you write in the future (InprocServerDetector, LocalServerDetector, AppIdDetector, etc.).

// std::unique_ptr: This handles memory management automatically. You don't need to write custom destructors or manual delete calls—when the DetectorEngine is destroyed, all registered detectors are safely deleted from RAM.

//std::move: Since std::unique_ptr cannot be copied (it enforces single ownership), std::move transfers ownership of the detector into the detectors vector.

//Modular Growth: When you build other Techniques (LocalServerDetector), you simply add RegisterDetector(std::make_unique<LocalServerDetector>()); inside the constructor without changing any other logic in the file.


DetectorEngine::DetectorEngine() {
    // Register default detectors here

    // RegisterDetector(std::make_unique<InprocServerDetector>());

    // 2. File-system permission / Writable path detector
    // RegisterDetector(std::make_unique<WritablePathDetector>());

    // 1. InprocServer32 hijack detector
    RegisterDetector(std::make_unique<LocalServerDetector>());

    //RegisterDetector(std::make_unique<hkcrDetector>());
}

void DetectorEngine::RegisterDetector(std::unique_ptr<IDetector> detector) {
    detectors.push_back(std::move(detector));
}

// Analyzes parsed Procmon log events and returns flagged results
std::vector<DetectionResult> DetectorEngine::Analyze(const std::vector<ProcmonEvent>& events) {
    std::vector<DetectionResult> detectedResults;
    const auto startedAt = std::chrono::steady_clock::now();
    const size_t progressInterval = 100000;

    for (size_t index = 0; index < events.size(); ++index) {
        const auto& event = events[index];
        // Pass event through registered detectors

        // It passes the exact same ProcmonEvent to every detector currently in the detectors vector.

        // If a detector finds a match, it appends a DetectionResult directly into detectedResults.
        for (const auto& detector : detectors) {
            detector->ProcessEvent(event, detectedResults);
        }

        if ((index + 1) % progressInterval == 0 || index + 1 == events.size()) {
            const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::steady_clock::now() - startedAt
            ).count();

            std::cout << "[*] Analyzed " << (index + 1) << "/" << events.size()
                      << " events, detections=" << detectedResults.size()
                      << ", elapsed=" << elapsed << "s" << std::endl;
        }
    }

    return detectedResults;
}
