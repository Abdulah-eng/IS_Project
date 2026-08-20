#include <windows.h>
#include <winhttp.h>
#include <iostream>
#include <string>
#include <vector>
#include <cstdint>
#include "../trello/config.h"

#define TRELLO_ATTACHMENT_MAX_BYTES (10 * 1024 * 1024) // 10 MB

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

// 2. File Reading Helper Definitions
struct FileReadResult {
    bool ok = false;
    std::string error;
    std::vector<uint8_t> data;
    std::string fileName;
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

// This helper function uses low-level Windows API calls to safely read a local file into memory as a raw byte array (std::vector<uint8_t>) before passing it to the multipart upload function.
static FileReadResult ReadLocalFile(const std::string& path) {
    FileReadResult result;
    std::string filePath = TrimPath(path);
    if (filePath.empty()) {
        result.error = "Empty file path.";
        return result;
    }

    // GetFileAttributesA: Retrieves the file attributes (e.g., size, creation time) for the specified file.
    // checks if the file exists and is not a directory.
    DWORD attrs = GetFileAttributesA(filePath.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        result.error = "File not found. Error: " + std::to_string(GetLastError());
        return result;
    }
    if (attrs & FILE_ATTRIBUTE_DIRECTORY) {
        result.error = "Path is a directory, not a file.";
        return result;
    }

    // Calls CreateFileA with GENERIC_READ and FILE_SHARE_READ mode. This opens a read-only lock on the file, allowing other applications to read it simultaneously while preventing write operations during reading.
    HANDLE hFile = CreateFileA(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                               NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        result.error = "Cannot open file. Error: " + std::to_string(GetLastError());
        return result;
    }

    // GetFileSizeEx: Retrieves the size of the file in bytes.
    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(hFile, &fileSize) || fileSize.QuadPart <= 0) {
        CloseHandle(hFile);
        result.error = "File is empty or size query failed.";
        return result;
    }
    // Checks if the file size exceeds the maximum allowed size for Trello attachments (10 MB).
    if ((uint64_t)fileSize.QuadPart > TRELLO_ATTACHMENT_MAX_BYTES) {
        CloseHandle(hFile);
        result.error = "File too large (max 10 MB for Trello attachments).";
        return result;
    }

    // Buffer Allocation: Pre-allocates memory using result.data.resize(...) to prevent dynamic memory reallocation during read.
    result.data.resize((size_t)fileSize.QuadPart);

    // Direct Memory Read: Uses ReadFile to write raw bytes directly off the disk into the contiguous vector buffer via result.data.data().
    DWORD bytesRead = 0;
    if (!ReadFile(hFile, result.data.data(), (DWORD)result.data.size(), &bytesRead, NULL) ||
        bytesRead != result.data.size()) {
        CloseHandle(hFile);
        result.error = "Failed to read file. Error: " + std::to_string(GetLastError());
        result.data.clear();
        return result;
    }
    // Resource Release: Calls CloseHandle(hFile) to free OS file locks immediately after reading.
    CloseHandle(hFile);

    // Filename Extraction: Converts full file paths (e.g., C:\docs\report.pdf) into just the base name (report.pdf) via BaseName().
    result.fileName = BaseName(filePath);
    result.ok = true;
    return result;
}

// 3. HTTP Multipart Implementation
std::string HttpPostMultipart(const wchar_t* server, const wchar_t* path,
    const std::string& fieldName,
    const std::string& fileName,
    const std::vector<uint8_t>& data) {
    
    // const std::string boundary: Creates the static delimiter string used to isolate the file payload.
    const std::string boundary = "----TrelloAgentBoundary7MA4YWxkTrZu0gW";

    // headerPart: Constructs the metadata header. Notice the -- prepended to boundary, the Content-Disposition containing fieldName and fileName, and the mandatory \r\n\r\n (double CRLF) at the end, which signals to the server that metadata is done and raw file bytes begin immediately next.
    std::string headerPart =
    "--" + boundary + "\r\n"
    "Content-Disposition: form-data; name=\"" + fieldName +
    "\"; filename=\"" + fileName + "\"\r\n"
    "Content-Type: application/octet-stream\r\n\r\n";
    // footerPart: Defines \r\n-- + boundary + --\r\n. The trailing -- appended to the boundary signals the final closing boundary of the entire HTTP request body.
    std::string footerPart = "\r\n--" + boundary + "--\r\n";

    // std::vector<char> body: Allocates a single, contiguous byte array in RAM to hold the entire payload.
    std::vector<char> body;

    // body.reserve(...): Pre-allocates memory to prevent memory reallocations while handling large files.
    body.reserve(headerPart.size() + data.size() + footerPart.size());

    // body.insert(...): Sequentially joins three distinct byte sections into one stream: Header text (headerPart), Raw binary bytes (data), Termination footer text (footerPart)
    body.insert(body.end(), headerPart.begin(), headerPart.end());
    body.insert(body.end(), data.begin(), data.end());
    body.insert(body.end(), footerPart.begin(), footerPart.end());

    // WinHttpOpen & WinHttpConnect: Initializes the Windows HTTP stack and opens a TCP socket to the Trello server over default HTTPS port 443.
    WinHttpHandle session = WinHttpOpen(L"TrelloAgent/1.0",
                WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                WINHTTP_NO_PROXY_NAME,
                WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return "";

    WinHttpHandle connect = WinHttpConnect(session, server, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) return "";

    // WinHttpOpenRequest: Sets up an HTTP POST method with the WINHTTP_FLAG_SECURE flag enabled for TLS/SSL encryption.
    WinHttpHandle request = WinHttpOpenRequest(connect, L"POST", path,
                        NULL, WINHTTP_NO_REFERER,
                        WINHTTP_DEFAULT_ACCEPT_TYPES,
                        WINHTTP_FLAG_SECURE);
    if (!request) return "";

    // contentType: Formats the outer HTTP request header: Content-Type: multipart/form-data; boundary=.... 
    // This informs Trello's server parser which boundary string to scan for when splitting the incoming stream.
    std::wstring contentType = L"Content-Type: multipart/form-data; boundary=" +
    std::wstring(boundary.begin(), boundary.end()) + L"\r\n";

    // WinHttpSendRequest: Writes the outer Content-Type header and flushes the entire binary body buffer directly down the socket in a single request.
    if (!WinHttpSendRequest(request, contentType.c_str(), -1,
    body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) ||
    !WinHttpReceiveResponse(request, NULL))
    return "";

    // WinHttpReceiveResponse & WinHttpReadData: Waits for Trello's response and loops to read the incoming stream into a buffer, returning the JSON response containing the newly created attachment ID.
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

std::string CreateTrelloCard(const std::string& listId, const std::string& cardName) {
    std::string escapedName = JsonEscape(cardName);
    std::string jsonBody = "{\"name\":\"" + escapedName + "\",\"idList\":\"" + listId + "\"}";
    std::string urlPath = "/1/cards?key=" + API_KEY + "&token=" + TOKEN;
    std::wstring wUrlPath(urlPath.begin(), urlPath.end());
    std::string resp = HttpPost(L"api.trello.com", wUrlPath.c_str(), jsonBody);
    return JsonExtractString(resp, "id");
}


// 5. Orchestration Function
// This orchestration function acts as the high-level entry point that connects the disk reader (ReadLocalFile) and network builder (HttpPostMultipart) into a complete end-to-end service.
bool UploadFileToTrello(const std::string& filePath,
                       const std::string& cardId,
                       const std::string& apiKey,
                       const std::string& apiToken,
                       std::string& outAttachUrl,   
                       std::string& outErrorMessage) 
{
    // File Read: Calls ReadLocalFile to safely read the file from disk into memory as a raw byte array (std::vector<uint8_t>).
    FileReadResult fileRes = ReadLocalFile(filePath);
    if (!fileRes.ok) {
        outErrorMessage = "File Read Failed: " + fileRes.error;
        return false;
    }

    // Server & Path Construction: Constructs the full HTTP request URL using the card ID and API credentials.
    std::wstring wServer = L"api.trello.com";
    std::wstring wPath   = L"/1/cards/" + StringToWString(cardId) + 
                           L"/attachments?key=" + StringToWString(apiKey) + 
                           L"&token=" + StringToWString(apiToken);

    // Multipart Upload: Calls HttpPostMultipart to send the file data over HTTP as a single, contiguous stream.
    std::string jsonResponse = HttpPostMultipart(
        wServer.c_str(),
        wPath.c_str(),
        "file",
        fileRes.fileName,
        fileRes.data
    );

    // Error Handling: Checks if the response is empty and returns an error message if it is.
    if (jsonResponse.empty()) {
        outErrorMessage = "WinHTTP POST request failed or returned empty response.";
        return false;
    }

    // URL Extraction: Parses the JSON response to extract the attachment URL using ExtractUrlFromJson.
    if (!ExtractUrlFromJson(jsonResponse, outAttachUrl)) {
        outErrorMessage = "Failed to parse URL from response: " + jsonResponse;
        return false;
    }

    // Update Card Description with the attachment URL
    std::string newDescription = "Attachment: " + outAttachUrl;
    if (!UpdateCardDescription(cardId, apiKey, apiToken, newDescription)) {
        outErrorMessage = "File uploaded successfully, but failed to update card description.";
        return false;
    }

    return true;
}

// 6. Application Entry Point
int main() {
    std::string filePath = "C:\\Users\\abdul\\Downloads\\User Manual.docx";
    std::string listId   = "6a8691ca5956e974af31a712";
    std::string apiKey   = "a2375382ce03d69998c5f008cea2d7fa";
    std::string apiToken = "ATTA2fca34e54d2c1c8c415d35b806fd182c0ac1f2b5f92e555c4f0c53b3df5c75e4B1BBAEDA";

    std::string outUrl;
    std::string outError;
    std::string cardId;

    std::cout << "Uploading file..." << std::endl;

    cardId = CreateTrelloCard(listId, "Test Card");

    if (UploadFileToTrello(filePath, cardId, apiKey, apiToken, outUrl, outError)) {
        std::cout << "Success! Attachment URL: " << outUrl << std::endl;
    } else {
        std::cout << "Error: " << outError << std::endl;
    }

    return 0;
}