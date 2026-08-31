#pragma once

// Target DLL to proxy (used by generator + runtime forwarding)
inline constexpr const char* ORIGINAL_DLL_PATH = "C:\\Windows\\System32\\atlthunk.dll";

// COM hijack target (HKCU InprocServer32)
inline constexpr const char* CLSID_GUID = "{1234567890}";

// Output proxy base name (must match the DLL you are replacing)
inline constexpr const char* PROXY_DLL_NAME = "atlthunk.dll";
