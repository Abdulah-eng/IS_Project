from __future__ import annotations

import csv
import io
import re
from dataclasses import dataclass
from pathlib import Path

GUID_PATTERN = re.compile(
    r"\{[0-9A-Fa-f]{8}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{12}\}"
)


@dataclass(frozen=True)
class Candidate:
    dll_path: str
    guid: str
    process_name: str = ""
    pid: str = ""
    hkcu_path: str = ""


def _normalize_guid(raw: str) -> str:
    match = GUID_PATTERN.search(raw.strip())
    if not match:
        raise ValueError(f"No GUID found in: {raw!r}")
    return match.group(0).upper()


def _dll_basename(dll_path: str) -> str:
    name = Path(dll_path.strip().strip('"')).name
    if not name.lower().endswith(".dll"):
        raise ValueError(f"Expected a .dll path, got: {dll_path!r}")
    return name


def _parse_row(fields: list[str]) -> Candidate | None:
    fields = [field.strip() for field in fields]
    if not fields or all(not field for field in fields):
        return None

    header = {field.lower().replace(" ", "_") for field in fields}
    if header & {"process_name", "dll_path", "guid", "hkcu_missing_path"}:
        return None

    if len(fields) >= 4:
        process_name, pid, hkcu_path, dll_path = fields[:4]
        return Candidate(
            process_name=process_name,
            pid=pid,
            hkcu_path=hkcu_path,
            dll_path=dll_path,
            guid=_normalize_guid(hkcu_path),
        )

    if len(fields) == 2:
        dll_path, guid_field = fields
        return Candidate(
            dll_path=dll_path,
            guid=_normalize_guid(guid_field),
        )

    if len(fields) == 1:
        combined = fields[0]
        guid = _normalize_guid(combined)
        dll_match = re.search(r"[A-Za-z]:\\[^\s\"']+\.dll", combined, re.IGNORECASE)
        if not dll_match:
            raise ValueError(
                "Single-field candidate must contain both a GUID and a full DLL path."
            )
        return Candidate(dll_path=dll_match.group(0), guid=guid)

    raise ValueError(
        "Unsupported candidate row. Use either:\n"
        '  "process","pid","HKCU\\...\\CLSID\\{GUID}\\InprocServer32","C:\\path\\to\\dll"\n'
        '  "C:\\path\\to\\dll","{GUID}"'
    )


def parse_candidates(path: Path) -> list[Candidate]:
    text = path.read_text(encoding="utf-8-sig")
    reader = csv.reader(io.StringIO(text))
    candidates: list[Candidate] = []

    for row in reader:
        if not row:
            continue
        parsed = _parse_row(row)
        if parsed is not None:
            candidates.append(parsed)

    if not candidates:
        raise ValueError(f"No candidates found in {path}")

    return candidates


def candidate_label(candidate: Candidate) -> str:
    return Path(candidate.dll_path).stem
