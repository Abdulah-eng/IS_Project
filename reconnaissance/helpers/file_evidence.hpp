#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "procmon.hpp"
#include "string_utils.hpp"

// Direct, trace-native evidence about a filesystem path, gathered by
// scanning every row that touches it (any process, any time in the trace).
// This is strictly better evidence than a path-name heuristic when it is
// available, because it reflects what Windows actually reported for that
// exact path during the capture.
struct FileEvidence {
    bool sawSuccessOpenOrLoad = false; // CreateFile/Load Image succeeded -> file exists
    bool sawMissing = false;           // CreateFile failed with a not-found style result
    bool sawCreatedDuringTrace = false; // OpenResult: Created/Overwritten -> brand new file
    bool sawWriteEvidence = false;      // WriteFile success, or a write-intent open that succeeded
    bool sawWriteDenied = false;        // a write-intent open was explicitly refused
};

using FileEvidenceIndex = std::unordered_map<std::string, FileEvidence>;

inline bool detailWantsWriteAccess(const std::string& detailUpper) {
    return detailUpper.find("WRITE DATA") != std::string::npos ||
           detailUpper.find("GENERIC WRITE") != std::string::npos ||
           detailUpper.find("APPEND DATA") != std::string::npos;
}

inline FileEvidenceIndex buildFileEvidenceIndex(const std::vector<ProcmonRow>& rows) {
    FileEvidenceIndex index;

    for (const auto& row : rows) {
        if (trim(row.path).empty()) continue;

        const std::string opUpper = upperAscii(trim(row.operation));
        const std::string resultUpper = upperAscii(trim(row.result));
        const std::string detailUpper = upperAscii(row.detail);

        const bool isCreateFile = (opUpper == "CREATEFILE");
        const bool isLoadImage = (opUpper == "LOAD IMAGE" || opUpper == "LOADIMAGE");
        const bool isWriteFile = (opUpper == "WRITEFILE");
        const bool isSetInfo =
            opUpper == "SETENDOFFILEINFORMATIONFILE" ||
            opUpper == "SETALLOCATIONINFORMATIONFILE" ||
            opUpper == "SETDISPOSITIONINFORMATIONFILE" ||
            opUpper == "SETRENAMEINFORMATIONFILE";

        if (!isCreateFile && !isLoadImage && !isWriteFile && !isSetInfo) continue;

        FileEvidence& ev = index[upperAscii(trim(row.path))];

        const bool success = (resultUpper == "SUCCESS");
        const bool missing = resultUpper.find("NAME NOT FOUND") != std::string::npos ||
                              resultUpper.find("PATH NOT FOUND") != std::string::npos ||
                              resultUpper.find("OBJECT NAME NOT FOUND") != std::string::npos;
        const bool accessDenied = (resultUpper == "ACCESS DENIED");

        if ((isCreateFile || isLoadImage) && success) {
            ev.sawSuccessOpenOrLoad = true;
            if (detailUpper.find("OPENRESULT: CREATED") != std::string::npos ||
                detailUpper.find("OPENRESULT:CREATED") != std::string::npos ||
                detailUpper.find("OPENRESULT: OVERWRITTEN") != std::string::npos) {
                ev.sawCreatedDuringTrace = true;
            }
            if (detailWantsWriteAccess(detailUpper)) {
                ev.sawWriteEvidence = true;
            }
        } else if (isCreateFile && missing) {
            ev.sawMissing = true;
        } else if (isCreateFile && accessDenied && detailWantsWriteAccess(detailUpper)) {
            ev.sawWriteDenied = true;
        }

        if (isWriteFile && success) ev.sawWriteEvidence = true;
        if (isSetInfo && success) ev.sawWriteEvidence = true;
    }

    return index;
}

inline const FileEvidence* lookupFileEvidence(const FileEvidenceIndex& index, const std::string& path) {
    if (trim(path).empty()) return nullptr;
    const auto it = index.find(upperAscii(trim(path)));
    return it == index.end() ? nullptr : &it->second;
}

inline std::string classifyExistence(const FileEvidence* ev) {
    if (!ev) return "Unknown (not observed in trace)";
    if (ev->sawSuccessOpenOrLoad) return "Exists";
    if (ev->sawMissing) return "Missing";
    return "Unknown (not observed in trace)";
}
