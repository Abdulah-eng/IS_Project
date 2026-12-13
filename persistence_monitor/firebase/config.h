#pragma once

// Shared Firebase project settings (controller + clients).

#define FIREBASE_API_KEY L"AIzaSyC-qN88N2w1NEo0kQsmsSFChEuGECn5uD4"
#define FIREBASE_DB_HOST L"sentinel-bf4ae-default-rtdb.firebaseio.com"

#define SYSTEM_A_EMAIL "abdullahsaleem1096@gmail.com"
#define SYSTEM_A_PASS "abdullah123"

// Mark client offline if last_seen is older than this (seconds).
inline const int kOfflineAfterSeconds = 90;