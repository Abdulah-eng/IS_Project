from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

from candidate import Candidate, candidate_label, parse_candidates


REPO_ROOT = Path(__file__).resolve().parent.parent
PROXY_DIR = REPO_ROOT / "proxyDLL"
DROPPER_DIR = REPO_ROOT / "dropper"
DEFAULT_CANDIDATE_FILE = REPO_ROOT / "candidate.txt"
DEFAULT_OUTPUT_DIR = REPO_ROOT / "output"


def run(
    command: list[str] | str,
    *,
    cwd: Path | None = None,
    env: dict[str, str] | None = None,
    check: bool = True,
) -> subprocess.CompletedProcess[str]:
    if isinstance(command, str):
        shell = True
        display = command
    else:
        shell = False
        display = " ".join(command)

    print(f"[*] {display}")
    result = subprocess.run(
        command,
        cwd=str(cwd) if cwd else None,
        env=env,
        shell=shell,
        text=True,
        capture_output=True,
    )
    if result.stdout:
        print(result.stdout.rstrip())
    if result.stderr:
        print(result.stderr.rstrip(), file=sys.stderr)
    if check and result.returncode != 0:
        raise RuntimeError(f"Command failed ({result.returncode}): {display}")
    return result


def find_vcvars64() -> Path:
    program_files_x86 = os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")
    vswhere = Path(program_files_x86) / "Microsoft Visual Studio/Installer/vswhere.exe"
    if vswhere.exists():
        result = subprocess.run(
            [str(vswhere), "-latest", "-products", "*", "-property", "installationPath"],
            capture_output=True,
            text=True,
            check=False,
        )
        if result.returncode == 0:
            install_root = Path(result.stdout.strip())
            vcvars = install_root / "VC/Auxiliary/Build/vcvars64.bat"
            if vcvars.exists():
                return vcvars

    for version in ("18", "2022", "2019"):
        for edition in ("Community", "Professional", "Enterprise", "BuildTools"):
            candidate = Path(r"C:\Program Files") / "Microsoft Visual Studio" / version / edition
            vcvars = candidate / "VC/Auxiliary/Build/vcvars64.bat"
            if vcvars.exists():
                return vcvars

    raise RuntimeError(
        "Could not find vcvars64.bat. Install Visual Studio with the C++ x64 tools, "
        "or run this script from the x64 Native Tools Command Prompt."
    )


def ensure_build_proxy_exe() -> Path:
    exe = PROXY_DIR / "build_proxy.exe"
    if exe.exists():
        return exe

    print("[*] build_proxy.exe not found; compiling with g++...")
    run(
        [
            "g++",
            "-std=c++17",
            "-O2",
            "-Wall",
            "-Wextra",
            "build_proxy.cpp",
            "-o",
            "build_proxy.exe",
            "-static",
            "-mconsole",
        ],
        cwd=PROXY_DIR,
    )
    if not exe.exists():
        raise RuntimeError("Failed to build build_proxy.exe")
    return exe


def build_proxy_dll(candidate: Candidate, work_dir: Path) -> Path:
    build_proxy_exe = ensure_build_proxy_exe()
    dll_base = Path(candidate.dll_path).stem
    build_dir = work_dir / "proxy"
    build_dir.mkdir(parents=True, exist_ok=True)

    vcvars64 = find_vcvars64()
    command = (
        f'"{vcvars64}" >nul && '
        f'"{build_proxy_exe}" "{candidate.dll_path}" "{build_dir}" "{dll_base}"'
    )
    run(command, cwd=PROXY_DIR)

    proxy_dll = build_dir / f"{dll_base}.dll"
    if not proxy_dll.exists():
        raise RuntimeError(f"Proxy DLL was not produced: {proxy_dll}")
    return proxy_dll.resolve()


def render_main_cpp(source: Path, target_dll_name: str, guid: str) -> str:
    text = source.read_text(encoding="utf-8")
    text, count_name = re.subn(
        r'const char\* TARGET_DLL_NAME = "[^"]*";',
        f'const char* TARGET_DLL_NAME = "{target_dll_name}";',
        text,
        count=1,
    )
    text, count_guid = re.subn(
        r'const char\* CLSID_GUID = "[^"]*";',
        f'const char* CLSID_GUID = "{guid}";',
        text,
        count=1,
    )
    if count_name != 1 or count_guid != 1:
        raise RuntimeError("Failed to patch dropper/main.cpp constants")
    return text


def build_dropper(proxy_dll: Path, candidate: Candidate, work_dir: Path) -> Path:
    dropper_build = work_dir / "dropper"
    if dropper_build.exists():
        shutil.rmtree(dropper_build)
    dropper_build.mkdir(parents=True)

    target_dll_name = Path(candidate.dll_path).name
    (dropper_build / "main.cpp").write_text(
        render_main_cpp(DROPPER_DIR / "main.cpp", target_dll_name, candidate.guid),
        encoding="utf-8",
    )
    shutil.copy2(DROPPER_DIR / "resource.h", dropper_build / "resource.h")

    proxy_path_for_rc = proxy_dll.as_posix()
    (dropper_build / "resources.rc").write_text(
        '#include "resource.h"\n\n'
        f'IDR_EMBEDDED_DLL RCDATA "{proxy_path_for_rc}"\n',
        encoding="utf-8",
    )

    run(["windres", "resources.rc", "-O", "coff", "-o", "resources.o"], cwd=dropper_build)
    run(
        [
            "g++",
            "main.cpp",
            "resources.o",
            "-o",
            "PackagedApp.exe",
            "-static-libgcc",
            "-static-libstdc++",
            "-static",
        ],
        cwd=dropper_build,
    )

    packaged_app = dropper_build / "PackagedApp.exe"
    if not packaged_app.exists():
        raise RuntimeError("PackagedApp.exe was not produced")
    return packaged_app.resolve()


def build_candidate(candidate: Candidate, output_root: Path) -> Path:
    label = candidate_label(candidate)
    work_dir = output_root / label
    work_dir.mkdir(parents=True, exist_ok=True)

    print(f"\n[+] Building candidate: {label}")
    print(f"    DLL : {candidate.dll_path}")
    print(f"    GUID: {candidate.guid}")

    proxy_dll = build_proxy_dll(candidate, work_dir)
    print(f"[+] Proxy DLL built: {proxy_dll}")

    packaged_app = build_dropper(proxy_dll, candidate, work_dir)
    final_exe = work_dir / "PackagedApp.exe"
    if packaged_app != final_exe:
        shutil.copy2(packaged_app, final_exe)

    print(f"[+] PackagedApp.exe: {final_exe}")
    return final_exe


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Build PackagedApp.exe from candidate.txt entries."
    )
    parser.add_argument(
        "candidate_file",
        nargs="?",
        default=str(DEFAULT_CANDIDATE_FILE),
        help=f"Candidate CSV file (default: {DEFAULT_CANDIDATE_FILE})",
    )
    parser.add_argument(
        "-o",
        "--output-dir",
        default=str(DEFAULT_OUTPUT_DIR),
        help=f"Output directory (default: {DEFAULT_OUTPUT_DIR})",
    )
    parser.add_argument(
        "-i",
        "--index",
        type=int,
        default=None,
        help="Build only the candidate at this 0-based index",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    candidate_file = Path(args.candidate_file).resolve()
    output_root = Path(args.output_dir).resolve()

    try:
        candidates = parse_candidates(candidate_file)
    except (OSError, ValueError) as error:
        print(f"[-] {error}", file=sys.stderr)
        return 1

    if args.index is not None:
        if args.index < 0 or args.index >= len(candidates):
            print(
                f"[-] Index {args.index} is out of range for {len(candidates)} candidate(s).",
                file=sys.stderr,
            )
            return 1
        candidates = [candidates[args.index]]

    built: list[Path] = []
    for candidate in candidates:
        try:
            built.append(build_candidate(candidate, output_root))
        except RuntimeError as error:
            print(f"[-] {error}", file=sys.stderr)
            return 1

    print("\n[+] Done.")
    for exe in built:
        print(f"    {exe}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
