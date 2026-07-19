#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "../../helpers/procmon.hpp"
#include "../../helpers/registry_path.hpp"
#include "../../helpers/string_utils.hpp"
#include "path_info.hpp"

// This file implements a second, independent detection heuristic for the same tool. Where the correlator you looked at earlier reconstructs the miss → fallback → read sequence for one process, this one ignores sequencing entirely and instead does a whole-trace frequency count. It answers a different question: which CLSIDs is COM actively, repeatedly trying to activate while their InprocServer32 default value is empty

struct EmptyDefaultFinding {
    // the process that repeatedly reads the InprocServer32 default value
    std::string process;
    // the process ID
    std::string pid;
    // first-seen, original-case registry path
    // Example: "HKLM\SOFTWARE\Classes\CLSID\{00020420-0000-0000-C000-000000000046}\InprocServer32"
    std::string displayPath;
    // the registry hive the path lives in (HKCU, HKLM, HKCR, or Other)
    std::string hive;
    // how many times the CLSID was actively, repeatedly tried to activate while its InprocServer32 default value was empty
    std::size_t attemptCount = 0;
};

//  A process doing RegQueryValue on an InprocServer32 default, getting SUCCESS, but with no data means the key exists but its default value is empty — COM found the registration but there's nothing to load. When that repeats many times, COM is stuck retrying activation of a class that has no server. A single write to that empty default turns every future retry into a load of attacker's DLL. this isn't limited to HKCU. An empty HKLM or HKCR default is an equally real target if the calling user can write there — e.g. a misconfigured ACL on a system key.

inline std::vector<EmptyDefaultFinding> findEmptyDefaultActivity(
    const std::vector<ProcmonRow>& rows,
    std::size_t minRepeat) {
    struct Agg {
        std::string process;
        std::string pid;
        std::string displayPath;
        std::string hive;
        std::size_t count = 0;
    };
    std::unordered_map<std::string, Agg> aggregates;

    for (const auto& row : rows) {
        // skip if the operation is not REGQUERYVALUE or REGQUERYVALUEEX
        // skip if the result is not SUCCESS
        const std::string opUpper = upperAscii(trim(row.operation));
        if (opUpper != "REGQUERYVALUE" && opUpper != "REGQUERYVALUEEX") continue;
        if (!iequals(row.result, "SUCCESS")) continue;

        // analyze the registry path
        // skip if the path does not contain InprocServer32
        // skip if the path does not end with InprocServer32
        const InprocServer32PathInfo reg = analyzeInprocServer32Path(row.path);
        if (!reg.containsInprocServer32) continue;
        if (!isDefaultValueTail(reg.tailAfterKeyUpper)) continue;

        // skip if the data is not empty
        const std::string data = extractDataFromDetail(row.detail);
        const bool empty = data.empty() || isEmptyValueDetail(row.detail);
        if (!empty) continue;

        // aggregate the data
        const std::string key = upperAscii(trim(row.process)) + "|" +
                                 trim(row.pid) + "|" + reg.keyIdentity;
        Agg& agg = aggregates[key];
        // if the count is 0, initialize the aggregate
        if (agg.count == 0) {
            agg.process = row.process;
            agg.pid = row.pid;
            agg.displayPath = row.path;
            agg.hive = reg.hiveName;
        }
        agg.count += 1;
    }

    // convert the aggregates to findings
    std::vector<EmptyDefaultFinding> findings;
    findings.reserve(aggregates.size());
    for (const auto& entry : aggregates) {
        // skip if the count is less than minRepeat
        const Agg& agg = entry.second;
        if (agg.count < minRepeat) continue;
        // add the aggregate to the findings
        findings.push_back({agg.process, agg.pid, agg.displayPath, agg.hive, agg.count});
    }
    return findings;
}
