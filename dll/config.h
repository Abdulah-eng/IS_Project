#pragma once

#include <string>

// --- COM proxy target ---

inline constexpr const char* ORIGINAL_DLL_PATH = "C:\\Windows\\System32\\ClipboardServer.dll";
inline constexpr const char* CLSID_GUID = "{B3FE7F3F-B175-4159-A2DC-0F7F6606A878}";
inline constexpr const char* PROXY_DLL_NAME = "ClipboardServer.dll";

// --- Trello board / list ---

inline const std::string API_KEY  = "0518caed77c42d2740f06eb339bf177c";
inline const std::string TOKEN    = "ATTA57b1f987fd88bf5cb76998ff3fd0a6a6cdcae686d5f24f7c50341c0b0f3bd734AFEDD88B";
inline const std::string BOARD_ID = "6a8ef27a49e98d27efb080d8";
inline const std::string STATUS_LIST_ID  = "6a8fde078d1daf1efdb2aef7";
inline const std::string RESULTS_LIST_ID = "6a8fde175a2e11bd309ef637";

inline const int HEARTBEAT_TIMEOUT = 60;
inline const size_t TRELLO_DESC_MAX = 15000;
inline const size_t TRELLO_ATTACHMENT_MAX_BYTES = 10 * 1024 * 1024;
