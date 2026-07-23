#include "LocalServerDetector.h"
#include "RegistryUtils.h"
#include "StringUtils.h"
#include "PathUtils.h"

void LocalServerDetector::ProcessEvent(const ProcmonEvent& event, std::vector<DetectionResult>& results) {
    std::string normPath = RegistryUtils::NormalizePath(event.path);

    // 1. Target must be a LocalServer32 key
    if (!StringUtils::ContainsIgnoreCase(normPath, "\\localserver32")) {
        return;
    }

    std::string clsid = StringUtils::ExtractCLSID(event.path);
    std::string dataValue = PathUtils::ExtractPathFromDetail(event.detail);

    // -------------------------------------------------------------
    // CATEGORY A: HKCU Shadowing & Lookups
    // -------------------------------------------------------------
    if (RegistryUtils::IsHKCU(normPath)) {
        
        // A1: Active Hijack / Creation in HKCU
        if (event.operation == "RegSetValue" || event.operation == "RegCreateKey") {
            DetectionResult result;
            result.ruleName = "LocalServerDetector: Creation or Modification";
            result.triggerEvent = event;
            results.push_back(result);
        }

        // A2: Active Query on HKCU Key (SUCCESS)
        else if ((event.operation == "RegQueryValue" || event.operation == "RegOpenKey") && event.result == "SUCCESS") {
            DetectionResult result;
            result.ruleName = "LocalServerDetector: Successful Execution Query";
            result.triggerEvent = event;
            results.push_back(result);
        }

        // A3: Missing HKCU Key (NAME NOT FOUND)
        else if ((event.operation == "RegQueryValue" || event.operation == "RegOpenKey") && event.result == "NAME NOT FOUND") {
            DetectionResult result;
            result.ruleName = "LocalServerDetector: HKCU Candidate Path (NAME NOT FOUND)";
            result.triggerEvent = event;
            results.push_back(result);
        }
    }

    // -------------------------------------------------------------
    // CATEGORY B: Structural Flaws in Executable Paths (HKCU & HKLM)
    // -------------------------------------------------------------
    if (!dataValue.empty() && (event.operation == "RegQueryValue" || event.operation == "RegSetValue")) {
            
        // B1: Unquoted Path with Spaces
        if (StringUtils::IsUnquotedWithSpaces(dataValue)) {
            DetectionResult result;
            result.ruleName = "LocalServerDetector: Unquoted Path with Spaces";
            result.triggerEvent = event;
            results.push_back(result);
        }

        // B2: Relative Executable Path
        if (StringUtils::IsRelativePath(dataValue)) {
            DetectionResult result;
            result.ruleName = "LocalServerDetector: Relative Executable Path";            
            result.triggerEvent = event;
            results.push_back(result);
        }

        // B3: Executable Points to User-Controlled / Writable Directory
        if (PathUtils::IsUserWritableDirectory(dataValue)) {
            DetectionResult result;
            result.ruleName = "LocalServerDetector: Writable Executable Path";
            result.triggerEvent = event;
            results.push_back(result);
        }
    }
};
