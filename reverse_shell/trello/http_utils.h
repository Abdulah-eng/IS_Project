#pragma once
#include <windows.h>
#include <winhttp.h>
#include <string>
#include <vector>
#include <algorithm>
#include <ctime>
#include <sstream>
#include <iomanip>

#pragma comment(lib, "winhttp.lib")

// Simple RAII wrapper for HINTERNET
struct WinHttpHandle {
    HINTERNET handle = NULL;
    WinHttpHandle(HINTERNET h = NULL) : handle(h) {}
    ~WinHttpHandle() { if (handle) WinHttpCloseHandle(handle); }
    operator HINTERNET() { return handle; }
};

// Perform a GET request and return the response body as string.
std::string HttpGet(const wchar_t* server, const wchar_t* path) {
    WinHttpHandle session = WinHttpOpen(L"TrelloAgent/1.0",
                                        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                        WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return "";
    WinHttpHandle connect = WinHttpConnect(session, server, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) return "";
    WinHttpHandle request = WinHttpOpenRequest(connect, L"GET", path,
                                               NULL, WINHTTP_NO_REFERER,
                                               WINHTTP_DEFAULT_ACCEPT_TYPES,
                                               WINHTTP_FLAG_SECURE);
    if (!request) return "";
    if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, NULL))
        return "";
    std::string response;
    DWORD bytesRead = 0;
    char buffer[4096];
    while (WinHttpReadData(request, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0)
        response.append(buffer, bytesRead);
    return response;
}

// Perform a POST request with optional body. Returns response body.
std::string HttpPost(const wchar_t* server, const wchar_t* path, const std::string& body = "") {
    WinHttpHandle session = WinHttpOpen(L"TrelloAgent/1.0",
                                        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                        WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return "";
    WinHttpHandle connect = WinHttpConnect(session, server, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) return "";
    LPCWSTR pwszVerb = L"POST";
    WinHttpHandle request = WinHttpOpenRequest(connect, pwszVerb, path,
                                               NULL, WINHTTP_NO_REFERER,
                                               WINHTTP_DEFAULT_ACCEPT_TYPES,
                                               WINHTTP_FLAG_SECURE);
    if (!request) return "";
    // Set content type for JSON
    LPCWSTR additionalHeaders = L"Content-Type: application/json\r\n";
    if (!WinHttpSendRequest(request, additionalHeaders, -1,
                            (LPVOID)body.c_str(), body.size(), body.size(), 0) ||
        !WinHttpReceiveResponse(request, NULL))
        return "";
    std::string response;
    DWORD bytesRead = 0;
    char buffer[4096];
    while (WinHttpReadData(request, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0)
        response.append(buffer, bytesRead);
    return response;
}

// Perform a DELETE request.
bool HttpDelete(const wchar_t* server, const wchar_t* path) {
    WinHttpHandle session = WinHttpOpen(L"TrelloAgent/1.0",
                                        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                        WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;
    WinHttpHandle connect = WinHttpConnect(session, server, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) return false;
    WinHttpHandle request = WinHttpOpenRequest(connect, L"DELETE", path,
                                               NULL, WINHTTP_NO_REFERER,
                                               WINHTTP_DEFAULT_ACCEPT_TYPES,
                                               WINHTTP_FLAG_SECURE);
    if (!request) return false;
    return WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                              WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
           WinHttpReceiveResponse(request, NULL);
}

// JSON unescaping (same as before)
std::string UnescapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            switch (s[i + 1]) {
                case 'n':  out += '\n'; ++i; break;
                case 'r':  out += '\r'; ++i; break;
                case 't':  out += '\t'; ++i; break;
                case '\\': out += '\\'; ++i; break;
                case '"':  out += '\"'; ++i; break;
                default:   out += s[i];
            }
        } else {
            out += s[i];
        }
    }
    return out;
}


// // ---- Minimal JSON helpers ----
// // Extract a string value for a given key. Assumes no nested objects or arrays.
// std::string JsonExtractString(const std::string& json, const std::string& key) {
//     std::string search = "\"" + key + "\":\"";
//     size_t start = json.find(search);
//     if (start == std::string::npos) return "";
//     start += search.length();
//     size_t end = json.find("\"", start);
//     if (end == std::string::npos) return "";
//     return json.substr(start, end - start);
// }

std::string JsonExtractString(const std::string& json, const std::string& key) {
    std::string search = "\"" + key + "\":\"";
    size_t start = json.find(search);

    if (start == std::string::npos)
        return "";

    start += search.length();

    std::string value;
    bool escaped = false;

    for (size_t i = start; i < json.size(); ++i) {
        char c = json[i];

        if (escaped) {
            value += '\\';
            value += c;
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == '"') {
            break;
        } else {
            value += c;
        }
    }

    return UnescapeJson(value);
}


std::vector<std::string> JsonExtractArrayStrings(const std::string& json, const std::string& key) {
    std::vector<std::string> result;
    std::string search = "\"" + key + "\":\"";
    size_t pos = 0;
    while ((pos = json.find(search, pos)) != std::string::npos) {
        pos += search.length();   // now at the first character of the string value

        // Find the end of the string value, skipping escaped quotes
        size_t end = pos;
        bool escaped = false;
        for (; end < json.size(); ++end) {
            if (escaped) {
                escaped = false;
            } else if (json[end] == '\\') {
                escaped = true;
            } else if (json[end] == '"') {
                break;   // unescaped quote → end of value
            }
        }
        if (end < json.size()) {
            result.push_back(json.substr(pos, end - pos));
            pos = end + 1;
        } else {
            // malformed JSON – stop
            break;
        }
    }
    return result;
}

std::string JsonEscape(const std::string& s) {
    // same as before
    std::string out;
    out.reserve(s.size() + 10);
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if ((unsigned char)c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", (unsigned char)c);
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    return out;
}

// Perform a PUT request with a JSON body. Returns response body.
std::string HttpPut(const wchar_t* server, const wchar_t* path, const std::string& body) {
    WinHttpHandle session = WinHttpOpen(L"TrelloAgent/1.0",
                                        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                        WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return "";
    WinHttpHandle connect = WinHttpConnect(session, server, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) return "";
    LPCWSTR pwszVerb = L"PUT";
    WinHttpHandle request = WinHttpOpenRequest(connect, pwszVerb, path,
                                               NULL, WINHTTP_NO_REFERER,
                                               WINHTTP_DEFAULT_ACCEPT_TYPES,
                                               WINHTTP_FLAG_SECURE);
    if (!request) return "";
    LPCWSTR additionalHeaders = L"Content-Type: application/json\r\n";
    if (!WinHttpSendRequest(request, additionalHeaders, -1,
                            (LPVOID)body.c_str(), body.size(), body.size(), 0) ||
        !WinHttpReceiveResponse(request, NULL))
        return "";
    std::string response;
    DWORD bytesRead = 0;
    char buffer[4096];
    while (WinHttpReadData(request, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0)
        response.append(buffer, bytesRead);
    return response;
}

time_t ParseTrelloDate(const std::string& dateStr) {
    // Example: "2024-12-31T12:34:56.789Z" -> parse until '.'
    std::tm tm = {};
    std::istringstream ss(dateStr);
    ss >> std::get_time(&tm, "%Y-%m-%dT%H:%M:%S");
    if (ss.fail()) return 0;
    // Assume UTC
    return _mkgmtime(&tm);  // POSIX, or use _mkgmtime on Windows
}

std::string FormatUtcTime(time_t value) {
    std::tm utc{};
    gmtime_s(&utc, &value);  // Windows-safe UTC conversion

    std::ostringstream out;
    out << std::put_time(&utc, "%Y-%m-%d %H:%M:%S UTC");
    return out.str();
}

// // Extract all occurrences of a key's string value from a JSON array of objects.
// std::vector<std::string> JsonExtractArrayStrings(const std::string& json, const std::string& key) {
//     std::vector<std::string> result;
//     std::string search = "\"" + key + "\":\"";
//     size_t pos = 0;
//     while ((pos = json.find(search, pos)) != std::string::npos) {
//         pos += search.length();
//         size_t end = json.find("\"", pos);
//         if (end != std::string::npos) {
//             result.push_back(json.substr(pos, end - pos));
//             pos = end + 1;
//         }
//     }
//     return result;
// }