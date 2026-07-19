#pragma once

#include <string>
#include <unordered_set>

#include "string_utils.hpp"

// Process-name allowlist only -- Procmon's default CSV export gives us a
// name, not a verified image path or signing identity, so this is a
// heuristic triage aid (easily spoofed by an attacker who names their own
// binary "svchost.exe"). Use it to prioritize review, not as proof.
inline bool isLikelyTrustedProcessName(const std::string& processName) {
    static const std::unordered_set<std::string> knownNames = {
        "EXPLORER.EXE", "SVCHOST.EXE", "RUNDLL32.EXE", "DLLHOST.EXE",
        "TASKHOST.EXE", "TASKHOSTW.EXE", "SERVICES.EXE", "WMIPRVSE.EXE",
        "MSIEXEC.EXE", "MMC.EXE", "IEXPLORE.EXE", "MICROSOFTEDGE.EXE",
        "MICROSOFTEDGECP.EXE", "WINWORD.EXE", "EXCEL.EXE", "OUTLOOK.EXE",
        "POWERPNT.EXE", "CMD.EXE", "POWERSHELL.EXE", "PWSH.EXE",
        "CONHOST.EXE", "SEARCHINDEXER.EXE", "SEARCHPROTOCOLHOST.EXE",
        "CTFMON.EXE", "SIHOST.EXE", "SHELLEXPERIENCEHOST.EXE",
        "SYSTEMSETTINGS.EXE", "LSASS.EXE", "WININIT.EXE", "WINLOGON.EXE",
    };
    return knownNames.count(upperAscii(trim(processName))) > 0;
}
