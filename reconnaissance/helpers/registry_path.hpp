#pragma once

#include <algorithm>
#include <initializer_list>
#include <string>

#include "string_utils.hpp"

enum class Hive { Other, HKCU, HKLM, HKCR };

inline bool hiveMatches(Hive h, std::initializer_list<Hive> allowed) {
    for (Hive a : allowed) {
        if (h == a) return true;
    }
    return false;
}

struct ParsedRegistryPath {
    Hive hive = Hive::Other;
    std::string hiveName;
    std::string relative;      // After hive prefix + WOW64 strip (original case).
    std::string relativeUpper; // Uppercase of relative.
};

inline std::string normalizeRegistryPath(std::string path) {
    path = trim(path);
    std::replace(path.begin(), path.end(), '/', '\\');

    std::string out;
    out.reserve(path.size());
    bool previousSlash = false;
    for (char ch : path) {
        if (ch == '\\') {
            if (!previousSlash) out.push_back(ch);
            previousSlash = true;
        } else {
            out.push_back(ch);
            previousSlash = false;
        }
    }
    while (!out.empty() && out.back() == '\\') out.pop_back();
    return out;
}

// Parse hive + Classes prefix and strip Wow6432Node. Technique-agnostic.
inline ParsedRegistryPath parseRegistryPath(const std::string& rawPath) {
    const std::string path = normalizeRegistryPath(rawPath);
    const std::string upper = upperAscii(path);

    struct Prefix {
        const char* text;
        Hive hive;
        const char* name;
    };
    static const Prefix prefixes[] = {
        {"HKEY_CURRENT_USER\\SOFTWARE\\CLASSES\\", Hive::HKCU, "HKCU"},
        {"HKCU\\SOFTWARE\\CLASSES\\", Hive::HKCU, "HKCU"},
        {"HKEY_LOCAL_MACHINE\\SOFTWARE\\CLASSES\\", Hive::HKLM, "HKLM"},
        {"HKLM\\SOFTWARE\\CLASSES\\", Hive::HKLM, "HKLM"},
        {"HKEY_CLASSES_ROOT\\", Hive::HKCR, "HKCR"},
        {"HKCR\\", Hive::HKCR, "HKCR"}
    };

    ParsedRegistryPath info;
    for (const auto& p : prefixes) {
        const std::string prefixUpper = upperAscii(p.text);
        if (upper.rfind(prefixUpper, 0) == 0) {
            info.hive = p.hive;
            info.hiveName = p.name;
            info.relative = path.substr(prefixUpper.size());
            break;
        }
    }
    if (info.hive == Hive::Other) return info;

    // Treat the 32-bit registry view as the same COM class identity for correlation.
    // The actual source path is still preserved in the output.
    info.relativeUpper = upperAscii(info.relative);
    const std::string wowPrefix = "WOW6432NODE\\";
    if (info.relativeUpper.rfind(wowPrefix, 0) == 0) {
        info.relative = info.relative.substr(wowPrefix.size());
        info.relativeUpper = upperAscii(info.relative);
    }
    return info;
}

// Match a key segment marker (e.g. "\\INPROCSERVER32", "\\TREATAS") in the relative path.
struct KeySegmentMatch {
    std::string keyIdentity;       // Uppercase path through the marker key.
    std::string tailAfterKeyUpper; // Empty, \\(DEFAULT), \\THREADINGMODEL, etc.
    bool exactKey = false;
};

inline bool matchKeySegment(const ParsedRegistryPath& parsed,
                            const std::string& markerUpper,
                            KeySegmentMatch& out) {
    if (parsed.hive == Hive::Other) return false;

    const std::size_t markerPos = parsed.relativeUpper.find(markerUpper);
    if (markerPos == std::string::npos) return false;

    const std::size_t keyEnd = markerPos + markerUpper.size();
    if (keyEnd < parsed.relativeUpper.size() && parsed.relativeUpper[keyEnd] != '\\') {
        return false; // e.g. InprocServer32Something, not the registry key segment.
    }

    out.keyIdentity = parsed.relativeUpper.substr(0, keyEnd);
    out.tailAfterKeyUpper = parsed.relativeUpper.substr(keyEnd);
    out.exactKey = out.tailAfterKeyUpper.empty();
    return true;
}
