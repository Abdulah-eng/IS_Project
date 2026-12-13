// system_a.cpp — controller: list clients; open live health windows per client
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "client_registry.h"
#include "config.h"
#include "firebase_winhttp.h"
#include "health_view.h"
#include "win_spawn.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {

void PrintClientList(const std::vector<ClientRecord>& clients) {
    std::cout << "\n=== Monitored systems ===\n";
    if (clients.empty()) {
        std::cout << "(no clients registered yet — run system_b on target machines)\n";
        return;
    }
    for (size_t i = 0; i < clients.size(); ++i) {
        const ClientRecord& c = clients[i];
        const bool online = IsClientOnline(c, kOfflineAfterSeconds);
        std::cout << "[" << (i + 1) << "] " << (c.hostname.empty() ? "(unknown host)" : c.hostname)
                  << "  uid=" << c.uid << "  " << (online ? "ONLINE" : "OFFLINE") << '\n';
    }
}

std::vector<ClientRecord> FetchClients(const FirebaseAuthSession& auth) {
    const std::string raw = FirebaseGetJson(FIREBASE_DB_HOST, "/clients", auth.idToken);
    return ParseClientsDocument(raw);
}

ClientRecord FetchClient(const FirebaseAuthSession& auth, const std::string& uid) {
    ClientRecord client;
    client.uid = uid;
    const std::string raw =
        FirebaseGetJson(FIREBASE_DB_HOST, "/clients/" + uid, auth.idToken);
    if (raw.empty() || raw == "null") {
        return client;
    }
    client.hostname = ExtractJsonField(ExtractNestedJsonObject(raw, "meta"), "hostname");
    client.last_seen = ExtractJsonInt64(ExtractNestedJsonObject(raw, "meta"), "last_seen");
    client.health_json = ExtractNestedJsonObject(raw, "health");
    return client;
}

void PrintWatchHeader(const std::string& client_uid) {
    std::cout << "[System A] Live health monitor (close this window to stop)\n";
    std::cout << "uid: " << client_uid << '\n';
    std::cout << "New reports from system_b are appended below (polled every 3s).\n\n";
    std::cout.flush();
}

std::string ClientReportSignature(const ClientRecord& client) {
    return client.health_json + "|" + std::to_string(client.last_seen);
}

int RunWatchMode(const std::string& client_uid) {
    std::wstring title = L"Health monitor — " + Utf8ToWide(client_uid);
    SetConsoleTitleW(title.c_str());

    FirebaseAuthSession auth =
        SignInWithEmail(FIREBASE_API_KEY, SYSTEM_A_EMAIL, SYSTEM_A_PASS);
    if (auth.idToken.empty()) {
        std::cerr << "Controller sign-in failed.\n";
        return 1;
    }

    std::string last_signature;
    long long reports_seen = 0;
    bool header_printed = false;

    while (true) {
        ClientRecord client = FetchClient(auth, client_uid);
        const std::string signature = ClientReportSignature(client);

        if (!header_printed) {
            PrintWatchHeader(client_uid);
            header_printed = true;
            if (client.health_json.empty()) {
                std::cout << "(waiting for first report...)\n\n";
                std::cout.flush();
            }
        }

        if (!client.health_json.empty() && signature != last_signature) {
            ++reports_seen;
            last_signature = signature;
            PrintHealthReportAppend(client, reports_seen);
        }

        std::this_thread::sleep_for(std::chrono::seconds(3));
    }
}

int RunControllerMode() {
    std::cout << "[System A] Signing in as controller...\n";
    FirebaseAuthSession auth =
        SignInWithEmail(FIREBASE_API_KEY, SYSTEM_A_EMAIL, SYSTEM_A_PASS);
    if (auth.idToken.empty()) {
        std::cerr << "Controller sign-in failed.\n";
        return 1;
    }
    std::cout << "[System A] Authenticated. UID: " << auth.localId << "\n";

    std::atomic<bool> refresh_needed{true};
    std::thread listener([&]() {
        while (true) {
            FirebaseStream(FIREBASE_DB_HOST, "/clients", auth.idToken,
                           [&](const std::string& event_type, const std::string& /*json_data*/) {
                               if (event_type == "put" || event_type == "patch") {
                                   refresh_needed.store(true);
                               }
                           });
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }
    });
    listener.detach();

    std::vector<ClientRecord> clients;

    while (true) {
        if (refresh_needed.exchange(false)) {
            clients = FetchClients(auth);
        }

        PrintClientList(clients);
        std::cout << "\nCommands: [1-N] open live health window | r refresh | q quit\n> ";

        std::string choice;
        if (!std::getline(std::cin, choice)) {
            break;
        }
        if (choice == "q" || choice == "exit") {
            break;
        }
        if (choice == "r") {
            clients = FetchClients(auth);
            continue;
        }

        try {
            const size_t index = static_cast<size_t>(std::stoul(choice));
            if (index == 0 || index > clients.size()) {
                std::cout << "Invalid selection.\n";
                continue;
            }
            clients = FetchClients(auth);
            if (index > clients.size()) {
                std::cout << "Client no longer listed.\n";
                continue;
            }
            const std::string uid = clients[index - 1].uid;
            if (SpawnWatchConsole(uid)) {
                std::cout << "Opened live health window for uid " << uid << ".\n";
            } else {
                std::cout << "Failed to open new console window.\n";
            }
        } catch (...) {
            std::cout << "Invalid input.\n";
        }
    }

    return 0;
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc >= 3 && std::string(argv[1]) == "--watch") {
        return RunWatchMode(argv[2]);
    }
    return RunControllerMode();
}