#include "InprocServerDetector.h"

std::string InprocServerDetector::GetName() const {
    return "InprocServerDetector";
}

void InprocServerDetector::ProcessEvent(
    const ProcmonEvent& event,
    std::vector<DetectionResult>& results) {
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
    if (event.operation == "RegSetValue" || event.operation == "RegCreateKey") {
        DetectionResult result;
        result.ruleName = GetName();
        result.isHijackable = true;
        result.description = "Active Hijack / Modification: HKCU InprocServer32 key created or updated for CLSID " + clsid;
        result.triggerEvent = event;
        results.push_back(result);
        return;
    }

    // CASE B: Active Hijack / Execution Query (SUCCESS)
    if ((event.operation == "RegQueryValue" || event.operation == "RegOpenKey") &&
        event.result == "SUCCESS") {
        DetectionResult result;
        result.ruleName = GetName();
        result.isHijackable = true;
        result.description = "Active Hijack Path: Process queried an existing HKCU InprocServer32 DLL for CLSID " + clsid;
        result.triggerEvent = event;
        results.push_back(result);
        return;
    }

    // CASE C: Hijackable Candidate Path (NAME NOT FOUND)
    if ((event.operation == "RegQueryValue" || event.operation == "RegOpenKey") &&
        event.result == "NAME NOT FOUND") {
        DetectionResult result;
        result.ruleName = GetName();
        result.isHijackable = true;
        result.description = "Hijackable Candidate Path: Missing HKCU InprocServer32 entry queried for CLSID " + clsid;
        result.triggerEvent = event;
        results.push_back(result);
    }
}