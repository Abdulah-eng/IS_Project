#pragma once

#include <string>

// --- COM proxy target ---

inline constexpr const char* ORIGINAL_DLL_PATH = "C:\\Windows\\System32\\ClipboardServer.dll";
inline constexpr const char* CLSID_GUID = "{B3FE7F3F-B175-4159-A2DC-0F7F6606A878}";
inline constexpr const char* PROXY_DLL_NAME = "ClipboardServer.dll";

// --- Trello board / list ---

inline const std::string API_KEY  = "c9dc2acf74b10dd25a5fc890821cf132";
inline const std::string TOKEN    = "ATTA2a6deaa4e4b9a24cd48b904650637d6d11ef06dc48be93a3c99275a2abbfe1a314FC7FF0";
inline const std::string BOARD_ID = "6b25ad794b8ac6beeef7ac60";
inline const std::string STATUS_LIST_ID  = "6b25ade051e4f6b080402164";
inline const std::string RESULTS_LIST_ID = "6b25adea4990130a0988d155";

inline const int HEARTBEAT_TIMEOUT = 60;
inline const size_t TRELLO_DESC_MAX = 15000;
inline const size_t TRELLO_ATTACHMENT_MAX_BYTES = 10 * 1024 * 1024;
