# COM Hijack Candidate Finder — InprocServer32 technique

Parses a Procmon CSV export and flags registry/file patterns worth reviewing
as potential COM-hijacking targets. It only reads the log you give it (and,
optionally, DLL files still reachable at their recorded path for signature
checks) — it does not modify the registry or drop any files itself.

## What it detects (mapped to the six review criteria)

1. **HKCU shadowing an HKLM/HKCR CLSID** — two sub-cases, both reported:
   - `HKCU Missing (Hijack Opportunity)`: a `RegOpenKey` on the exact
     `...\InprocServer32` key under HKCU returned `NAME NOT FOUND`, and the
     same process then fell back to a matching `HKLM`/`HKCR` key. COM checks
     HKCU first, so writing that key under HKCU (no admin rights needed)
     redirects activation for that user from then on.
   - `HKCU Present (Active Shadow)`: the HKCU key already opened
     successfully — a per-user override is already active. The tool also
     searches the rest of the trace for a matching HKLM/HKCR registration to
     cross-reference, but notes plainly when it can't find one (COM stops
     looking once HKCU resolves, so a trace often just never shows the
     machine-wide lookup at all — absence here isn't proof of absence).

2. **DLL paths under `%APPDATA%`, `%LOCALAPPDATA%`, `%TEMP%`, Downloads,
   Desktop, or another user-writable directory** — every resolved DLL path
   is classified by `helpers/path_classify.hpp` into `User-Writable`,
   `Possibly Writable` (e.g. `ProgramData`, `Windows\Temp` — writable on many
   default installs but ACL-dependent), `Protected`, or `Unknown`. This is a
   path-pattern heuristic, not a live ACL check.

3. **Referenced DLLs that don't exist but whose parent directory is
   writable** — `helpers/file_evidence.hpp` mines the *trace itself* for
   direct evidence: a `CreateFile` on that exact path elsewhere in the log
   that failed with `NAME NOT FOUND`/`PATH NOT FOUND` marks it `Missing`;
   combined with a `User-Writable` location this is the strongest finding
   category (`Severity: High`).

4. **Existing DLLs writable by standard users** — same evidence index also
   picks up an observed successful write-intent `CreateFile`, `WriteFile`,
   or `SetEndOfFile`/etc. on that exact path (by any process in the trace) as
   direct proof of writability, which is stronger than the path heuristic
   and overrides it when present.

5. **Unsigned or recently created DLLs loaded by trusted processes** —
   - "Recently created": an `OpenResult: Created`/`Overwritten` on that path
     anywhere in the trace (i.e., the file was brand new *during this
     capture*) sets `Created During Trace: Yes`.
   - "Unsigned": a Procmon export carries no Authenticode data, so this is
     opt-in and Windows-only. Pass `--check-signatures` (built with
     `-lwintrust -lcrypt32`) to have the tool call `WinVerifyTrust` directly
     on each resolved DLL path, if it's still reachable from the analysis
     machine. Otherwise the column says "Not Checked" — verify manually with
     `sigcheck` or `Get-AuthenticodeSignature` rather than assuming.
   - "Trusted process": `helpers/trusted_process.hpp` flags common OS/Office
     process names. This is a name-based allowlist only (easily spoofed) —
     use it to prioritize review, not as proof of legitimacy.

6. **Empty default values with repeated activation attempts** —
   `techniques/inproc_server32/empty_default.hpp` scans the whole trace
   independently of the miss/fallback correlation above, counting
   successful-but-empty `(Default)` reads per process+CLSID. Hitting
   `--min-repeat` (default 3) reports it as `Empty Default (Repeated
   Activation)`: a single write to that value turns every one of those
   retries into a load of the attacker's DLL.

## Output

One unified CSV across all three finding types (see `main.cpp` /
`correlator.hpp` for the exact header list): finding type, process/PID, the
registry path involved, resolved DLL path, writability, on-disk existence,
"created during trace", unqualified-path (DLL search-order) risk, signature
status, a trusted-process heuristic flag, repeated-attempt count, a
cross-reference note, and a `Severity` column.

`Severity` (`techniques/inproc_server32/severity.hpp`) is a small, readable
point score meant purely to help you triage a long list first — it is not a
verdict. Always confirm writability with `icacls` and signing with
`sigcheck`/`Get-AuthenticodeSignature` before acting on any finding.

## Layout

```
helpers/
  csv.hpp              generic CSV read/escape
  procmon.hpp           Procmon CSV -> ProcmonRow, Data:/empty-value extraction
  registry_path.hpp     hive + Classes-prefix + Wow6432Node parsing
  string_utils.hpp      trim/case helpers
  path_classify.hpp     NEW - writable-location heuristic, unqualified-path check
  file_evidence.hpp     NEW - mines the trace for existence/writability evidence
  signature_check.hpp   NEW - optional live Authenticode check (Windows only)
  trusted_process.hpp   NEW - process-name allowlist heuristic
techniques/
  technique.hpp                        ITechnique interface + shared options
  inproc_server32/
    path_info.hpp        locate the InprocServer32 key segment
    candidate.hpp         unified Finding struct (all 3 finding types)
    enrichment.hpp        NEW - combine path/evidence/signature into one result
    empty_default.hpp     NEW - repeated empty-default detection
    severity.hpp          NEW - triage score
    correlator.hpp         main detection logic (rewritten)
main.cpp                CLI
```

Adding a second technique (e.g. `LocalServer32`, `TreatAs`, ProgID
redirection) later just means dropping a new folder under `techniques/`
implementing `ITechnique`, and registering it in `makeTechnique()` in
`main.cpp` — the helpers above (`path_classify`, `file_evidence`,
`signature_check`, `trusted_process`) are technique-agnostic and reusable.
