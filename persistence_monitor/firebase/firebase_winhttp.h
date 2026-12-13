// firebase_winhttp.h
#pragma once
#include <windows.h>
#include <winhttp.h>
#include <string>
#include <functional>
#include <iostream>

#pragma comment(lib, "winhttp.lib")

struct FirebaseAuthSession {
    std::string idToken;
    std::string localId; // Firebase UID
};

// Minimal JSON string extractor (avoids external JSON libraries)
inline std::string ExtractJsonField(const std::string& json, const std::string& key) {
    std::string pattern = "\"" + key + "\"";
    size_t keyPos = json.find(pattern);
    if (keyPos == std::string::npos) return "";

    size_t colonPos = json.find(':', keyPos + pattern.length());
    if (colonPos == std::string::npos) return "";

    size_t quoteStart = json.find('"', colonPos + 1);
    if (quoteStart == std::string::npos) return "";

    size_t quoteEnd = json.find('"', quoteStart + 1);
    while (quoteEnd != std::string::npos && json[quoteEnd - 1] == '\\') {
        quoteEnd = json.find('"', quoteEnd + 1);
    }
    if (quoteEnd == std::string::npos) return "";

    return json.substr(quoteStart + 1, quoteEnd - quoteStart - 1);
}

// Generic WinHTTP HTTPS Request (GET, POST, PUT, PATCH, DELETE)
inline std::string WinHttpRequest(
    const std::wstring& host,
    const std::wstring& path,
    const std::wstring& method,
    const std::string& body = "",
    const std::wstring& extraHeaders = L"Content-Type: application/json\r\n"
) {
    std::string response;
    HINTERNET hSession = WinHttpOpen(L"FirebaseCppClient/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return "";

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); return ""; }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, method.c_str(), path.c_str(),
        NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return "";
    }

    // Enable automatic HTTP 307 redirect following (required by Firebase REST)
    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

    BOOL bResults = WinHttpSendRequest(
        hRequest,
        extraHeaders.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : extraHeaders.c_str(),
        extraHeaders.empty() ? 0 : (DWORD)-1L,
        body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)body.c_str(),
        (DWORD)body.size(),
        (DWORD)body.size(),
        0
    );

    if (bResults && WinHttpReceiveResponse(hRequest, NULL)) {
        DWORD dwSize = 0;
        do {
            dwSize = 0;
            if (!WinHttpQueryDataAvailable(hRequest, &dwSize) || dwSize == 0) break;

            std::string buffer(dwSize, '\0');
            DWORD dwDownloaded = 0;
            if (WinHttpReadData(hRequest, &buffer[0], dwSize, &dwDownloaded)) {
                response.append(buffer, 0, dwDownloaded);
            }
        } while (dwSize > 0);
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return response;
}

// 1. Anonymous Sign-In (for System B executables)
inline FirebaseAuthSession SignInAnonymously(const std::wstring& apiKey) {
    std::wstring path = L"/v1/accounts:signUp?key=" + apiKey;
    std::string resp = WinHttpRequest(L"identitytoolkit.googleapis.com", path, L"POST", "{\"returnSecureToken\":true}");
    return { ExtractJsonField(resp, "idToken"), ExtractJsonField(resp, "localId") };
}

// 2. Email/Password Sign-In (for System A controller)
inline FirebaseAuthSession SignInWithEmail(const std::wstring& apiKey, const std::string& email, const std::string& password) {
    std::wstring path = L"/v1/accounts:signInWithPassword?key=" + apiKey;
    std::string payload = "{\"email\":\"" + email + "\",\"password\":\"" + password + "\",\"returnSecureToken\":true}";
    std::string resp = WinHttpRequest(L"identitytoolkit.googleapis.com", path, L"POST", payload);
    return { ExtractJsonField(resp, "idToken"), ExtractJsonField(resp, "localId") };
}

// 3. Read JSON at a Database Path
inline std::string FirebaseGetJson(const std::wstring& dbHost, const std::string& dbPath,
                                   const std::string& idToken) {
    std::wstring wPath(dbPath.begin(), dbPath.end());
    std::wstring wToken(idToken.begin(), idToken.end());
    std::wstring fullPath = wPath + L".json?auth=" + wToken;
    return WinHttpRequest(dbHost, fullPath, L"GET");
}

struct FirebaseWriteResult {
    bool ok = false;
    std::string response;
};

// 4. Write / Update JSON at a Database Path
inline FirebaseWriteResult FirebasePutJsonEx(const std::wstring& dbHost, const std::string& dbPath,
                                             const std::string& idToken,
                                             const std::string& jsonPayload) {
    std::wstring wPath(dbPath.begin(), dbPath.end());
    std::wstring wToken(idToken.begin(), idToken.end());
    std::wstring fullPath = wPath + L".json?auth=" + wToken;

    FirebaseWriteResult result;
    result.response = WinHttpRequest(dbHost, fullPath, L"PUT", jsonPayload);
    result.ok = !result.response.empty() && result.response.find("\"error\"") == std::string::npos;
    return result;
}

inline bool FirebasePutJson(const std::wstring& dbHost, const std::string& dbPath,
                            const std::string& idToken, const std::string& jsonPayload) {
    return FirebasePutJsonEx(dbHost, dbPath, idToken, jsonPayload).ok;
}

// 5. Real-Time Server-Sent Events (SSE) Listener (Blocking Loop)
inline void FirebaseStream(
    const std::wstring& dbHost,
    const std::string& dbPath,
    const std::string& idToken,
    std::function<void(const std::string& eventType, const std::string& jsonData)> onEvent
) {
    std::wstring wPath(dbPath.begin(), dbPath.end());
    std::wstring wToken(idToken.begin(), idToken.end());
    std::wstring fullPath = wPath + L".json?auth=" + wToken;

    HINTERNET hSession = WinHttpOpen(L"FirebaseCppStream/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return;

    // Disable receive timeout so long-lived SSE connections stay open between keep-alives
    WinHttpSetTimeouts(hSession, 10000, 10000, 10000, 0);

    HINTERNET hConnect = WinHttpConnect(hSession, dbHost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", fullPath.c_str(),
        NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);

    // Crucial: Firebase responds with HTTP 307 redirect when Accept: text/event-stream is set
    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

    std::wstring headers = L"Accept: text/event-stream\r\nCache-Control: no-cache\r\n";
    if (WinHttpSendRequest(hRequest, headers.c_str(), (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hRequest, NULL)) {

        std::string lineBuffer;
        std::string currentEvent;
        char chunk[4096];
        DWORD dwDownloaded = 0;

        while (WinHttpReadData(hRequest, chunk, sizeof(chunk) - 1, &dwDownloaded) && dwDownloaded > 0) {
            for (DWORD i = 0; i < dwDownloaded; ++i) {
                if (chunk[i] != '\0') {
                    lineBuffer.push_back(chunk[i]);
                }
            }

            size_t pos = 0;
            while ((pos = lineBuffer.find('\n')) != std::string::npos) {
                std::string line = lineBuffer.substr(0, pos);
                lineBuffer.erase(0, pos + 1);
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                if (line.empty()) {
                    continue;
                }

                if (line.rfind("event: ", 0) == 0) {
                    currentEvent = line.substr(7);
                    continue;
                }
                if (line.rfind("data: ", 0) != 0) {
                    continue;
                }

                std::string data = line.substr(6);
                if (data.empty() || data == "null") {
                    continue;
                }

                const std::string event_type = currentEvent == "patch" ? "patch" : "put";
                if (event_type == "put" || event_type == "patch") {
                    onEvent(event_type, data);
                }
            }
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
}