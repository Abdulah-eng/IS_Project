"""Proxy DLL source generation from a target PE export table."""

from proxy.exports import read_named_exports
from proxy.writer import write_proxy_sources

__all__ = ["read_named_exports", "write_proxy_sources"]
