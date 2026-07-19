#pragma once

#include <string>

// A small, transparent point score meant to help a human triage a long
// candidate list first. It is a heuristic aid, not a certainty rating --
// always confirm a "High" (or any) finding by hand before acting on it.
inline std::string scoreSeverity(const std::string& findingType,
                                  const std::string& existsOnDisk,
                                  const std::string& locationCategory,
                                  const std::string& unqualifiedPath,
                                  const std::string& createdDuringTrace) {
    int score = 0;

    if (findingType.find("Hijack Opportunity") != std::string::npos) score += 2;
    if (findingType.find("Active Shadow") != std::string::npos) score += 2;
    if (findingType.find("Empty Default") != std::string::npos) score += 1;

    if (existsOnDisk == "Missing") score += 2;
    if (locationCategory.find("User-Writable") != std::string::npos) score += 2;
    else if (locationCategory.find("Possibly Writable") != std::string::npos) score += 1;
    if (unqualifiedPath.rfind("Yes", 0) == 0) score += 2;
    if (createdDuringTrace == "Yes") score += 1;

    if (score >= 6) return "High";
    if (score >= 3) return "Medium";
    return "Low";
}
