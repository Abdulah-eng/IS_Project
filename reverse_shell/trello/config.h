#pragma once
#include <string>

// Shared Trello board / list configuration used by both console and worker.

inline const std::string API_KEY  = "c9dc2acf74b10dd25a5fc890821cf132";
inline const std::string TOKEN    = "ATTA2a6deaa4e4b9a24cd48b904650637d6d11ef06dc48be93a3c99275a2abbfe1a314FC7FF0";
inline const std::string BOARD_ID = "6b25ad794b8ac6beeef7ac60";
inline const std::string STATUS_LIST_ID  = "6b25ade051e4f6b080402164";
inline const std::string RESULTS_LIST_ID = "6b25adea4990130a0988d155";

// Seconds after which a device is considered offline (console-side).
inline const int HEARTBEAT_TIMEOUT = 60;

// Trello card desc max is 16384. Keep headroom for JsonEscape expansion.
inline const size_t TRELLO_DESC_MAX = 15000;

// Trello attachment upload limit.
inline const size_t TRELLO_ATTACHMENT_MAX_BYTES = 10 * 1024 * 1024;
