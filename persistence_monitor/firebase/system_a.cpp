// system_a.cpp — controller: list clients, online/offline, view health reports
#include "client_registry.h"
#include "config.h"
#include "firebase_winhttp.h"

#include <atomic>
#include <iostream>
#include <limits>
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

void PrintHealthReport(const ClientRecord& client) {
    std::cout << "\n--- Health: " << client.hostname << " ---\n";
    if (client.health_json.empty()) {
        std::cout << "No health report received yet.\n";
        return;
    }
    std::cout << "timestamp:         " << ExtractJsonInt64(client.health_json, "timestamp")
              << '\n';
    std::cout << "technique:         " << ExtractJsonField(client.health_json, "technique") << '\n';
    std::cout << "persistence_target:"
              << ExtractJsonField(client.health_json, "persistence_target") << '\n';
    std::cout << "payload_path:      " << ExtractJsonField(client.health_json, "payload_path")
              << '\n';
    std::cout << "file_present:      "
              << (ExtractJsonBool(client.health_json, "file_present") ? "true" : "false") << '\n';
    std::cout << "process_alive:     "
              << (ExtractJsonBool(client.health_json, "process_alive") ? "true" : "false") << '\n';
    std::cout << "persistence_alive: "
              << (ExtractJsonBool(client.health_json, "persistence_alive") ? "true" : "false")
              << '\n';
    std::cout << "last_seen (meta):  " << client.last_seen << '\n';
}

std::vector<ClientRecord> FetchClients(const FirebaseAuthSession& auth) {
    const std::string raw =
        FirebaseGetJson(FIREBASE_DB_HOST, "/clients", auth.idToken);
    return ParseClientsDocument(raw);
}

}  // namespace

int main() {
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
        FirebaseStream(FIREBASE_DB_HOST, "/clients", auth.idToken,
                       [&](const std::string& event_type, const std::string& /*json_data*/) {
                           if (event_type == "put" || event_type == "patch") {
                               refresh_needed.store(true);
                           }
                       });
    });
    listener.detach();

    std::vector<ClientRecord> clients;

    while (true) {
        if (refresh_needed.exchange(false)) {
            clients = FetchClients(auth);
        }

        PrintClientList(clients);
        std::cout << "\nCommands: [1-N] view health | r refresh | q quit\n> ";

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
            size_t index = static_cast<size_t>(std::stoul(choice));
            if (index == 0 || index > clients.size()) {
                std::cout << "Invalid selection.\n";
                continue;
            }
            clients = FetchClients(auth);
            if (index > clients.size()) {
                std::cout << "Client no longer listed.\n";
                continue;
            }
            PrintHealthReport(clients[index - 1]);
        } catch (...) {
            std::cout << "Invalid input.\n";
        }
    }

    return 0;
}