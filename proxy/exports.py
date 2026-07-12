from __future__ import annotations

import os

import pefile


def read_named_exports(dll_path: str) -> tuple[str, list[tuple[str, int]]]:
    """Return the absolute DLL path and its named exports as (name, ordinal) pairs."""
    real_dll_path = os.path.abspath(dll_path)
    if not os.path.exists(real_dll_path):
        raise FileNotFoundError(f"DLL not found: {real_dll_path}")

    pe = pefile.PE(real_dll_path)
    if not hasattr(pe, "DIRECTORY_ENTRY_EXPORT"):
        raise ValueError("This DLL has no export table.")

    exports: list[tuple[str, int]] = []
    for exp in pe.DIRECTORY_ENTRY_EXPORT.symbols:
        if exp.name:
            name = exp.name.decode(errors="ignore")
            exports.append((name, exp.ordinal))

    if not exports:
        raise ValueError("No named exports found.")

    return real_dll_path, exports
