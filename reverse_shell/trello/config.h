#pragma once
#include <string>

// Shared Trello board / list configuration used by both attacker and target.

inline const std::string API_KEY  = "0518caed77c42d2740f06eb339bf177c";
inline const std::string TOKEN    = "ATTA57b1f987fd88bf5cb76998ff3fd0a6a6cdcae686d5f24f7c50341c0b0f3bd734AFEDD88B";
inline const std::string BOARD_ID = "6a8ef27a49e98d27efb080d8";
inline const std::string STATUS_LIST_ID  = "6a8ef27a49e98d27efb080df";
inline const std::string RESULTS_LIST_ID = "6a8ef27a49e98d27efb080e0";

// Seconds after which a target is considered offline (attacker-side).
inline const int HEARTBEAT_TIMEOUT = 60;

// Trello card desc max is 16384. Keep headroom for JsonEscape expansion.
inline const size_t TRELLO_DESC_MAX = 15000;

// Trello attachment upload limit.
inline const size_t TRELLO_ATTACHMENT_MAX_BYTES = 10 * 1024 * 1024;
