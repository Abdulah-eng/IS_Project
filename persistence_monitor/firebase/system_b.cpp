// system_b.cpp
#include "config.h"
#include "firebase_winhttp.h"
#include <thread>

std::string GetMachineName() {
    char name[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD size = sizeof(name);
    if (GetComputerNameA(name, &size)) return std::string(name);
    return "UNKNOWN-PC";
}

int main() {
    std::cout << "[System B] Authenticating anonymously...\n";
    FirebaseAuthSession auth = SignInAnonymously(FIREBASE_API_KEY);
    if (auth.idToken.empty()) {
        std::cerr << "Authentication failed. Check FIREBASE_API_KEY and Anonymous Auth setting.\n";
        return 1;
    }

    std::string myBasePath = "/clients/" + auth.localId;
    std::string hostname = GetMachineName();
    std::cout << "[System B] Connected! UID: " << auth.localId << " (" << hostname << ")\n";

    // Register presence & initial state
    std::string initJson = "{\"status\":\"online\",\"hostname\":\"" + hostname + "\",\"inbox\":{\"cmd\":\"NONE\"}}";
    FirebasePutJson(FIREBASE_DB_HOST, myBasePath, auth.idToken, initJson);

    // Listen in real time to /clients/<uid>/inbox
    std::cout << "[System B] Listening for commands from System A...\n";
    FirebaseStream(FIREBASE_DB_HOST, myBasePath + "/inbox", auth.idToken,
        [&](const std::string& eventType, const std::string& jsonData) {
            std::cout << "\n[Incoming " << eventType << "] " << jsonData << "\n";

            std::string cmd = ExtractJsonField(jsonData, "cmd");
            if (!cmd.empty() && cmd != "NONE") {
                std::cout << ">> Executing command: " << cmd << "\n";

                // Send result back to System A via outbox
                std::string reply = "{\"lastCmd\":\"" + cmd + "\",\"result\":\"SUCCESS\"}";
                FirebasePutJson(FIREBASE_DB_HOST, myBasePath + "/outbox", auth.idToken, reply);
            }
        }
    );

    return 0;
}