// system_a.cpp
#include "config.h"
#include "firebase_winhttp.h"
#include <thread>

int main() {
    std::cout << "[System A] Signing in as master controller...\n";
    FirebaseAuthSession auth = SignInWithEmail(FIREBASE_API_KEY, SYSTEM_A_EMAIL, SYSTEM_A_PASS);
    if (auth.idToken.empty()) {
        std::cerr << "Master sign-in failed. Verify Email/Password user exists in Firebase Console.\n";
        return 1;
    }

    std::cout << "[System A] Authenticated! Master UID: " << auth.localId << "\n";
    std::cout << "(Paste this UID into your Firebase Security Rules as SYSTEM_A_FIXED_UID)\n\n";

    // Background thread: stream all connected System B nodes under /clients
    std::thread listenerThread([&]() {
        FirebaseStream(FIREBASE_DB_HOST, "/clients", auth.idToken,
            [](const std::string& eventType, const std::string& jsonData) {
                std::cout << "\n[Live DB Update - " << eventType << "]: " << jsonData << "\n> ";
            }
        );
    });
    listenerThread.detach();

    // Foreground loop: send commands to any connected System B UID
    while (true) {
        std::string targetUid, command;
        std::cout << "\nEnter target System B UID (or 'exit'): ";
        std::cin >> targetUid;
        if (targetUid == "exit") break;

        std::cout << "Enter command to send: ";
        std::cin >> command;

        std::string inboxPath = "/clients/" + targetUid + "/inbox";
        std::string payload = "{\"cmd\":\"" + command + "\"}";

        if (FirebasePutJson(FIREBASE_DB_HOST, inboxPath, auth.idToken, payload)) {
            std::cout << "[System A] Command dispatched to " << targetUid << "\n";
        } else {
            std::cout << "[System A] Failed to send command.\n";
        }
    }

    return 0;
}