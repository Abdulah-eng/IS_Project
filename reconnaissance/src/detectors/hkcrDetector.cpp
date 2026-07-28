#include "IDetector.h"
#include "RegistryUtils.h"
#include "StringUtils.h"
#include "../include/Event.h"
#include "../include/IDetector.h"
#include <vector>
#include <string>
#include "hkcrDetector.h"


void hkcrDetector::ProcessEvent(const ProcmonEvent& event, std::vector<DetectionResult>& results) {
    std::string normPath = RegistryUtils::NormalizePath(event.path);

    // 1. Must target an InprocServer32 key
    if (!StringUtils::ContainsIgnoreCase(normPath, "\\inprocserver32")) {
        return;
    }

    // 2. Must target User Context (HKCU) where hijack shadowing occurs
    if (!RegistryUtils::IsHKCR(normPath)) {
        return;
    }

    std::string clsid = StringUtils::ExtractCLSID(event.path);

    DetectionResult result;
    result.ruleName = "hkcrDetector: contains hkcr path";
    result.triggerEvent = event;
    results.push_back(result);
    return;
}
