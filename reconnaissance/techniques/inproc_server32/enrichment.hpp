#pragma once

#include <string>

#include "../../helpers/file_evidence.hpp"
#include "../../helpers/path_classify.hpp"
#include "../../helpers/signature_check.hpp"
#include "../../helpers/string_utils.hpp"

struct DllEnrichment {
    // is the DLL's directory writable
    std::string locationCategory;
    // does the DLL exist on disk
    std::string existsOnDisk;
    // was the DLL created during this Procmon trace 
    std::string createdDuringTrace;
    // is the DLL a bare filename (search-order risk) with no directory path
    std::string unqualifiedPath;
    // is the DLL signed with a valid certificate
    std::string signatureStatus;
};

// Answers, for one resolved DLL path, the questions the person asked for:
// is it under a user-writable directory, does it exist, was it created
// during this very trace, is it a bare filename (search-order risk), and
// (optionally) is it signed.
inline DllEnrichment enrichDllPath(const std::string& dllPath,
                                    const FileEvidenceIndex& evidenceIndex,
                                    bool checkSignatures) {
    // initialize the DllEnrichment struct
    DllEnrichment e;
    if (trim(dllPath).empty()) {
        e.locationCategory = "N/A";
        e.existsOnDisk = "N/A";
        e.createdDuringTrace = "N/A";
        e.unqualifiedPath = "N/A";
        e.signatureStatus = "N/A";
        return e;
    }

    // isUnqualifiedDllPath is true only if the string has no \, /, or drive letter (C:). So malware.dll is flagged; C:\Users\...\malware.dll is not. Bare names rely on Windows DLL search order, which often includes user-writable dirs.
    e.unqualifiedPath = isUnqualifiedDllPath(dllPath) ? "Yes (search-order hijack risk)" : "No";

    // Lookup is case-insensitive (path uppercased). classifyExistence returns:
    // "Exists" — successful CreateFile / Load Image
    // "Missing" — name/path not found
    // "Unknown (not observed in trace)" — no evidence for that path
    // This is trace observation, not a live GetFileAttributes check.

    const FileEvidence* ev = lookupFileEvidence(evidenceIndex, dllPath);
    e.existsOnDisk = classifyExistence(ev);

    // was the DLL created during this Procmon trace
    e.createdDuringTrace = (ev && ev->sawCreatedDuringTrace) ? "Yes" : "No";

    // is the DLL's directory writable
    const Writability heuristic = classifyPathWritability(dllPath);
    if (ev && ev->sawWriteEvidence) {
        e.locationCategory = "User-Writable (observed write activity in trace)";
    } else if (ev && ev->sawWriteDenied && heuristic != Writability::UserWritable) {
        e.locationCategory = "Protected (observed ACCESS DENIED on a write attempt)";
    } else {
        e.locationCategory = writabilityToString(heuristic) + " (path heuristic - verify ACL/icacls)";
    }
    // is the DLL signed with a valid certificate
    const SignatureStatus sig = getSignatureStatus(dllPath, checkSignatures);
    std::string sigText = signatureStatusToString(sig);
    if (!checkSignatures) {
        sigText += " (pass --check-signatures on a Windows build with the file reachable, "
                   "or verify manually with sigcheck / Get-AuthenticodeSignature)";
    }
    e.signatureStatus = sigText;

    return e;
}
