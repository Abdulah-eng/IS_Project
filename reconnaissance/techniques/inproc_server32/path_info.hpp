#pragma once

#include <string>

#include "../../helpers/registry_path.hpp"

struct InprocServer32PathInfo {
    Hive hive = Hive::Other;
    std::string hiveName;
    std::string keyIdentity;       // View-neutral, uppercase path through InprocServer32.
    std::string tailAfterKeyUpper; // Empty, \\(DEFAULT), \\THREADINGMODEL, etc.
    bool containsInprocServer32 = false;
    bool exactInprocServer32Key = false;
};

inline InprocServer32PathInfo analyzeInprocServer32Path(const std::string& rawPath) {
    InprocServer32PathInfo info;
    const ParsedRegistryPath parsed = parseRegistryPath(rawPath);
    info.hive = parsed.hive;
    info.hiveName = parsed.hiveName;
    if (parsed.hive == Hive::Other) return info;

    KeySegmentMatch match;
    if (!matchKeySegment(parsed, "\\INPROCSERVER32", match)) return info;

    info.containsInprocServer32 = true;
    info.keyIdentity = std::move(match.keyIdentity);
    info.tailAfterKeyUpper = std::move(match.tailAfterKeyUpper);
    info.exactInprocServer32Key = match.exactKey;
    return info;
}
