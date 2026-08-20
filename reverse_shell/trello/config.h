#pragma once
#include <string>

// Shared Trello board / list configuration used by both attacker and target.

inline const std::string API_KEY  = "a2375382ce03d69998c5f008cea2d7fa";
inline const std::string TOKEN    = "ATTA2fca34e54d2c1c8c415d35b806fd182c0ac1f2b5f92e555c4f0c53b3df5c75e4B1BBAEDA";
inline const std::string BOARD_ID = "6a6ca45a299da9a935611c82";
inline const std::string STATUS_LIST_ID  = "6a6ca4a36f0fdda9c3e26595";
inline const std::string RESULTS_LIST_ID = "6a7590bd3bc472c4c06ab974";

// Seconds after which a target is considered offline (attacker-side).
inline const int HEARTBEAT_TIMEOUT = 60;

// Trello card desc max is 16384. Keep headroom for JsonEscape expansion.
inline const size_t TRELLO_DESC_MAX = 15000;

// Trello attachment upload limit.
inline const size_t TRELLO_ATTACHMENT_MAX_BYTES = 10 * 1024 * 1024;
