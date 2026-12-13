#pragma once

#include "firebase_winhttp.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <string>
#include <vector>

struct ClientRecord {
    std::string uid;
    std::string hostname;
    long long last_seen = 0;
    std::string health_json;
};

inline void SkipJsonWhitespace(const std::string& json, size_t& i) {
    while (i < json.size() && std::isspace(static_cast<unsigned char>(json[i]))) {
        ++i;
    }
}

inline bool ExtractJsonObjectAt(const std::string& json, size_t start, std::string& out_object,
                                size_t& out_end) {
    if (start >= json.size() || json[start] != '{') {
        return false;
    }
    int depth = 0;
    size_t i = start;
    for (; i < json.size(); ++i) {
        if (json[i] == '{') {
            ++depth;
        } else if (json[i] == '}') {
            --depth;
            if (depth == 0) {
                out_object = json.substr(start, i - start + 1);
                out_end = i + 1;
                return true;
            }
        }
    }
    return false;
}

inline std::string ExtractNestedJsonObject(const std::string& json, const std::string& key) {
    std::string pattern = "\"" + key + "\"";
    size_t key_pos = json.find(pattern);
    if (key_pos == std::string::npos) {
        return {};
    }
    size_t colon = json.find(':', key_pos + pattern.size());
    if (colon == std::string::npos) {
        return {};
    }
    size_t i = colon + 1;
    SkipJsonWhitespace(json, i);
    std::string obj;
    size_t end = 0;
    if (!ExtractJsonObjectAt(json, i, obj, end)) {
        return {};
    }
    return obj;
}

inline long long ExtractJsonInt64(const std::string& json, const std::string& key) {
    std::string pattern = "\"" + key + "\"";
    size_t key_pos = json.find(pattern);
    if (key_pos == std::string::npos) {
        return 0;
    }
    size_t colon = json.find(':', key_pos + pattern.size());
    if (colon == std::string::npos) {
        return 0;
    }
    size_t i = colon + 1;
    SkipJsonWhitespace(json, i);
    bool negative = false;
    if (i < json.size() && json[i] == '-') {
        negative = true;
        ++i;
    }
    long long value = 0;
    bool any = false;
    while (i < json.size() && std::isdigit(static_cast<unsigned char>(json[i]))) {
        any = true;
        value = value * 10 + (json[i] - '0');
        ++i;
    }
    return any ? (negative ? -value : value) : 0;
}

inline bool ExtractJsonBool(const std::string& json, const std::string& key) {
    std::string pattern = "\"" + key + "\"";
    size_t key_pos = json.find(pattern);
    if (key_pos == std::string::npos) {
        return false;
    }
    size_t colon = json.find(':', key_pos + pattern.size());
    if (colon == std::string::npos) {
        return false;
    }
    return json.find("true", colon) != std::string::npos &&
           json.find("true", colon) < json.find(',', colon);
}

inline std::vector<ClientRecord> ParseClientsDocument(const std::string& json) {
    std::vector<ClientRecord> clients;
    if (json.empty() || json == "null") {
        return clients;
    }

    size_t i = 0;
    SkipJsonWhitespace(json, i);
    if (i >= json.size() || json[i] != '{') {
        return clients;
    }
    ++i;

    while (i < json.size()) {
        SkipJsonWhitespace(json, i);
        if (i < json.size() && json[i] == '}') {
            break;
        }
        if (json[i] != '"') {
            break;
        }
        ++i;
        size_t key_start = i;
        size_t key_end = json.find('"', key_start);
        if (key_end == std::string::npos) {
            break;
        }
        const std::string uid = json.substr(key_start, key_end - key_start);
        i = key_end + 1;
        SkipJsonWhitespace(json, i);
        if (i >= json.size() || json[i] != ':') {
            break;
        }
        ++i;
        SkipJsonWhitespace(json, i);

        std::string client_obj;
        size_t obj_end = 0;
        if (!ExtractJsonObjectAt(json, i, client_obj, obj_end)) {
            break;
        }
        i = obj_end;
        SkipJsonWhitespace(json, i);
        if (i < json.size() && json[i] == ',') {
            ++i;
        }

        ClientRecord rec;
        rec.uid = uid;
        std::string meta_obj = ExtractNestedJsonObject(client_obj, "meta");
        if (!meta_obj.empty()) {
            rec.hostname = ExtractJsonField(meta_obj, "hostname");
            rec.last_seen = ExtractJsonInt64(meta_obj, "last_seen");
        }
        rec.health_json = ExtractNestedJsonObject(client_obj, "health");
        clients.push_back(std::move(rec));
    }

    std::sort(clients.begin(), clients.end(),
              [](const ClientRecord& a, const ClientRecord& b) { return a.hostname < b.hostname; });
    return clients;
}

inline bool IsClientOnline(const ClientRecord& client, int offline_after_seconds) {
    if (client.last_seen <= 0) {
        return false;
    }
    const long long now = static_cast<long long>(std::time(nullptr));
    return (now - client.last_seen) <= offline_after_seconds;
}