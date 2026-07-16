#pragma once

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "../../helpers/procmon.hpp"
#include "../../helpers/registry_path.hpp"
#include "../../helpers/string_utils.hpp"
#include "../technique.hpp"
#include "candidate.hpp"
#include "path_info.hpp"

// HKCU Missing Event
// Check if the row is a RegOpenKey operation with a NAME NOT FOUND result, and the hive is HKCU.
// Also check if the row contains the exact InprocServer32 key.
inline bool isHkcuMissEvent(const ProcmonRow& row, const InprocServer32PathInfo& reg) {
    return iequals(row.operation, "RegOpenKey") &&
           iequals(row.result, "NAME NOT FOUND") &&
           reg.hive == Hive::HKCU &&
           reg.exactInprocServer32Key;
}

// Fallback Open Event
// Check if the row is a RegOpenKey operation with a SUCCESS result, and the hive is HKCR or HKLM.
// Also check if the row contains the exact InprocServer32 key.
inline bool isFallbackOpenEvent(const ProcmonRow& row,
                                const InprocServer32PathInfo& rowReg,
                                const InprocServer32PathInfo& missReg) {
    if (!iequals(row.operation, "RegOpenKey") || !iequals(row.result, "SUCCESS")) return false;
    if (rowReg.hive != Hive::HKCR && rowReg.hive != Hive::HKLM) return false;
    if (!rowReg.exactInprocServer32Key) return false;
    return rowReg.keyIdentity == missReg.keyIdentity;
}

// DLL Query Event
// Check if the row is a RegQueryValue operation with a SUCCESS result, and the hive is HKCR or HKLM.
// Also check if the row contains the exact InprocServer32 key.
// Also check if the tail after the key is the default value (\\(DEFAULT)).
// It uses the extractDataFromDetail function to retrieve the DLL Path from the row.detail string.
inline bool isDllQueryEvent(const ProcmonRow& row,
                            const InprocServer32PathInfo& rowReg,
                            const InprocServer32PathInfo& missReg) {
    const std::string opUpper = upperAscii(trim(row.operation));
    if (opUpper != "REGQUERYVALUE" && opUpper != "REGQUERYVALUEEX") return false;
    if (!iequals(row.result, "SUCCESS")) return false;
    if (rowReg.hive != Hive::HKCR && rowReg.hive != Hive::HKLM) return false;
    if (!rowReg.containsInprocServer32) return false;
    if (rowReg.keyIdentity != missReg.keyIdentity) return false;
    return isDefaultValueTail(rowReg.tailAfterKeyUpper);
}


// Candidate Deduplication Key
// Create a unique key for each candidate based on the process name, PID, HKCU missing path, and DLL path.
inline std::string candidateDedupeKey(const InprocServer32Candidate& c) {
    return upperAscii(c.process) + "|" + trim(c.pid) + "|" +
           upperAscii(normalizeRegistryPath(c.hkcuPath)) + "|" +
           upperAscii(c.dllPath);
}

/*
[Row i: HKCU Attempt] ──> RegOpenKey ──> NAME NOT FOUND (Target: InprocServer32)
       │
       ▼
    [Scan forward up to N rows]
[Row j: Fallback Open] ─> RegOpenKey ──> SUCCESS (Target: HKLM or HKCR match)
       │
       ▼ 
    [Scan further forward if needed]
[Row k: Fallback Read] ─> RegQueryValue ─> SUCCESS (Extracts actual DLL Path)
----------------------------------------------------------
The flow of the algorithm is as follows:
Find a Missing HKCU Trigger (Row i): It loops through the rows looking for a registry event where a process tried to open (RegOpenKey) an exact InprocServer32 key in the Current User hive (HKCU), but failed with NAME NOT FOUND.
Look for the Fallback (Row j): Once a trigger is hit, it scans forward in time (up to a default --max-gap of 5,000 rows) looking for the same process successfully opening (SUCCESS) the exact same COM class GUID/identity inside HKLM or HKCR.
Extract the DLL Path (Row k): If it finds the fallback, it attempts to read the path of the legitimate DLL. If the path isn't listed in the open event, it continues scanning forward to find the subsequent RegQueryValue or RegQueryValueEx operation that successfully read the registry key's default value.
Deduplication: Unless --no-dedupe is passed, the tool keeps track of findings via a unique string composite (Process|PID|HKCU Path|DLL Path) in a std::set to ensure the final output isn't flooded with repetitive entries.
----------------------------------------------------------
*/  
inline std::vector<InprocServer32Candidate> findInprocServer32Candidates(
    const std::vector<ProcmonRow>& rows,
    const TechniqueOptions& opts) {
    std::vector<InprocServer32PathInfo> regs;
    regs.reserve(rows.size());
    for (const auto& row : rows) {
        regs.push_back(analyzeInprocServer32Path(row.path));
    }

    std::vector<InprocServer32Candidate> candidates;
    std::set<std::string> seen;

    for (std::size_t i = 0; i < rows.size(); ++i) {
        const ProcmonRow& missing = rows[i];
        const InprocServer32PathInfo& missReg = regs[i];
        if (!isHkcuMissEvent(missing, missReg)) continue;

        const ProcmonRow* fallback = nullptr;
        std::size_t fallbackIndex = 0;
        const std::size_t end = opts.maxGap == 0
            ? rows.size()
            : std::min(rows.size(), i + opts.maxGap + 1);

        for (std::size_t j = i + 1; j < end; ++j) {
            const ProcmonRow& row = rows[j];
            if (!sameProcess(missing, row)) continue;
            if (!isFallbackOpenEvent(row, regs[j], missReg)) continue;

            fallback = &row;
            fallbackIndex = j;
            break;
        }
        if (!fallback) continue;

        std::string dllPath = extractDataFromDetail(fallback->detail);
        if (dllPath.empty()) {
            for (std::size_t k = fallbackIndex; k < end; ++k) {
                const ProcmonRow& row = rows[k];
                if (!sameProcess(missing, row)) continue;
                if (!isDllQueryEvent(row, regs[k], missReg)) continue;

                dllPath = extractDataFromDetail(row.detail);
                if (!dllPath.empty()) break;
            }
        }

        if (opts.requirePayload && dllPath.empty()) continue;

        InprocServer32Candidate candidate{
            missing.process,
            missing.pid,
            missing.path,
            dllPath
        };

        if (!opts.dedupe || seen.insert(candidateDedupeKey(candidate)).second) {
            candidates.push_back(std::move(candidate));
        }
    }

    return candidates;
}

// InprocServer32 Technique
// This class is used to analyze the InprocServer32 technique.
// It will return a TechniqueResult object.
// The TechniqueResult object will contain the number of rows analyzed, the number of candidates found, the CSV headers, and the CSV rows.
// The CSV headers will be "Process Name", "PID", "HKCU Missing Path", and "DLL Path".
// The CSV rows will be the candidates found.
// The notes will be "Rows with an empty DLL Path had a successful fallback key open, but no successful default-value RegQueryValue was captured."
// The function will return the TechniqueResult object.
class InprocServer32Technique : public ITechnique {
public:
    std::string name() const override { return "inproc-server32"; }

    TechniqueResult analyze(const std::vector<ProcmonRow>& rows,
                            const TechniqueOptions& opts) const override {
        const auto candidates = findInprocServer32Candidates(rows, opts);

        TechniqueResult result;
        result.rowsAnalyzed = rows.size();
        result.candidatesFound = candidates.size();
        result.csvHeaders = {"Process Name", "PID", "HKCU Missing Path", "DLL Path"};
        result.csvRows.reserve(candidates.size());
        for (const auto& c : candidates) {
            result.csvRows.push_back({c.process, c.pid, c.hkcuPath, c.dllPath});
        }
        if (!opts.requirePayload) {
            result.notes =
                "Rows with an empty DLL Path had a successful fallback key open, "
                "but no successful default-value RegQueryValue was captured.";
        }
        return result;
    }
};
