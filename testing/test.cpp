#include <windows.h>
#include <winhttp.h>
#include <iostream>
#include <string>
#include <vector>
#include <cstdint>
#include <cstdio>
#if __has_include("../trello/config.h")
#include "../trello/config.h"
#else
inline const std::string API_KEY = "a2375382ce03d69998c5f008cea2d7fa";
inline const std::string TOKEN   = "ATTA2fca34e54d2c1c8c415d35b806fd182c0ac1f2b5f92e555c4f0c53b3df5c75e4B1BBAEDA";
#endif

#ifndef TRELLO_ATTACHMENT_MAX_BYTES
#define TRELLO_ATTACHMENT_MAX_BYTES (10 * 1024 * 1024) // 10 MB per Trello attachment
#endif
static const uint64_t TRELLO_CHUNK_BYTES = (uint64_t)TRELLO_ATTACHMENT_MAX_BYTES - (64ull * 1024);

// step 2: compile the test.cpp file
// cl.exe /EHsc /std:c++17 test.cpp /link winhttp.lib

// step 3: run the test.exe file
// test.exe


// Link WinHTTP library automatically in MSVC
#pragma comment(lib, "winhttp.lib")

// 1. RAII Wrapper for WinHTTP handles
class WinHttpHandle {
    HINTERNET handle = NULL;
public:
    WinHttpHandle(HINTERNET h = NULL) : handle(h) {}
    ~WinHttpHandle() { if (handle) WinHttpCloseHandle(handle); }
    operator HINTERNET() const { return handle; }
    bool operator!() const { return handle == NULL; }
};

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

std::string HttpDelete(const wchar_t* server, const wchar_t* path) {
    WinHttpHandle session = WinHttpOpen(L"TrelloAgent/1.0",
                                        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                        WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return "";
    WinHttpHandle connect = WinHttpConnect(session, server, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) return "";
    WinHttpHandle request = WinHttpOpenRequest(connect, L"DELETE", path,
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

bool UpdateCardDescription(const std::string& cardId,
    const std::string& apiKey,
    const std::string& apiToken,
    const std::string& description)
{
        std::string escapedDesc = JsonEscape(description);
        std::string jsonBody = "{\"desc\":\"" + escapedDesc + "\"}";
        std::string urlPath = "/1/cards/" + cardId + "?key=" + apiKey + "&token=" + apiToken;
        std::wstring wUrlPath(urlPath.begin(), urlPath.end());
        std::string resp = HttpPut(L"api.trello.com", wUrlPath.c_str(), jsonBody);
        return !resp.empty();
}

static std::string TrimPath(const std::string& path) {
    size_t first = path.find_first_not_of(" \t\n\r\"'");
    if (first == std::string::npos) return "";
    size_t last = path.find_last_not_of(" \t\n\r\"'");
    return path.substr(first, (last - first + 1));
}

static std::string BaseName(const std::string& path) {
    size_t pos = path.find_last_of("/\\");
    if (pos == std::string::npos) return path;
    return path.substr(pos + 1);
}

static std::string Pad3(int n) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%03d", n);
    return buf;
}

static std::string MakePartFileName(const std::string& originalName, int index, int total) {
    if (total <= 1) return originalName;
    return originalName + ".part" + Pad3(index) + "of" + Pad3(total);
}

static std::string BuildManifest(const std::string& originalName, uint64_t totalBytes,
                                 uint64_t chunkBytes, int parts) {
    return std::string("TRELLO_FILE_MANIFEST:") +
           "{\"originalName\":\"" + JsonEscape(originalName) +
           "\",\"totalBytes\":" + std::to_string(totalBytes) +
           ",\"chunkBytes\":" + std::to_string(chunkBytes) +
           ",\"parts\":" + std::to_string(parts) + "}";
}

// 2. File Reading Helper Definitions
struct FileInfo {
    bool ok = false;
    std::string error;
    std::string path;
    std::string fileName;
    uint64_t size = 0;
};

struct FileReadResult {
    bool ok = false;
    std::string error;
    std::vector<uint8_t> data;
    std::string fileName;
};

static FileInfo GetLocalFileInfo(const std::string& path) {
    FileInfo result;
    std::string filePath = TrimPath(path);
    if (filePath.empty()) {
        result.error = "Empty file path.";
        return result;
    }

    DWORD attrs = GetFileAttributesA(filePath.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        result.error = "File not found. Error: " + std::to_string(GetLastError());
        return result;
    }
    if (attrs & FILE_ATTRIBUTE_DIRECTORY) {
        result.error = "Path is a directory, not a file.";
        return result;
    }

    HANDLE hFile = CreateFileA(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                               NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        result.error = "Cannot open file. Error: " + std::to_string(GetLastError());
        return result;
    }

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(hFile, &fileSize) || fileSize.QuadPart <= 0) {
        CloseHandle(hFile);
        result.error = "File is empty or size query failed.";
        return result;
    }
    CloseHandle(hFile);

    result.path = filePath;
    result.fileName = BaseName(filePath);
    result.size = (uint64_t)fileSize.QuadPart;
    result.ok = true;
    return result;
}

static FileReadResult ReadLocalFileChunk(const std::string& path, uint64_t offset, DWORD length) {
    FileReadResult result;
    if (length == 0) {
        result.error = "Requested chunk length is 0.";
        return result;
    }

    HANDLE hFile = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                               NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        result.error = "Cannot open file. Error: " + std::to_string(GetLastError());
        return result;
    }

    LARGE_INTEGER li{};
    li.QuadPart = (LONGLONG)offset;
    if (!SetFilePointerEx(hFile, li, NULL, FILE_BEGIN)) {
        CloseHandle(hFile);
        result.error = "Seek failed. Error: " + std::to_string(GetLastError());
        return result;
    }

    result.data.resize(length);
    DWORD bytesRead = 0;
    if (!ReadFile(hFile, result.data.data(), length, &bytesRead, NULL) || bytesRead != length) {
        CloseHandle(hFile);
        result.error = "Failed to read chunk. Error: " + std::to_string(GetLastError());
        result.data.clear();
        return result;
    }
    CloseHandle(hFile);

    result.fileName = BaseName(path);
    result.ok = true;
    return result;
}

// 3. HTTP Multipart Implementation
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

// 4. String & Parsing Helpers
static std::wstring StringToWString(const std::string& str) {
    if (str.empty()) return L"";
    int sizeNeeded = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.size(), NULL, 0);
    std::wstring wstrTo(sizeNeeded, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.size(), &wstrTo[0], sizeNeeded);
    return wstrTo;
}

static bool ExtractUrlFromJson(const std::string& json, std::string& outUrl) {
    std::string key = "\"url\":\"";
    size_t startPos = json.find(key);
    if (startPos == std::string::npos) return false;

    startPos += key.length();
    size_t endPos = json.find("\"", startPos);
    if (endPos == std::string::npos) return false;

    outUrl = json.substr(startPos, endPos - startPos);
    return true;
}

static void DeleteUploadedAttachments(const std::string& cardId,
                                      const std::string& apiKey,
                                      const std::string& apiToken,
                                      const std::vector<std::string>& attachmentIds) {
    for (const std::string& id : attachmentIds) {
        if (id.empty()) continue;
        std::string urlPath = "/1/cards/" + cardId + "/attachments/" + id +
                              "?key=" + apiKey + "&token=" + apiToken;
        std::wstring wUrlPath = StringToWString(urlPath);
        HttpDelete(L"api.trello.com", wUrlPath.c_str());
    }
}

std::string CreateTrelloCard(const std::string& listId, const std::string& cardName) {
    std::string escapedName = JsonEscape(cardName);
    std::string jsonBody = "{\"name\":\"" + escapedName + "\",\"idList\":\"" + listId + "\"}";
    std::string urlPath = "/1/cards?key=" + API_KEY + "&token=" + TOKEN;
    std::wstring wUrlPath(urlPath.begin(), urlPath.end());
    std::string resp = HttpPost(L"api.trello.com", wUrlPath.c_str(), jsonBody);
    return JsonExtractString(resp, "id");
}


// 5. Orchestration Function
bool UploadFileToTrello(const std::string& filePath,
                       const std::string& cardId,
                       const std::string& apiKey,
                       const std::string& apiToken,
                       std::string& outAttachUrl,
                       std::string& outErrorMessage)
{
    FileInfo info = GetLocalFileInfo(filePath);
    if (!info.ok) {
        outErrorMessage = "File Read Failed: " + info.error;
        return false;
    }

    const uint64_t chunkSize = TRELLO_CHUNK_BYTES;
    int totalParts = (int)((info.size + chunkSize - 1) / chunkSize);
    if (totalParts < 1) {
        outErrorMessage = "Invalid part count.";
        return false;
    }

    std::wstring wServer = L"api.trello.com";
    std::wstring wPath   = L"/1/cards/" + StringToWString(cardId) +
                           L"/attachments?key=" + StringToWString(apiKey) +
                           L"&token=" + StringToWString(apiToken);

    std::vector<std::string> uploadedIds;
    std::string firstUrl;

    for (int i = 1; i <= totalParts; ++i) {
        uint64_t offset = (uint64_t)(i - 1) * chunkSize;
        uint64_t remaining = info.size - offset;
        DWORD thisLen = (DWORD)((remaining > chunkSize) ? chunkSize : remaining);

        FileReadResult chunk = ReadLocalFileChunk(info.path, offset, thisLen);
        if (!chunk.ok) {
            DeleteUploadedAttachments(cardId, apiKey, apiToken, uploadedIds);
            outErrorMessage = "Failed to read part " + std::to_string(i) + " of " +
                              std::to_string(totalParts) + ": " + chunk.error;
            return false;
        }

        std::string partName = MakePartFileName(info.fileName, i, totalParts);
        std::cout << "Uploading part " << i << "/" << totalParts
                  << " (" << partName << ", " << thisLen << " bytes)" << std::endl;

        std::string jsonResponse = HttpPostMultipart(
            wServer.c_str(),
            wPath.c_str(),
            "file",
            partName,
            chunk.data
        );

        if (jsonResponse.empty()) {
            DeleteUploadedAttachments(cardId, apiKey, apiToken, uploadedIds);
            outErrorMessage = "WinHTTP POST failed on part " + std::to_string(i) +
                              " of " + std::to_string(totalParts) + ".";
            return false;
        }

        std::string attachUrl;
        if (!ExtractUrlFromJson(jsonResponse, attachUrl)) {
            DeleteUploadedAttachments(cardId, apiKey, apiToken, uploadedIds);
            outErrorMessage = "Failed to parse URL from part " + std::to_string(i) +
                              " response: " + jsonResponse;
            return false;
        }
        if (firstUrl.empty()) firstUrl = attachUrl;

        std::string attachId = JsonExtractString(jsonResponse, "id");
        if (!attachId.empty())
            uploadedIds.push_back(attachId);

        if (i < totalParts)
            Sleep(150);
    }

    outAttachUrl = firstUrl;

    std::string manifest = BuildManifest(info.fileName, info.size, chunkSize, totalParts);
    if (!UpdateCardDescription(cardId, apiKey, apiToken, manifest)) {
        outErrorMessage = "Parts uploaded, but failed to write manifest to card description.";
        return false;
    }

    return true;
}

// 6. Application Entry Point
int main() {
    std::string filePath = "C:\\Users\\abdul\\Downloads\\VirtualBox-7.2.12-174389-Win.exe";
    std::string listId   = "6a8691ca5956e974af31a712";
    std::string apiKey   = API_KEY;
    std::string apiToken = TOKEN;

    std::string outUrl;
    std::string outError;
    std::string cardId;

    std::cout << "Uploading file..." << std::endl;

    cardId = CreateTrelloCard(listId, "Test Card");
    if (cardId.empty()) {
        std::cout << "Error: failed to create Trello card." << std::endl;
        return 1;
    }
    std::cout << "Card ID: " << cardId << std::endl;

    if (UploadFileToTrello(filePath, cardId, apiKey, apiToken, outUrl, outError)) {
        std::cout << "Success! First attachment URL: " << outUrl << std::endl;
        std::cout << "Use this Card ID with download.exe to reassemble the file." << std::endl;
    } else {
        std::cout << "Error: " << outError << std::endl;
        return 1;
    }

    return 0;
}
