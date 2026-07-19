#pragma once

#include <string>

// A single reportable finding for the InprocServer32 technique. One struct
// covers all three finding types (see correlator.hpp) so they can share one
// CSV shape:
//   - "HKCU Missing (Hijack Opportunity)"  - classic shadow opportunity
//   - "HKCU Present (Active Shadow)"       - a per-user override already exists
//   - "Empty Default (Repeated Activation)" - COM keeps retrying a blank entry
struct InprocServer32Finding {
    std::string findingType;

    std::string process;
    std::string pid;

    std::string displayPath;   // the raw registry path this finding centers on
    std::string sourceHive;    // hive the trigger event was seen in
    std::string targetHive;    // hive the DLL path was ultimately resolved from (if any)

    std::string dllPath;              // resolved DLL path, if any
    std::string dllLocation;          // writability classification
    std::string dllExistsOnDisk;      // Exists / Missing / Unknown
    std::string createdDuringTrace;   // Yes / No / N/A
    std::string unqualifiedPath;      // Yes (search-order risk) / No / N/A
    std::string signatureStatus;      // Signed / Unsigned / Not Checked / ...
    std::string trustedProcess;       // Yes / No (heuristic only)

    std::string repeatedAttempts;     // count, only for Empty Default findings
    std::string crossReference;       // e.g. a confirmed machine-wide registration found elsewhere in the trace

    std::string severity;             // High / Medium / Low (heuristic triage aid)
    std::string notes;
};
