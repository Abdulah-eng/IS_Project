// Additional notes:
// HKEY_CLASSES_ROOT (HKCR) isn't a hive with its own storage — it's a merged, virtual view built by Windows at lookup time, combining HKEY_LOCAL_MACHINE\Software\Classes and HKEY_CURRENT_USER\Software\Classes, with the per-user copy taking precedence when both exist. So when Procmon logs an app going through HKCR\CLSID\{guid}\InprocServer32, that's the OS-mediated merged lookup — you can't tell from that path alone which underlying hive actually answered it.
// HKEY_CURRENT_USER\Software\Classes and HKEY_LOCAL_MACHINE\Software\Classes are the two real, physical locations that feed into that merge. This is exactly why the tool cares about them specifically — the whole miss/fallback detection logic (from the correlator you looked at earlier) depends on seeing the actual physical hive that was probed: HKCU failing, then HKLM (or the merged HKCR) succeeding. If it only recognized HKCR, it would never see the underlying HKCU miss that makes this technique interesting in the first place.


#pragma once

#include <algorithm>
#include <initializer_list>
#include <string>

#include "string_utils.hpp"

// The three standard registry hives, plus a catch-all "Other" for unrecognized paths.
// Used in techniques/inproc_server32/correlator.hpp to filter registry path events.
enum class Hive { Other, HKCU, HKLM, HKCR };

// Check if a hive matches any of the allowed hives.
// example: hiveMatches(Hive::HKCU, {Hive::HKCU, Hive::HKLM}) returns true
inline bool hiveMatches(Hive h, std::initializer_list<Hive> allowed) {
    for (Hive a : allowed) {
        if (h == a) return true;
    }
    return false;
}

// A parsed registry path, containing the hive, hive name, and relative path.
// Example: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"
//   hive: Hive::HKLM
//   hiveName: "HKLM"
//   relative: "SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"
//   relativeUpper: "SOFTWARE\CLASSES\CLSID\{00020420-0000-0000-C000-000000000046}\INPROCSERVER32"
struct ParsedRegistryPath {
    Hive hive = Hive::Other;
    std::string hiveName;
    std::string relative;      // After hive prefix + WOW64 strip (original case).
    std::string relativeUpper; // Uppercase of relative.
};

// Normalize a registry path to a standard format.
// Example: "HKLM/SOFTWARE/Classes/CLSID/{00020420-0000-0000-C000-000000000046}/InprocServer32"
//   becomes: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"

// This cleans up a raw path string before anything tries to parse it:

// trim — strip leading/trailing whitespace.
// Replace any forward slashes with backslashes (defensive, in case a path ever got mangled to /-style separators).
// Collapse repeated backslashes down to one (A\\\\B → A\B), tracked with the previousSlash flag as it walks character by character.
// Strip any trailing backslash(es) entirely, so ...\InprocServer32\ and ...\InprocServer32 are treated identically.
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
// Example: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"
//   becomes: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"
//   hive: Hive::HKLM
//   hiveName: "HKLM"
//   relative: "SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"
//   relativeUpper: "SOFTWARE\CLASSES\CLSID\{00020420-0000-0000-C000-000000000046}\INPROCSERVER32"
inline ParsedRegistryPath parseRegistryPath(const std::string& rawPath) {
    const std::string path = normalizeRegistryPath(rawPath);
    const std::string upper = upperAscii(path);

    // A list of known registry path prefixes and their corresponding hive and hive name.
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

    // Iterate through the prefixes and check if the path starts with any of them.
    // If it does, set the hive and hive name, and the relative path.
    // If no prefix is found, set the hive to Other.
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

// Example: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"
//   becomes: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"
//   keyIdentity: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"
//   tailAfterKeyUpper: ""
//   exactKey: true

// Example: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32\THREADINGMODEL"
//   becomes: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"
//   keyIdentity: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"
//   tailAfterKeyUpper: "\THREADINGMODEL"
//   exactKey: false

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

// On 64-bit Windows, both 32-bit and 64-bit applications can run simultaneously through the WOW64 compatibility layer. Because a process can only load DLLs that match its own architecture, Windows maintains separate COM registrations for 32-bit and 64-bit in-process COM servers. A 64-bit process reads COM registrations from the standard HKLM\Software\Classes\CLSID location, while a 32-bit process is transparently redirected to the HKLM\Software\Classes\WOW6432Node\CLSID view. Applications are unaware of this redirection—they simply request a CLSID, and the COM runtime automatically resolves the appropriate registration based on the process architecture. Tools such as Process Monitor reveal the actual physical registry path accessed, which is why WOW6432Node appears in Procmon traces for 32-bit processes.