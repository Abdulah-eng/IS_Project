#pragma once

#include <algorithm>
#include <initializer_list>
#include <set>
#include <string>
#include <vector>

#include "../../helpers/file_evidence.hpp"
#include "../../helpers/procmon.hpp"
#include "../../helpers/registry_path.hpp"
#include "../../helpers/string_utils.hpp"
#include "../../helpers/trusted_process.hpp"
#include "../technique.hpp"
#include "candidate.hpp"
#include "empty_default.hpp"
#include "enrichment.hpp"
#include "path_info.hpp"
#include "severity.hpp"

// ---------------------------------------------------------------------------
// Row-level predicates
// ---------------------------------------------------------------------------

// HKCU Missing Event: a process asked for the exact InprocServer32 key in
// HKCU and it was not there. This is the classic "opportunity" -- nothing
// is registered per-user yet, but COM checks HKCU first, so anyone who can
// write that key (no admin rights required) controls activation for this
// user from then on.

// input: a ProcmonRow and an InprocServer32PathInfo
// output: true if the row is a HKCU Missing Event, false otherwise
inline bool isHkcuMissEvent(const ProcmonRow& row, const InprocServer32PathInfo& reg) {
    return iequals(row.operation, "RegOpenKey") &&
           iequals(row.result, "NAME NOT FOUND") &&
           reg.hive == Hive::HKCU &&
           reg.exactInprocServer32Key;
}

// HKCU Present Event: a process asked for the exact InprocServer32 key in
// HKCU and it *was* there. Since HKCU wins over HKLM/HKCR, this is an
// active per-user override -- either a legitimate customization or an
// already-planted hijack -- and is worth flagging either way.

// input: a ProcmonRow and an InprocServer32PathInfo
// output: true if the row is a HKCU Present Event, false otherwise
inline bool isHkcuPresentEvent(const ProcmonRow& row, const InprocServer32PathInfo& reg) {
    return iequals(row.operation, "RegOpenKey") &&
           iequals(row.result, "SUCCESS") &&
           reg.hive == Hive::HKCU &&
           reg.exactInprocServer32Key;
}

// Open Event: the exact InprocServer32 key opened successfully in one of
// the given hives (used both for the HKLM/HKCR fallback after a miss, and
// to double check a matching HKCU entry).

// input: a ProcmonRow, an InprocServer32PathInfo, and a list of allowed hives
// output: true if the row is a Open Success Event, false otherwise
inline bool isOpenSuccessEvent(const ProcmonRow& row,
                               const InprocServer32PathInfo& rowReg,
                               const InprocServer32PathInfo& targetReg,
                               std::initializer_list<Hive> allowedHives) {
    if (!iequals(row.operation, "RegOpenKey") || !iequals(row.result, "SUCCESS")) return false;
    if (!hiveMatches(rowReg.hive, allowedHives)) return false;
    if (!rowReg.exactInprocServer32Key) return false;
    return rowReg.keyIdentity == targetReg.keyIdentity;
}

// DLL Query Event: a successful read of the InprocServer32 default value
// (the actual DLL path) in one of the given hives, for the same CLSID.
inline bool isDllQueryEvent(const ProcmonRow& row,
                            const InprocServer32PathInfo& rowReg,
                            const InprocServer32PathInfo& targetReg,
                            std::initializer_list<Hive> allowedHives) {
    const std::string opUpper = upperAscii(trim(row.operation));
    if (opUpper != "REGQUERYVALUE" && opUpper != "REGQUERYVALUEEX") return false;
    if (!iequals(row.result, "SUCCESS")) return false;
    if (!hiveMatches(rowReg.hive, allowedHives)) return false;
    if (!rowReg.containsInprocServer32) return false;
    if (rowReg.keyIdentity != targetReg.keyIdentity) return false;
    return isDefaultValueTail(rowReg.tailAfterKeyUpper);
}

// ---------------------------------------------------------------------------
// Shared lookup: try to resolve the DLL path for a CLSID key, starting from
// the row that proved the key is reachable (a RegOpenKey success), scanning
// forward for the RegQueryValue default-value read.
// ---------------------------------------------------------------------------
inline std::string resolveDllPath(const std::vector<ProcmonRow>& rows,
                                   const std::vector<InprocServer32PathInfo>& regs,
                                   std::size_t fromIndexInclusive,
                                   std::size_t toIndexExclusive,
                                   const ProcmonRow* sameProcessAs,
                                   const InprocServer32PathInfo& targetReg,
                                   std::initializer_list<Hive> allowedHives) {
    for (std::size_t k = fromIndexInclusive; k < toIndexExclusive; ++k) {
        const ProcmonRow& row = rows[k];
        if (sameProcessAs && !sameProcess(*sameProcessAs, row)) continue;
        if (!isDllQueryEvent(row, regs[k], targetReg, allowedHives)) continue;
        std::string dllPath = extractDataFromDetail(row.detail);
        if (!dllPath.empty()) return dllPath;
    }
    return {};
}

// Best-effort cross reference: does *any* process in this same trace prove
// the CLSID is also registered machine-wide (HKLM/HKCR)? Because COM stops
// looking as soon as HKCU resolves, a trace where the override is already
// active will often never show the HKLM/HKCR lookup at all -- so failing to
// find one here does not mean no machine-wide registration exists, only
// that this trace does not independently confirm it.
inline bool findMachineWideRegistration(const std::vector<ProcmonRow>& rows,
                                        const std::vector<InprocServer32PathInfo>& regs,
                                        const InprocServer32PathInfo& targetReg,
                                        std::string& outHive,
                                        std::string& outDllPath) {
    for (std::size_t j = 0; j < rows.size(); ++j) {
        if (!isOpenSuccessEvent(rows[j], regs[j], targetReg, {Hive::HKLM, Hive::HKCR})) continue;

        outHive = regs[j].hiveName;
        const std::size_t end = std::min(rows.size(), j + 2000);
        outDllPath = resolveDllPath(rows, regs, j, end, nullptr, targetReg, {Hive::HKLM, Hive::HKCR});
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Finding assembly
// ---------------------------------------------------------------------------

inline std::string findingDedupeKey(const InprocServer32Finding& f) {
    return f.findingType + "|" + upperAscii(f.process) + "|" + trim(f.pid) + "|" +
           upperAscii(normalizeRegistryPath(f.displayPath)) + "|" + upperAscii(f.dllPath);
}

inline InprocServer32Finding buildFinding(const std::string& findingType,
                                          const ProcmonRow& sourceRow,
                                          const std::string& sourceHive,
                                          const std::string& targetHive,
                                          const std::string& dllPath,
                                          const FileEvidenceIndex& evidenceIndex,
                                          const TechniqueOptions& opts) {
    InprocServer32Finding f;
    f.findingType = findingType;
    f.process = sourceRow.process;
    f.pid = sourceRow.pid;
    f.displayPath = sourceRow.path;
    f.sourceHive = sourceHive;
    f.targetHive = targetHive;
    f.dllPath = dllPath;

    const DllEnrichment enrich = enrichDllPath(dllPath, evidenceIndex, opts.checkSignatures);
    f.dllLocation = enrich.locationCategory;
    f.dllExistsOnDisk = enrich.existsOnDisk;
    f.createdDuringTrace = enrich.createdDuringTrace;
    f.unqualifiedPath = enrich.unqualifiedPath;
    f.signatureStatus = enrich.signatureStatus;
    f.trustedProcess = isLikelyTrustedProcessName(sourceRow.process) ? "Yes (heuristic)" : "No";

    f.severity = scoreSeverity(f.findingType, f.dllExistsOnDisk, f.dllLocation,
                               f.unqualifiedPath, f.createdDuringTrace);
    return f;
}

inline std::vector<InprocServer32Finding> findInprocServer32Findings(
    const std::vector<ProcmonRow>& rows,
    const TechniqueOptions& opts) {
    std::vector<InprocServer32PathInfo> regs;
    regs.reserve(rows.size());
    for (const auto& row : rows) {
        regs.push_back(analyzeInprocServer32Path(row.path));
    }

    const FileEvidenceIndex evidenceIndex = buildFileEvidenceIndex(rows);

    std::vector<InprocServer32Finding> findings;
    std::set<std::string> seen;
    auto addIfNew = [&](InprocServer32Finding&& f) {
        if (!opts.dedupe || seen.insert(findingDedupeKey(f)).second) {
            findings.push_back(std::move(f));
        }
    };

    // --- 1. HKCU Missing (Hijack Opportunity) ------------------------------
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const ProcmonRow& missing = rows[i];
        const InprocServer32PathInfo& missReg = regs[i];
        if (!isHkcuMissEvent(missing, missReg)) continue;

        const std::size_t end = opts.maxGap == 0 ? rows.size()
                                                  : std::min(rows.size(), i + opts.maxGap + 1);

        std::size_t fallbackIndex = 0;
        bool foundFallback = false;
        std::string targetHive;
        for (std::size_t j = i + 1; j < end; ++j) {
            if (!sameProcess(missing, rows[j])) continue;
            if (!isOpenSuccessEvent(rows[j], regs[j], missReg, {Hive::HKLM, Hive::HKCR})) continue;
            fallbackIndex = j;
            foundFallback = true;
            targetHive = regs[j].hiveName;
            break;
        }
        if (!foundFallback) continue;

        std::string dllPath = extractDataFromDetail(rows[fallbackIndex].detail);
        if (dllPath.empty()) {
            dllPath = resolveDllPath(rows, regs, fallbackIndex, end, &missing, missReg,
                                      {Hive::HKLM, Hive::HKCR});
        }
        if (opts.requirePayload && dllPath.empty()) continue;

        InprocServer32Finding f = buildFinding("HKCU Missing (Hijack Opportunity)", missing,
                                                "HKCU (missing)", targetHive, dllPath,
                                                evidenceIndex, opts);
        f.notes = "No per-user registration existed; the process fell back to a "
                  "machine-wide entry. Writing this exact key under HKCU redirects "
                  "activation for this user without needing admin rights.";
        addIfNew(std::move(f));
    }

    // --- 2. HKCU Present (Active Shadow) ------------------------------------
    if (opts.includeActiveShadow) {
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const ProcmonRow& present = rows[i];
            const InprocServer32PathInfo& reg = regs[i];
            if (!isHkcuPresentEvent(present, reg)) continue;

            const std::size_t end = opts.maxGap == 0 ? rows.size()
                                                      : std::min(rows.size(), i + opts.maxGap + 1);

            std::string dllPath = resolveDllPath(rows, regs, i, end, &present, reg, {Hive::HKCU});

            std::string crossHive, crossDll;
            std::string crossRef;
            if (findMachineWideRegistration(rows, regs, reg, crossHive, crossDll)) {
                crossRef = "Confirmed: also registered under " + crossHive +
                           (crossDll.empty() ? " (DLL not captured in this trace)"
                                              : (" -> " + crossDll)) +
                           ". The HKCU entry is shadowing it.";
            } else {
                crossRef = "No machine-wide (HKLM/HKCR) registration observed in this trace "
                           "for the same CLSID -- COM stops looking once HKCU resolves, so "
                           "this does not rule one out. Confirm manually if needed.";
            }

            InprocServer32Finding f = buildFinding("HKCU Present (Active Shadow)", present,
                                                    "HKCU (present)", crossHive, dllPath,
                                                    evidenceIndex, opts);
            f.crossReference = crossRef;
            f.notes = "A per-user InprocServer32 registration already exists and will be "
                      "used in preference to any machine-wide one for this user.";
            addIfNew(std::move(f));
        }
    }

    // --- 3. Empty Default (Repeated Activation) -----------------------------
    if (opts.includeEmptyDefault) {
        for (const auto& ed : findEmptyDefaultActivity(rows, opts.minRepeat)) {
            InprocServer32Finding f;
            f.findingType = "Empty Default (Repeated Activation)";
            f.process = ed.process;
            f.pid = ed.pid;
            f.displayPath = ed.displayPath;
            f.sourceHive = ed.hive;
            f.targetHive.clear();
            f.dllPath.clear();

            const DllEnrichment enrich = enrichDllPath("", evidenceIndex, opts.checkSignatures);
            f.dllLocation = enrich.locationCategory;
            f.dllExistsOnDisk = enrich.existsOnDisk;
            f.createdDuringTrace = enrich.createdDuringTrace;
            f.unqualifiedPath = enrich.unqualifiedPath;
            f.signatureStatus = enrich.signatureStatus;
            f.trustedProcess = isLikelyTrustedProcessName(ed.process) ? "Yes (heuristic)" : "No";
            f.repeatedAttempts = std::to_string(ed.attemptCount);
            f.severity = scoreSeverity(f.findingType, f.dllExistsOnDisk, f.dllLocation,
                                       f.unqualifiedPath, f.createdDuringTrace);
            f.notes = "The default value was read successfully " + f.repeatedAttempts +
                      " time(s) in this trace but carried no DLL path. Writing a payload "
                      "path into this exact value in the " + ed.hive +
                      " hive will be picked up on every subsequent activation attempt.";
            addIfNew(std::move(f));
        }
    }

    return findings;
}

// ---------------------------------------------------------------------------
// Technique wrapper
// ---------------------------------------------------------------------------
class InprocServer32Technique : public ITechnique {
public:
    std::string name() const override { return "inproc-server32"; }

    TechniqueResult analyze(const std::vector<ProcmonRow>& rows,
                            const TechniqueOptions& opts) const override {
        const auto findings = findInprocServer32Findings(rows, opts);

        TechniqueResult result;
        result.rowsAnalyzed = rows.size();
        result.candidatesFound = findings.size();
        result.csvHeaders = {
            "Finding Type", "Process Name", "PID",
            "Registry Path", "Source Hive", "Target Hive",
            "DLL Path", "DLL Location (Writability)", "DLL Exists On Disk",
            "Created During Trace", "Unqualified Path (Search-Order Risk)",
            "Signature Status", "Trusted Process (Heuristic)",
            "Repeated Empty-Default Attempts", "Cross-Reference",
            "Severity", "Notes"
        };
        result.csvRows.reserve(findings.size());
        for (const auto& f : findings) {
            result.csvRows.push_back({
                f.findingType, f.process, f.pid,
                f.displayPath, f.sourceHive, f.targetHive,
                f.dllPath, f.dllLocation, f.dllExistsOnDisk,
                f.createdDuringTrace, f.unqualifiedPath,
                f.signatureStatus, f.trustedProcess,
                f.repeatedAttempts, f.crossReference,
                f.severity, f.notes
            });
        }

        result.notes =
            "Severity is a heuristic triage aid, not a verdict -- confirm writability with "
            "icacls and signature status with sigcheck/Get-AuthenticodeSignature before "
            "acting on any finding. \"DLL Exists On Disk\" and writability signals reflect "
            "only what this specific trace observed; \"Unknown\" means the trace never "
            "touched that path, not that it is safe.";
        return result;
    }
};
