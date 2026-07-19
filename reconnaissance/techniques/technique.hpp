#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "../helpers/procmon.hpp"

struct TechniqueOptions {
    // --max-gap for InprocServer32
    std::size_t maxGap = 5000;
    // check RegQueryValue for payload for InprocServer32
    bool requirePayload = false;
    // deduplicate candidates for InprocServer32
    bool dedupe = true;

    // --check-signatures: attempt a live Authenticode check (Windows only,
    // requires the DLL path to still be reachable from this machine).
    bool checkSignatures = false;
    // --min-repeat N: how many successful-but-empty default-value reads by
    // the same process/CLSID count as "repeatedly attempts activation".
    std::size_t minRepeat = 3;
    // --no-active-shadow / --no-empty-default: allow narrowing the run to
    // just the original miss+fallback opportunity detection if desired.
    bool includeActiveShadow = true;
    bool includeEmptyDefault = true;
};

struct TechniqueResult {
    std::vector<std::string> csvHeaders;
    std::vector<std::vector<std::string>> csvRows;
    std::size_t rowsAnalyzed = 0;
    std::size_t candidatesFound = 0;
    std::string notes; // Optional stderr note after run.
};

class ITechnique {
public:
    virtual ~ITechnique() = default;
    virtual std::string name() const = 0;
    virtual TechniqueResult analyze(const std::vector<ProcmonRow>& rows,
                                    const TechniqueOptions& opts) const = 0;
};
