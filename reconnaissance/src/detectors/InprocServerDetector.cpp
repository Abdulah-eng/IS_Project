#include "IDetector.h"
#include "RegistryUtils.h"
#include "StringUtils.h"
#include "../include/Event.h"
#include "../include/IDetector.h"
#include <vector>
#include <string>
#include <InprocServerDetector.h>

std::string InprocServerDetector::GetName() const {
    return "InprocServerDetector";
}

void InprocServerDetector::ProcessEvent(const ProcmonEvent& event, std::vector<DetectionResult>& results) {
    std::string normPath = RegistryUtils::NormalizePath(event.path);

    // 1. Must target an InprocServer32 key
    if (!StringUtils::ContainsIgnoreCase(normPath, "\\inprocserver32")) {
        return;
    }

    // 2. Must target User Context (HKCU) where hijack shadowing occurs
    if (!RegistryUtils::IsHKCU(normPath)) {
        return;
    }

    std::string clsid = StringUtils::ExtractCLSID(event.path);

    // CASE A: Active Hijack / Creation (RegSetValue, RegCreateKey)
    // A process is writing/creating an InprocServer32 registration in HKCU
    if (event.operation == "RegSetValue" || event.operation == "RegCreateKey") {
        DetectionResult result;
        result.ruleName = GetName();
        result.description = "Active Hijack / Modification: HKCU InprocServer32 key created or updated for CLSID " + clsid;
        result.triggerEvent = event;
        results.push_back(result);
        return;
    }

    // CASE B: Active Hijack / Execution Query (SUCCESS)
    // A process successfully queries an InprocServer32 path under HKCU
    if ((event.operation == "RegQueryValue" || event.operation == "RegOpenKey") && 
        event.result == "SUCCESS") {
        DetectionResult result;
        result.ruleName = GetName();
        result.description = "Active Hijack Path: Process queried an existing HKCU InprocServer32 DLL for CLSID " + clsid;
        result.triggerEvent = event;
        results.push_back(result);
        return;
    }

    // CASE C: Hijackable Candidate Path (NAME NOT FOUND)
    // Process queried HKCU before falling back to HKLM. The missing HKCU path can be created to hijack.
    if ((event.operation == "RegQueryValue" || event.operation == "RegOpenKey") && 
        event.result == "NAME NOT FOUND") {
        DetectionResult result;
        result.ruleName = GetName();
        result.description = "Hijackable Candidate Path: Missing HKCU InprocServer32 entry queried for CLSID " + clsid;
        result.triggerEvent = event;
        results.push_back(result);
        return;
    }
}