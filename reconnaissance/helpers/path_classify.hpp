//An Access Control List (ACL) in Windows is a list of permissions attached to an object (like a file, folder, or Active Directory resource) that defines exactly which users and groups are authorized to access, modify, or interact with it
#pragma once

#include <algorithm>
#include <string>

#include "string_utils.hpp"

// A Procmon export tells us nothing about actual DACLs -- only paths and
// outcomes. This module encodes well-known *default* Windows layout rules
// (a per-user profile is writable by that user, System32/Program Files are
// not, etc.) so candidates can be triaged quickly. It is a heuristic aid,
// not a substitute for actually checking the ACL (icacls) on the target
// system.

// UserWritable (standard user can write there by default), 
// PossiblyWritable (writable on many default installs, but hardening-dependent), 
// ProtectedSystem (admin/system only by default), 
// Unknown (no rule matched).
enum class Writability { UserWritable, PossiblyWritable, ProtectedSystem, Unknown };

// writabilityToString converts the Writability enum to a string.
inline std::string writabilityToString(Writability w) {
    switch (w) {
        case Writability::UserWritable:    return "User-Writable";
        case Writability::PossiblyWritable: return "Possibly Writable (verify ACL)";
        case Writability::ProtectedSystem: return "Protected (Admin/System)";
        default:                           return "Unknown";
    }
}

// Two normalizations before any marker matching happens:
// 1. Convert all forward slashes to backslashes.
// 2. Convert all letters to uppercase.
inline std::string normalizeSlashesUpper(const std::string& rawPath) {
    std::string p = upperAscii(rawPath);
    std::replace(p.begin(), p.end(), '/', '\\');
    return p;
}

// Heuristic path classification for the common user-writable locations
// named in COM-hijack guidance: %APPDATA%, %LOCALAPPDATA%, %TEMP%,
// Downloads, Desktop, Documents, and other per-profile locations.
inline Writability classifyPathWritability(const std::string& rawPath) {
    if (trim(rawPath).empty()) return Writability::Unknown;
    const std::string p = normalizeSlashesUpper(rawPath);

    // The userWritableMarkers array contains the paths that are writable by the current user.
    static const char* userWritableMarkers[] = {
        "\\APPDATA\\ROAMING\\",
        "\\APPDATA\\LOCAL\\",
        "\\APPDATA\\LOCALLOW\\",
        "\\DOWNLOADS\\",
        "\\DESKTOP\\",
        "\\DOCUMENTS\\",
        "\\USERS\\PUBLIC\\",
        "\\ONEDRIVE\\",
    };
    // Iterate through the userWritableMarkers array and check if the path contains any of the markers.
    for (const auto* marker : userWritableMarkers) {
        if (p.find(marker) != std::string::npos) return Writability::UserWritable;
    }

    // %TEMP% for a service/system context and \ProgramData are writable by
    // "Users" on many default installs, but this varies with hardening, so
    // treat them as a weaker signal than an actual per-profile path.
    if (p.find("\\WINDOWS\\TEMP\\") != std::string::npos) return Writability::PossiblyWritable;
    if (p.find("\\PROGRAMDATA\\") != std::string::npos) return Writability::PossiblyWritable;

    // Any other path under \Users\<name>\... is still inside that user's
    // own profile and is therefore effectively user-writable even if it
    // didn't match one of the specific markers above.
    const std::size_t usersPos = p.find("\\USERS\\");
    if (usersPos != std::string::npos) {
        const std::size_t nameStart = usersPos + 7; // length of "\USERS\"
        const std::size_t nextSlash = p.find('\\', nameStart);
        if (nextSlash != std::string::npos && nextSlash > nameStart) {
            return Writability::UserWritable;
        }
    }

    // The protectedMarkers array contains the paths that are protected by the system.
    static const char* protectedMarkers[] = {
        "\\WINDOWS\\SYSTEM32\\",
        "\\WINDOWS\\SYSWOW64\\",
        "\\WINDOWS\\WINSXS\\",
        "\\PROGRAM FILES\\",
        "\\PROGRAM FILES (X86)\\",
        "\\WINDOWS\\",
    };
    for (const auto* marker : protectedMarkers) {
        if (p.find(marker) != std::string::npos) return Writability::ProtectedSystem;
    }

    return Writability::Unknown;
}

// A bare filename with no directory component ("evil.dll") relies on the
// Windows DLL search order to be resolved, which frequently includes
// locations a standard user can influence. This is a related but distinct
// hijack primitive worth flagging alongside writable-path findings.
inline bool isUnqualifiedDllPath(const std::string& rawPath) {
    const std::string p = trim(rawPath);
    if (p.empty()) return false;
    if (p.find('\\') != std::string::npos) return false;
    if (p.find('/') != std::string::npos) return false;
    if (p.size() > 1 && p[1] == ':') return false;
    return true;
}
