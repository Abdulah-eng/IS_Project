#include <windows.h>
#include <winhttp.h>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <cstdint>
#include <cctype>
#include <algorithm>
#include <cstdio>
#include <cstring>
#if __has_include("../trello/config.h")
#include "../trello/config.h"
#else
inline const std::string API_KEY = "a2375382ce03d69998c5f008cea2d7fa";
inline const std::string TOKEN   = "ATTA2fca34e54d2c1c8c415d35b806fd182c0ac1f2b5f92e555c4f0c53b3df5c75e4B1BBAEDA";
#endif

// command to compile: g++ -std:c++17 download.cpp -o download.exe -lwinhttp
// cl.exe /EHsc /std:c++17 download.cpp /link winhttp.lib

#pragma comment(lib, "winhttp.lib")

static const char* MANIFEST_MARKER = "TRELLO_FILE_MANIFEST:";

static std::wstring ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int sizeNeeded = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    std::wstring wstrTo(sizeNeeded, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &wstrTo[0], sizeNeeded);
    return wstrTo;
}

static std::string ToNarrow(const std::wstring& s) {
    if (s.empty()) return "";
    int sizeNeeded = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0, NULL, NULL);
    std::string strTo(sizeNeeded, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &strTo[0], sizeNeeded, NULL, NULL);
    return strTo;
}

static void Log(const std::string& msg) {
    std::cout << "[download] " << msg << std::endl;
}

static void LogWinErr(const std::string& step) {
    std::cout << "[download] FAIL: " << step
              << " (GetLastError=" << GetLastError() << ")" << std::endl;
}

static std::string UnescapeJson(const std::string& s) {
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

static std::string JsonExtractString(const std::string& json, const std::string& key) {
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

static uint64_t JsonExtractUint64(const std::string& json, const std::string& key) {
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

static std::string HttpGet(const std::wstring& server, const std::wstring& path) {
    HINTERNET hSession = WinHttpOpen(L"TrelloAgent/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return "";
    HINTERNET hConnect = WinHttpConnect(hSession, server.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return "";
    }
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path.c_str(), NULL,
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                            WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return "";
    }
    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, NULL)) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return "";
    }
    std::string response;
    DWORD bytesRead = 0;
    char buffer[4096];
    while (WinHttpReadData(hRequest, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0)
        response.append(buffer, bytesRead);
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return response;
}

struct AttachmentInfo {
    std::string id;
    std::string name;
    std::string url;
    uint64_t bytes = 0;
};

static std::string UrlEncodePathSegment(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += (char)c;
        } else {
            char buf[8];
            snprintf(buf, sizeof(buf), "%%%02X", c);
            out += buf;
        }
    }
    return out;
}

static std::wstring TrelloOAuthHeader(const std::wstring& apiKey, const std::wstring& apiToken) {
    return L"Authorization: OAuth oauth_consumer_key=\"" + apiKey +
           L"\", oauth_token=\"" + apiToken + L"\"\r\n";
}

struct PartName {
    std::string original;
    int index = 0;
    int total = 0;
};

static bool ParsePartName(const std::string& name, PartName& out) {
    const std::string marker = ".part";
    size_t pos = name.rfind(marker);
    if (pos == std::string::npos || pos == 0)
        return false;
    std::string rest = name.substr(pos + marker.size());
    size_t ofPos = rest.find("of");
    if (ofPos == std::string::npos || ofPos == 0)
        return false;
    std::string idxStr = rest.substr(0, ofPos);
    std::string totStr = rest.substr(ofPos + 2);
    if (idxStr.empty() || totStr.empty())
        return false;
    for (char c : idxStr) {
        if (!isdigit((unsigned char)c)) return false;
    }
    for (char c : totStr) {
        if (!isdigit((unsigned char)c)) return false;
    }
    out.original = name.substr(0, pos);
    out.index = atoi(idxStr.c_str());
    out.total = atoi(totStr.c_str());
    return out.index > 0 && out.total > 0 && out.index <= out.total;
}

static bool ParseAttachments(const std::string& json, std::vector<AttachmentInfo>& out) {
    size_t pos = 0;
    while (true) {
        size_t objStart = json.find('{', pos);
        if (objStart == std::string::npos) break;
        size_t objEnd = json.find('}', objStart);
        if (objEnd == std::string::npos) break;
        std::string obj = json.substr(objStart, objEnd - objStart + 1);
        AttachmentInfo a;
        a.id = JsonExtractString(obj, "id");
        a.name = JsonExtractString(obj, "name");
        a.url = JsonExtractString(obj, "url");
        a.bytes = JsonExtractUint64(obj, "bytes");
        if (!a.id.empty() && !a.name.empty())
            out.push_back(a);
        pos = objEnd + 1;
    }
    return !out.empty();
}

static bool ParseManifest(const std::string& desc,
                          std::string& originalName,
                          uint64_t& totalBytes,
                          uint64_t& chunkBytes,
                          int& parts) {
    size_t p = desc.find(MANIFEST_MARKER);
    if (p == std::string::npos)
        return false;
    std::string json = desc.substr(p + strlen(MANIFEST_MARKER));
    originalName = JsonExtractString(json, "originalName");
    totalBytes = JsonExtractUint64(json, "totalBytes");
    chunkBytes = JsonExtractUint64(json, "chunkBytes");
    parts = (int)JsonExtractUint64(json, "parts");
    return !originalName.empty() && parts > 0;
}

static bool StreamResponseToHandle(HINTERNET hRequest, HANDLE hFile, uint64_t* outBytesWritten) {
    DWORD bytesRead = 0;
    uint64_t totalBytes = 0;
    char buffer[8192];
    while (WinHttpReadData(hRequest, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
        DWORD written = 0;
        if (!WriteFile(hFile, buffer, bytesRead, &written, NULL) || written != bytesRead) {
            LogWinErr("WriteFile");
            return false;
        }
        totalBytes += written;
    }
    if (outBytesWritten) *outBytesWritten = totalBytes;
    Log("wrote " + std::to_string(totalBytes) + " bytes");
    return true;
}

bool DownloadTrelloAttachment(const std::wstring& path,
                              const std::wstring& apiKey,
                              const std::wstring& apiToken,
                              HANDLE hOutFile,
                              uint64_t* outBytesWritten = nullptr) {
    if (outBytesWritten) *outBytesWritten = 0;
    Log("start");
    Log("request path: " + ToNarrow(path));

    // /download/ rejects key/token query params; auth must be an OAuth header.
    Log("opening WinHTTP session to api.trello.com:443");

    HINTERNET hSession = WinHttpOpen(L"TrelloAgent/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        LogWinErr("WinHttpOpen");
        return false;
    }

    HINTERNET hConnect = WinHttpConnect(hSession, L"api.trello.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) {
        LogWinErr("WinHttpConnect(api.trello.com)");
        WinHttpCloseHandle(hSession);
        return false;
    }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        LogWinErr("WinHttpOpenRequest(Trello GET)");
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy))) {
        LogWinErr("WinHttpSetOption(REDIRECT_POLICY_NEVER)");
    } else {
        Log("disabled auto-redirect (expect 302/307 to S3)");
    }

    std::wstring authHeader = TrelloOAuthHeader(apiKey, apiToken);
    Log("sending Trello request with Authorization header");
    if (!WinHttpSendRequest(hRequest, authHeader.c_str(), (DWORD)-1, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, NULL)) {
        LogWinErr("WinHttpSendRequest/ReceiveResponse(Trello)");
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD statusCode = 0;
    DWORD dwSize = sizeof(statusCode);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &dwSize, WINHTTP_NO_HEADER_INDEX);
    Log("Trello status code: " + std::to_string(statusCode));

    if (statusCode == 200) {
        bool ok = StreamResponseToHandle(hRequest, hOutFile, outBytesWritten);
        if (ok) Log("success");
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return ok;
    }

    if (statusCode != 302 && statusCode != 307) {
        std::string errBody;
        DWORD bytesRead = 0;
        char buffer[4096];
        while (WinHttpReadData(hRequest, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0)
            errBody.append(buffer, bytesRead);
        if (!errBody.empty())
            Log("Trello error body: " + errBody);
        Log("FAIL: expected 200/302/307 (auth header, card id, or path is wrong)");
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD locSize = 0;
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, NULL, &locSize, WINHTTP_NO_HEADER_INDEX);
    if (locSize < sizeof(wchar_t))
        locSize = 8192 * sizeof(wchar_t);
    std::vector<wchar_t> locationBuffer(locSize / sizeof(wchar_t) + 1, 0);
    DWORD locBufBytes = (DWORD)(locationBuffer.size() * sizeof(wchar_t));
    if (!WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                             locationBuffer.data(), &locBufBytes, WINHTTP_NO_HEADER_INDEX)) {
        LogWinErr("WinHttpQueryHeaders(Location)");
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }
    Log("Location: " + ToNarrow(locationBuffer.data()));

    URL_COMPONENTS urlComp{};
    urlComp.dwStructSize = sizeof(URL_COMPONENTS);
    wchar_t hostName[256] = {0};
    wchar_t urlPath[4096] = {0};
    wchar_t extraInfo[4096] = {0};
    urlComp.lpszHostName = hostName;
    urlComp.dwHostNameLength = sizeof(hostName) / sizeof(wchar_t);
    urlComp.lpszUrlPath = urlPath;
    urlComp.dwUrlPathLength = sizeof(urlPath) / sizeof(wchar_t);
    urlComp.lpszExtraInfo = extraInfo;
    urlComp.dwExtraInfoLength = sizeof(extraInfo) / sizeof(wchar_t);

    if (!WinHttpCrackUrl(locationBuffer.data(), 0, 0, &urlComp)) {
        LogWinErr("WinHttpCrackUrl");
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }
    INTERNET_PORT s3Port = urlComp.nPort ? urlComp.nPort : INTERNET_DEFAULT_HTTPS_PORT;
    std::wstring s3Path = std::wstring(urlPath) + extraInfo;
    Log("S3 host: " + ToNarrow(hostName) + " port=" + std::to_string(s3Port));
    Log("S3 path: " + ToNarrow(s3Path));

    Log("connecting to S3");
    HINTERNET hS3Connect = WinHttpConnect(hSession, hostName, s3Port, 0);
    if (!hS3Connect) {
        LogWinErr("WinHttpConnect(S3)");
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD s3Flags = (urlComp.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hS3Request = WinHttpOpenRequest(hS3Connect, L"GET", s3Path.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, s3Flags);
    if (!hS3Request) {
        LogWinErr("WinHttpOpenRequest(S3 GET)");
        WinHttpCloseHandle(hS3Connect);
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    Log("sending S3 request");
    if (WinHttpSendRequest(hS3Request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hS3Request, NULL)) {

        dwSize = sizeof(statusCode);
        WinHttpQueryHeaders(hS3Request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &dwSize, WINHTTP_NO_HEADER_INDEX);
        Log("S3 status code: " + std::to_string(statusCode));

        if (statusCode == 200) {
            bool ok = StreamResponseToHandle(hS3Request, hOutFile, outBytesWritten);
            if (ok) Log("success");
            WinHttpCloseHandle(hS3Request);
            WinHttpCloseHandle(hS3Connect);
            WinHttpCloseHandle(hRequest);
            WinHttpCloseHandle(hConnect);
            WinHttpCloseHandle(hSession);
            return ok;
        }
        Log("FAIL: S3 did not return 200");
    } else {
        LogWinErr("WinHttpSendRequest/ReceiveResponse(S3)");
    }

    Log("download failed");
    WinHttpCloseHandle(hS3Request);
    WinHttpCloseHandle(hS3Connect);
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return false;
}

bool DownloadCardFile(const std::string& cardId,
                      const std::string& apiKey,
                      const std::string& apiToken,
                      const std::string& localSavePath) {
    if (cardId.empty()) {
        Log("FAIL: card id is empty");
        return false;
    }

    std::string attQuery = "/1/cards/" + cardId +
                           "/attachments?fields=id,name,bytes,url&key=" + apiKey +
                           "&token=" + apiToken;
    Log("listing attachments on card " + cardId);
    std::string attJson = HttpGet(L"api.trello.com", ToWide(attQuery));
    if (attJson.empty()) {
        Log("FAIL: could not list attachments");
        return false;
    }

    std::vector<AttachmentInfo> attachments;
    if (!ParseAttachments(attJson, attachments)) {
        Log("FAIL: no attachments on card");
        return false;
    }
    Log("found " + std::to_string(attachments.size()) + " attachment(s)");

    std::string descQuery = "/1/cards/" + cardId + "?fields=desc&key=" + apiKey + "&token=" + apiToken;
    std::string cardJson = HttpGet(L"api.trello.com", ToWide(descQuery));
    std::string desc = JsonExtractString(cardJson, "desc");

    std::string manifestName;
    uint64_t manifestTotal = 0;
    uint64_t manifestChunk = 0;
    int manifestParts = 0;
    bool hasManifest = ParseManifest(desc, manifestName, manifestTotal, manifestChunk, manifestParts);
    if (hasManifest) {
        Log("manifest: originalName=" + manifestName +
            " totalBytes=" + std::to_string(manifestTotal) +
            " chunkBytes=" + std::to_string(manifestChunk) +
            " parts=" + std::to_string(manifestParts));
    }

    struct PartRef {
        int index = 0;
        int total = 0;
        AttachmentInfo att;
    };
    std::vector<PartRef> parts;
    for (const auto& a : attachments) {
        PartName pn;
        if (!ParsePartName(a.name, pn))
            continue;
        if (hasManifest && pn.original != manifestName)
            continue;
        parts.push_back({pn.index, pn.total, a});
    }

    std::vector<AttachmentInfo> ordered;
    std::string originalName;

    if (parts.empty() && hasManifest && manifestParts > 1) {
        Log("FAIL: manifest says " + std::to_string(manifestParts) +
            " parts but no .partNNNofMMM attachment names were found");
        return false;
    }

    if (!parts.empty()) {
        std::sort(parts.begin(), parts.end(),
                  [](const PartRef& a, const PartRef& b) { return a.index < b.index; });
        int expectedTotal = parts[0].total;
        originalName = parts[0].att.name;
        PartName firstPn;
        if (ParsePartName(parts[0].att.name, firstPn))
            originalName = firstPn.original;

        if ((int)parts.size() != expectedTotal) {
            Log("FAIL: expected " + std::to_string(expectedTotal) +
                " parts, found " + std::to_string(parts.size()));
            return false;
        }
        for (int i = 0; i < expectedTotal; ++i) {
            if (parts[i].index != i + 1 || parts[i].total != expectedTotal) {
                Log("FAIL: missing or mismatched part " + std::to_string(i + 1) +
                    " of " + std::to_string(expectedTotal));
                return false;
            }
            ordered.push_back(parts[i].att);
        }
        if (hasManifest && manifestParts != expectedTotal) {
            Log("FAIL: manifest part count (" + std::to_string(manifestParts) +
                ") does not match attachment names (" + std::to_string(expectedTotal) + ")");
            return false;
        }
    } else {
        for (const auto& a : attachments) {
            if (a.name == "_manifest.json") continue;
            ordered.push_back(a);
            originalName = a.name;
            break;
        }
        if (ordered.empty()) {
            Log("FAIL: no file attachment found");
            return false;
        }
    }

    std::wstring wKey = ToWide(apiKey);
    std::wstring wTok = ToWide(apiToken);
    uint64_t totalWritten = 0;

    // Write to a .tmp name first. Reopening a growing .exe between parts often fails
    // because Defender/AV takes a lock on it after the PE header is on disk.
    std::string tempPath = localSavePath + ".download.tmp";
    Log("writing parts to: " + tempPath);
    HANDLE hOutFile = CreateFileA(tempPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                                  NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hOutFile == INVALID_HANDLE_VALUE) {
        LogWinErr("CreateFileA(temp output)");
        return false;
    }

    bool downloadOk = true;
    for (size_t i = 0; i < ordered.size(); ++i) {
        std::string dlPath = "/1/cards/" + cardId + "/attachments/" + ordered[i].id +
                             "/download/" + UrlEncodePathSegment(ordered[i].name);
        uint64_t wrote = 0;
        Log("downloading " + std::to_string(i + 1) + "/" + std::to_string(ordered.size()) +
            ": " + ordered[i].name);
        if (!DownloadTrelloAttachment(ToWide(dlPath), wKey, wTok, hOutFile, &wrote)) {
            Log("FAIL: download failed for " + ordered[i].name);
            downloadOk = false;
            break;
        }
        totalWritten += wrote;
        if (i + 1 < ordered.size())
            Sleep(150);
    }

    CloseHandle(hOutFile);
    if (!downloadOk) {
        DeleteFileA(tempPath.c_str());
        return false;
    }

    if (hasManifest && manifestTotal > 0 && totalWritten != manifestTotal) {
        Log("FAIL: size mismatch: wrote " + std::to_string(totalWritten) +
            " expected " + std::to_string(manifestTotal));
        DeleteFileA(tempPath.c_str());
        return false;
    }

    DeleteFileA(localSavePath.c_str());
    if (!MoveFileA(tempPath.c_str(), localSavePath.c_str())) {
        LogWinErr("MoveFileA(temp -> final)");
        Log("assembled file left at: " + tempPath);
        return false;
    }

    Log("reassembled " + std::to_string(totalWritten) + " bytes as " + originalName);
    return true;
}

int main() {
    std::string cardId = "6a885e0451d37aa3b0f2bfab"; // set to the Card ID printed by test.exe
    std::string localSavePath = "C:\\Users\\abdul\\Downloads\\projects\\VirtualBox-7.2.12-174389-Win.exe";
    std::string apiKey = API_KEY;
    std::string apiToken = TOKEN;

    if (cardId.empty()) {
        Log("set cardId in main() to the Card ID printed by test.exe");
        return 1;
    }

    Log("main: downloading and joining card attachments");
    bool ok = DownloadCardFile(cardId, apiKey, apiToken, localSavePath);
    Log(ok ? "main: finished OK" : "main: finished FAILED");
    return ok ? 0 : 1;
}
