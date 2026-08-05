# Reconnaissance User Manual

## 1. Purpose

`reconnaissance` analyzes Windows Process Monitor (Procmon) CSV logs collected during system startup or boot. It focuses on COM registration lookups and identifies registry paths that may be relevant to COM hijacking investigations.

The tool is an indicator generator, not an exploit tool and not a final vulnerability verdict. A result means that a Procmon event matched a detection rule and should be reviewed in context.

## 2. Requirements

- Windows, because the project uses Windows registry and filesystem APIs.
- A C++17 compiler such as MinGW `g++`.
- Procmon CSV logs exported with the normal seven-column format:

```text
Time of Day, Process Name, PID, Operation, Path, Result, Detail
```

The parser expects the first line to be the header and expects quoted CSV fields when a field contains commas.

## 3. Directory layout

```text
reconnaissance/
├── com_hijack_detector.exe       Main analyzer binary, if already built
├── src/                           C++ source code
│   ├── core/                      CSV parsing and detector orchestration
│   ├── detectors/                 Detection rules
│   ├── utils/                     Registry, path, and string helpers
│   └── LogUtilities/              Optional investigation utilities
├── include/                       Shared event and detector interfaces
├── data/                          Sample logs and previously generated results
│   └── VM_Bootlog/                Additional startup Procmon logs
└── candidate.csv                  Example/current analyzer output
```

The CSV files in `src/LogUtilities/` and `data/VM_Bootlog/` are input logs or investigation data. The files named `candidate.csv`, `local_server_candidate.csv`, and `writable_directories_candidate.csv` are result files, not raw Procmon input.

## 4. Build the main analyzer

Open a Developer PowerShell or MinGW shell and run from the `reconnaissance` directory:

```powershell
g++ -std=c++17 -Iinclude -Isrc/core -Isrc/detectors -Isrc/utils `
  src/main.cpp src/core/LogParser.cpp src/core/DetectorEngine.cpp `
  src/detectors/InprocServerDetector.cpp src/detectors/WritablePathDetector.cpp `
  src/detectors/LocalServerDetector.cpp src/detectors/hkcrDetector.cpp `
  src/utils/StringUtils.cpp src/utils/registryUtils.cpp src/utils/PathUtils.cpp `
  -ladvapi32 -o com_hijack_detector.exe
```

The command must be run from the project directory or the source paths must be adjusted accordingly. `-ladvapi32` links the Windows security/registry support used by the utility code.

## 5. Run the analyzer

Basic usage:

```powershell
.\com_hijack_detector.exe <procmon_csv> [output_csv]
```

Example using the included startup log:

```powershell
.\com_hijack_detector.exe .\data\Logfile.CSV .\data\candidate.csv
```

If the output argument is omitted, the program writes `candidate.csv` in the current working directory. Prefer an explicit output path so an earlier result is not overwritten.

Typical console output is:

```text
[*] Parsing log file: ...
[*] Filtered N Registry events.
[*] Analyzing events for hijackable paths...
[*] Total hijackable paths detected: M
[*] Results written to: ...
```

For large logs, progress is printed every 100,000 events.

## 6. What the current build detects

The `DetectorEngine` currently registers only `InprocServerDetector`. It examines paths containing `InprocServer32` under the per-user COM registry area (`HKCU`) and reports:

| Rule | Meaning |
|---|---|
| `Creation or Modification` | A process creates or writes an HKCU `InprocServer32` key. |
| `Successful Execution Query` | A process successfully queries or opens an HKCU `InprocServer32` key. |
| `Hijackable Candidate Path (NAME NOT FOUND)` | A process looks for an HKCU `InprocServer32` key and it is missing; the corresponding per-user registration may be worth investigating against the machine-wide fallback. |

The detector normalizes registry paths and extracts CLSIDs, but the CLSID is not currently written as a separate output column. It remains visible inside the `Path` field.

## 7. Output format

The analyzer writes a CSV with these columns:

```text
RuleName,Process,PID,Path,Operation,Result,Detail,Description
```

Each result includes:

- `RuleName`: detector rule that matched.
- `Process` and `PID`: process that generated the Procmon event.
- `Path`: registry path involved in the event.
- `Operation`: for example `RegOpenKey`, `RegQueryValue`, or `RegSetValue`.
- `Result`: for example `SUCCESS` or `NAME NOT FOUND`.
- `Detail`: Procmon’s operation-specific details.

When reviewing results, group or deduplicate repeated events by CLSID, registry path, process, and operation. Startup logs commonly contain repeated queries.

## 8. Optional detector variants

The source contains additional detectors, but they are disabled by default in `src/core/DetectorEngine.cpp`.

To enable one, uncomment its registration line, rebuild, and run the analyzer again:

```cpp
RegisterDetector(std::make_unique<WritablePathDetector>());
RegisterDetector(std::make_unique<LocalServerDetector>());
```

Their intended checks are:

- `WritablePathDetector`: server DLL/EXE paths whose directory is writable by the current user.
- `LocalServerDetector`: HKCU `LocalServer32` activity, unquoted executable paths with spaces, and relative executable paths.

The sample result files under `data/` appear to have been generated from different detector configurations. Do not treat them as proof of what the currently compiled executable will produce.

## 9. Investigating a candidate

For each interesting result:

1. Extract the CLSID from the `Path` field.
2. Check whether the event is a missing HKCU lookup, a successful HKCU lookup, or a write/creation event.
3. Compare the same CLSID with successful `HKLM` or `HKCR` `RegQueryValue` events in the boot log.
4. Inspect the `Detail` field for the resolved DLL or executable path.
5. Verify the registry state and file permissions on the test machine before drawing a conclusion.

The optional utilities in `src/LogUtilities/` support this workflow:

```powershell
COM_Resolver.exe <registry_key_or_clsid> <procmon_csv>
Batch_COM_Resolver.exe <candidate_csv> <procmon_csv> <output_csv>
ClsidExtractor.exe <procmon_csv> <CLSID>
```

Build these utilities separately using the compile comments at the top of their source files. They are not built by the main `build.txt` command.

## 10. Procmon collection guidance

To generate compatible startup data:

1. Start Procmon with administrative permissions.
2. Clear existing events.
3. Capture the startup or logon sequence of interest.
4. Export the events as CSV using Procmon’s standard CSV export.
5. Preserve the original log; write analyzer results to a separate file.

The analyzer parses all rows with at least seven columns and passes the parsed events to the registered detectors. The input may contain file-system events; detectors simply ignore events that do not match their registry/path rules.

## 11. Troubleshooting

**`Failed to open log file`** — Check the path, quoting, and current directory. Use an absolute path if necessary.

**Zero parsed events** — Confirm that the file is a Procmon CSV, has the expected header, and is not an exported report with a different column layout.

**No detections** — This can be a valid result. Confirm that the log contains HKCU COM lookups and that the active detector is the one intended for the analysis.

**Output cannot be opened** — Check that the destination directory exists and that the CSV is not locked by another application.

**Unexpected duplicates** — Procmon records multiple registry operations for the same CLSID. Deduplicate during review rather than assuming each row represents a separate finding.

## 12. Interpretation and safety

A candidate is evidence for further analysis, not automatic confirmation of a vulnerable or hijackable configuration. Validate the effective registry precedence, the actual server path, user write permissions, architecture/WOW6432Node behavior, and whether the relevant process executes during the intended startup scenario. Use isolated test systems and obtain authorization before modifying registry keys or binaries.
