#include "http_utils.h"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <cstdio>
#include <cctype>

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

std::string HttpPost(const wchar_t* server, const wchar_t* path, const std::string& body) {
    WinHttpHandle session = WinHttpOpen(L"TrelloAgent/1.0",
                                        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                        WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return "";
    WinHttpHandle connect = WinHttpConnect(session, server, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) return "";
    WinHttpHandle request = WinHttpOpenRequest(connect, L"POST", path,
                                               NULL, WINHTTP_NO_REFERER,
                                               WINHTTP_DEFAULT_ACCEPT_TYPES,
                                               WINHTTP_FLAG_SECURE);
    if (!request) return "";
    LPCWSTR additionalHeaders = L"Content-Type: application/json\r\n";
    if (!WinHttpSendRequest(request, additionalHeaders, -1,
                            (LPVOID)body.c_str(), (DWORD)body.size(), (DWORD)body.size(), 0) ||
        !WinHttpReceiveResponse(request, NULL))
        return "";
    std::string response;
    DWORD bytesRead = 0;
    char buffer[4096];
    while (WinHttpReadData(request, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0)
        response.append(buffer, bytesRead);
    return response;
}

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

std::string HttpPostMultipart(const wchar_t* server, const wchar_t* path,
                              const std::string& fieldName,
                              const std::string& fileName,
                              const std::vector<uint8_t>& data) {
    const std::string boundary = "----TrelloAgentBoundary7MA4YWxkTrZu0gW";

    std::string headerPart =
        "--" + boundary + "\r\n"
        "Content-Disposition: form-data; name=\"" + fieldName +
        "\"; filename=\"" + fileName + "\"\r\n"
        "Content-Type: application/octet-stream\r\n\r\n";
    std::string footerPart = "\r\n--" + boundary + "--\r\n";

    std::vector<char> body;
    body.reserve(headerPart.size() + data.size() + footerPart.size());
    body.insert(body.end(), headerPart.begin(), headerPart.end());
    body.insert(body.end(), data.begin(), data.end());
    body.insert(body.end(), footerPart.begin(), footerPart.end());

    WinHttpHandle session = WinHttpOpen(L"TrelloAgent/1.0",
                                        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                        WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return "";
    WinHttpHandle connect = WinHttpConnect(session, server, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) return "";
    WinHttpHandle request = WinHttpOpenRequest(connect, L"POST", path,
                                               NULL, WINHTTP_NO_REFERER,
                                               WINHTTP_DEFAULT_ACCEPT_TYPES,
                                               WINHTTP_FLAG_SECURE);
    if (!request) return "";

    std::wstring contentType = L"Content-Type: multipart/form-data; boundary=" +
        std::wstring(boundary.begin(), boundary.end()) + L"\r\n";

    if (!WinHttpSendRequest(request, contentType.c_str(), -1,
                            body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) ||
        !WinHttpReceiveResponse(request, NULL))
        return "";

    std::string response;
    DWORD bytesRead = 0;
    char buffer[4096];
    while (WinHttpReadData(request, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0)
        response.append(buffer, bytesRead);
    return response;
}

std::string HttpPut(const wchar_t* server, const wchar_t* path, const std::string& body) {
    WinHttpHandle session = WinHttpOpen(L"TrelloAgent/1.0",
                                        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                        WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return "";
    WinHttpHandle connect = WinHttpConnect(session, server, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) return "";
    WinHttpHandle request = WinHttpOpenRequest(connect, L"PUT", path,
                                               NULL, WINHTTP_NO_REFERER,
                                               WINHTTP_DEFAULT_ACCEPT_TYPES,
                                               WINHTTP_FLAG_SECURE);
    if (!request) return "";
    LPCWSTR additionalHeaders = L"Content-Type: application/json\r\n";
    if (!WinHttpSendRequest(request, additionalHeaders, -1,
                            (LPVOID)body.c_str(), (DWORD)body.size(), (DWORD)body.size(), 0) ||
        !WinHttpReceiveResponse(request, NULL))
        return "";
    std::string response;
    DWORD bytesRead = 0;
    char buffer[4096];
    while (WinHttpReadData(request, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0)
        response.append(buffer, bytesRead);
    return response;
}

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

std::string JsonEscape(const std::string& s) {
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

uint64_t JsonExtractUint64(const std::string& json, const std::string& key) {
    std::string search = "\"" + key + "\":";
    size_t start = json.find(search);
    if (start == std::string::npos)
        return 0;
    start += search.length();
    while (start < json.size() && (json[start] == ' ' || json[start] == '\t'))
        ++start;
    uint64_t v = 0;
    bool any = false;
    while (start < json.size() && isdigit((unsigned char)json[start])) {
        any = true;
        v = v * 10 + (uint64_t)(json[start] - '0');
        ++start;
    }
    return any ? v : 0;
}

std::vector<std::string> JsonExtractArrayStrings(const std::string& json, const std::string& key) {
    std::vector<std::string> result;
    std::string search = "\"" + key + "\":\"";
    size_t pos = 0;
    while ((pos = json.find(search, pos)) != std::string::npos) {
        pos += search.length();
        size_t end = pos;
        bool escaped = false;
        for (; end < json.size(); ++end) {
            if (escaped) {
                escaped = false;
            } else if (json[end] == '\\') {
                escaped = true;
            } else if (json[end] == '"') {
                break;
            }
        }
        if (end < json.size()) {
            result.push_back(json.substr(pos, end - pos));
            pos = end + 1;
        } else {
            break;
        }
    }
    return result;
}

time_t ParseTrelloDate(const std::string& dateStr) {
    std::tm tm = {};
    std::istringstream ss(dateStr);
    ss >> std::get_time(&tm, "%Y-%m-%dT%H:%M:%S");
    if (ss.fail()) return 0;
    return _mkgmtime(&tm);
}

std::string FormatUtcTime(time_t value) {
    std::tm utc{};
    gmtime_s(&utc, &value);
    std::ostringstream out;
    out << std::put_time(&utc, "%Y-%m-%d %H:%M:%S UTC");
    return out.str();
}
