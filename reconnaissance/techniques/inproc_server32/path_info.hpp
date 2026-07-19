#pragma once

#include <string>

#include "../../helpers/registry_path.hpp"

struct InprocServer32PathInfo {
    // hive / hiveName — which registry hive the path lives in (HKCU, HKLM, HKCR, or Other), as an enum plus its short string name. This is what lets the correlator distinguish "the per-user miss" from "the system fallback."
    Hive hive = Hive::Other;
    std::string hiveName;
    // a view-neutral, uppercased path up through the InprocServer32 segment. "View-neutral" means the WOW6432Node (32-bit) portion has already been stripped by the parser, so the same COM class produces the same identity whether it was touched via the 32- or 64-bit registry view.
    // Example: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32" -> "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}"
    std::string keyIdentity;
    // whatever comes after InprocServer32 in the path. Empty means the path ended right at the key itself; otherwise it's something like \(DEFAULT) or \THREADINGMODEL
    std::string tailAfterKeyUpper;
    // true if the path contains the string "InprocServer32"
    bool containsInprocServer32 = false;
    // true if the path ends with the string "InprocServer32"
    bool exactInprocServer32Key = false;
};

inline InprocServer32PathInfo analyzeInprocServer32Path(const std::string& rawPath) {
    InprocServer32PathInfo info;
    // First it calls parseRegistryPath, which normalizes the path (collapses backslashes, uppercases for comparison), recognizes the hive prefix — including both long and short forms like HKEY_CURRENT_USER\Software\Classes\ and HKCU\Software\Classes\ — and strips Wow6432Node. It copies the hive info out immediately. If the path didn't match any known hive prefix (Hive::Other), there's nothing more to say, so it returns early with just the hive set.
    const ParsedRegistryPath parsed = parseRegistryPath(rawPath);
    info.hive = parsed.hive;
    info.hiveName = parsed.hiveName;
    if (parsed.hive == Hive::Other) return info;

    // Then it looks for the exact string "InprocServer32" anywhere in the path. If it finds it, it extracts the key identity (the part before "InprocServer32") and the tail (what comes after it). If the match is exact (meaning the path ended exactly at "InprocServer32"), it also sets exactInprocServer32Key to true.
    KeySegmentMatch match;
    if (!matchKeySegment(parsed, "\\INPROCSERVER32", match)) return info;

    info.containsInprocServer32 = true;
    info.keyIdentity = std::move(match.keyIdentity);
    info.tailAfterKeyUpper = std::move(match.tailAfterKeyUpper);
    info.exactInprocServer32Key = match.exactKey;
    return info;
}
