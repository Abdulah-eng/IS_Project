#pragma once

// Target DLL to proxy (used by generator + runtime forwarding)
inline constexpr const char* ORIGINAL_DLL_PATH = "C:\\Windows\\System32\\ClipboardServer.dll";

// COM hijack target (HKCU InprocServer32)
inline constexpr const char* CLSID_GUID = "{B3FE7F3F-B175-4159-A2DC-0F7F6606A878}";

// Output proxy base name (must match the DLL you are replacing)
inline constexpr const char* PROXY_DLL_NAME = "ClipboardServer.dll";
