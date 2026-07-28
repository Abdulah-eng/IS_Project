#include "WritablePathDetector.h"
#include "RegistryUtils.h"
#include "StringUtils.h"
#include "PathUtils.h"

void WritablePathDetector::ProcessEvent(const ProcmonEvent& event, std::vector<DetectionResult>& results) {
    // Filter: Must be a value query/set operation
    if (event.operation != "RegQueryValue" && event.operation != "RegSetValue") {
        return;
    }


    bool isServerKey = StringUtils::ContainsIgnoreCase(event.path, "\\inprocserver32") ||
                       StringUtils::ContainsIgnoreCase(event.path, "\\localserver32");

    if (!isServerKey) {
        return;
    }

    // Extract the target binary path from Procmon's Detail field
    std::string targetBinaryPath = PathUtils::ExtractPathFromDetail(event.detail);
    if (targetBinaryPath.empty()) {
        return;
    }

    // Check if the binary path points to a user-writable directory
    if (PathUtils::IsUserWritableDirectory(targetBinaryPath)) {

        DetectionResult result;
        result.ruleName = "WritablePathDetector";
        result.triggerEvent = event;
        results.push_back(result);
    }
}
