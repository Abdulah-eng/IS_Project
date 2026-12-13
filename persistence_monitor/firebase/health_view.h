#pragma once

#include "client_registry.h"

#include <iostream>
#include <string>

inline void PrintHealthReport(const ClientRecord& client) {
    std::cout << "--- Health: " << (client.hostname.empty() ? client.uid : client.hostname)
              << " ---\n";
    std::cout << "uid:               " << client.uid << '\n';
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

inline void PrintHealthReportAppend(const ClientRecord& client, long long report_index) {
    if (report_index > 1) {
        std::cout << "\n----------------------------------------\n";
    }
    std::cout << "[Report #" << report_index << "]\n";
    PrintHealthReport(client);
    std::cout.flush();
}

inline void ApplyClientStreamEvent(const std::string& envelope, ClientRecord& client) {
    const std::string path = ExtractJsonField(envelope, "path");
    const std::string data_obj = ExtractNestedJsonObject(envelope, "data");
    if (data_obj.empty()) {
        return;
    }

    if (path == "/health") {
        client.health_json = data_obj;
        return;
    }
    if (path == "/meta") {
        client.hostname = ExtractJsonField(data_obj, "hostname");
        client.last_seen = ExtractJsonInt64(data_obj, "last_seen");
        return;
    }
    if (path == "/" || path.empty()) {
        const std::string health = ExtractNestedJsonObject(data_obj, "health");
        if (!health.empty()) {
            client.health_json = health;
        }
        const std::string meta = ExtractNestedJsonObject(data_obj, "meta");
        if (!meta.empty()) {
            if (client.hostname.empty()) {
                client.hostname = ExtractJsonField(meta, "hostname");
            }
            const long long seen = ExtractJsonInt64(meta, "last_seen");
            if (seen > 0) {
                client.last_seen = seen;
            }
        }
    }
}