from __future__ import annotations

import sys

from proxy.exports import read_named_exports
from proxy.writer import write_proxy_sources


def main(argv: list[str] | None = None) -> int:
    args = argv if argv is not None else sys.argv[1:]
    if len(args) != 2:
        print(r"Usage: python generate_proxy.py C:\Windows\System32\oleaut32.dll oleaut32")
        return 1

    dll_path, dll_name = args
    try:
        real_dll_path, exports = read_named_exports(dll_path)
        write_proxy_sources(dll_name, real_dll_path, exports)
    except (FileNotFoundError, ValueError) as error:
        print(f"[-] {error}")
        return 1

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
