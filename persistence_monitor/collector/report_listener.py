#!/usr/bin/env python3
"""Minimal TCP listener that prints one JSON report per connection (optional helper)."""

import argparse
import socket


def main() -> None:
    parser = argparse.ArgumentParser(description="Receive persistence monitor JSON reports")
    parser.add_argument("--host", default="0.0.0.0", help="Bind address")
    parser.add_argument("--port", type=int, default=9000, help="TCP port")
    args = parser.parse_args()

    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as srv:
        srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        srv.bind((args.host, args.port))
        srv.listen(5)
        print(f"Listening on {args.host}:{args.port} ...")
        while True:
            conn, addr = srv.accept()
            with conn:
                data = b""
                while True:
                    chunk = conn.recv(4096)
                    if not chunk:
                        break
                    data += chunk
                if data:
                    print(f"[{addr[0]}:{addr[1]}] {data.decode('utf-8', errors='replace')}")


if __name__ == "__main__":
    main()