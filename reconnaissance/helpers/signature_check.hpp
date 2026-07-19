#pragma once

#include <string>

// A Procmon CSV export carries no Authenticode information at all, so
// "unsigned" can only be answered by actually inspecting the file. This is
// opt-in (--check-signatures) and only does anything on a Windows build
// where the referenced DLL path is still reachable from the analysis
// machine (same host, or an offline copy/mount at the same path). On any
// other platform/build it degrades to "Not Checked" rather than guessing.
enum class SignatureStatus { Signed, Unsigned, Missing, NotChecked, CheckError };

inline std::string signatureStatusToString(SignatureStatus s) {
    switch (s) {
        case SignatureStatus::Signed:     return "Signed";
        case SignatureStatus::Unsigned:   return "Unsigned";
        case SignatureStatus::Missing:    return "Missing (file not found for check)";
        case SignatureStatus::CheckError: return "Check Error";
        default:                          return "Not Checked";
    }
}

#ifdef _WIN32
#include <windows.h>
#include <softpub.h>
#include <wincrypt.h>
#include <wintrust.h>
// Link with: -lwintrust -lcrypt32

inline SignatureStatus checkAuthenticodeSignatureImpl(const std::string& path) {
    std::wstring wpath(path.begin(), path.end());

    WINTRUST_FILE_INFO fileInfo{};
    fileInfo.cbStruct = sizeof(fileInfo);
    fileInfo.pcwszFilePath = wpath.c_str();

    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    WINTRUST_DATA trustData{};
    trustData.cbStruct = sizeof(trustData);
    trustData.dwUIChoice = WTD_UI_NONE;
    trustData.fdwRevocationChecks = WTD_REVOKE_NONE;
    trustData.dwUnionChoice = WTD_CHOICE_FILE;
    trustData.pFile = &fileInfo;
    trustData.dwStateAction = WTD_STATEACTION_VERIFY;

    const LONG status = WinVerifyTrust(nullptr, &action, &trustData);

    trustData.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(nullptr, &action, &trustData);

    if (status == ERROR_SUCCESS) return SignatureStatus::Signed;
    if (status == TRUST_E_NOSIGNATURE) return SignatureStatus::Unsigned;
    // Any other trust failure (revoked, chain issues, expired, tampered) is
    // treated conservatively as "not a trusted signature" for triage
    // purposes; the Notes column still records this is an approximation.
    return SignatureStatus::Unsigned;
}

inline SignatureStatus getSignatureStatus(const std::string& path, bool enabled) {
    if (!enabled || path.empty()) return SignatureStatus::NotChecked;
    const DWORD attrs = GetFileAttributesA(path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) return SignatureStatus::Missing;
    return checkAuthenticodeSignatureImpl(path);
}

#else

inline SignatureStatus getSignatureStatus(const std::string& /*path*/, bool /*enabled*/) {
    return SignatureStatus::NotChecked;
}

#endif
