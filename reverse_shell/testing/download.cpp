#include <windows.h>
#include <winhttp.h>
#include <iostream>
#include <string>
#include <vector>
#include <cstdint>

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

// 2. String Conversion Helper
static std::wstring StringToWString(const std::string& str) {
    if (str.empty()) return L"";
    int sizeNeeded = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.size(), NULL, 0);
    std::wstring wstrTo(sizeNeeded, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.size(), &wstrTo[0], sizeNeeded);
    return wstrTo;
}

static void LogLastError(const char* where) {
    DWORD err = GetLastError();
    std::cerr << "[winhttp] " << where << " failed. GetLastError=" << err << std::endl;
}

// 3. Win32 Binary File Saver
static bool WriteLocalFile(const std::string& filePath, const std::vector<uint8_t>& data) {
    HANDLE hFile = CreateFileA(filePath.c_str(), GENERIC_WRITE, 0, NULL,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    DWORD bytesWritten = 0;
    BOOL success = WriteFile(hFile, data.data(), (DWORD)data.size(), &bytesWritten, NULL);
    CloseHandle(hFile);

    return success && (bytesWritten == data.size());
}

// 4. Low-Level HTTP GET Binary Stream Processor
static bool HttpGetBinary(const std::wstring& host,
                           const std::wstring& path,
                           std::vector<uint8_t>& outData,
                           std::string& outErrorMessage) {
    outData.clear();
    outErrorMessage.clear();

    WinHttpHandle session = WinHttpOpen(L"TrelloAgent/1.0",
                                        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                        WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        LogLastError("WinHttpOpen");
        outErrorMessage = "WinHttpOpen failed.";
        return false;
    }

    // Enable automatic HTTP 301/302 redirect handling for CDN links
    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    if (!WinHttpSetOption(session, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy))) {
        LogLastError("WinHttpSetOption(WINHTTP_OPTION_REDIRECT_POLICY)");
        // Not fatal; proceed with default behavior.
    }

    WinHttpHandle connect = WinHttpConnect(session, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) {
        LogLastError("WinHttpConnect");
        outErrorMessage = "WinHttpConnect failed.";
        return false;
    }

    WinHttpHandle request = WinHttpOpenRequest(connect, L"GET", path.c_str(),
                                               NULL, WINHTTP_NO_REFERER,
                                               WINHTTP_DEFAULT_ACCEPT_TYPES,
                                               WINHTTP_FLAG_SECURE);
    if (!request) {
        LogLastError("WinHttpOpenRequest");
        outErrorMessage = "WinHttpOpenRequest failed.";
        return false;
    }

    if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, NULL))
    {
        LogLastError("WinHttpSendRequest/WinHttpReceiveResponse");
        outErrorMessage = "WinHttpSendRequest/ReceiveResponse failed.";
        return false;
    }

    DWORD statusCode = 0;
    DWORD statusCodeSize = sizeof(statusCode);
    if (!WinHttpQueryHeaders(request,
                              WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                              WINHTTP_HEADER_NAME_BY_INDEX,
                              &statusCode,
                              &statusCodeSize,
                              WINHTTP_NO_HEADER_INDEX))
    {
        LogLastError("WinHttpQueryHeaders(statusCode)");
        outErrorMessage = "WinHttpQueryHeaders(statusCode) failed.";
        return false;
    }

    if (statusCode != 200) {
        outErrorMessage = "HTTP GET returned non-200 statusCode=" + std::to_string(statusCode);

        // Try to read a small response snippet for diagnostics.
        DWORD bytesRead = 0;
        uint8_t buffer[512];
        std::string snippet;
        snippet.reserve(sizeof(buffer));

        if (WinHttpReadData(request, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
            snippet.assign(reinterpret_cast<const char*>(buffer),
                            reinterpret_cast<const char*>(buffer) + bytesRead);
        }

        std::cerr << "[winhttp] statusCode=" << statusCode << std::endl;
        if (!snippet.empty()) {
            std::cerr << "[winhttp] response snippet (first bytes): " << snippet << std::endl;
        }

        return false;
    }

    DWORD bytesRead = 0;
    uint8_t buffer[8192];
    while (WinHttpReadData(request, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
        outData.insert(outData.end(), buffer, buffer + bytesRead);
    }
    return true;
}

// Helper: Perform GET request to retrieve JSON string responses
static std::string HttpGetString(const std::wstring& host, const std::wstring& path) {
    WinHttpHandle session = WinHttpOpen(L"TrelloAgent/1.0",
                                        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                        WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return "";

    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(session, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

    WinHttpHandle connect = WinHttpConnect(session, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) return "";

    WinHttpHandle request = WinHttpOpenRequest(connect, L"GET", path.c_str(),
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
    while (WinHttpReadData(request, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
        response.append(buffer, bytesRead);
    }
    return response;
}

// 5. JSON Helpers (minimal extraction used by this file)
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

// 6. Download a Trello attachment as bytes to disk
bool DownloadTrelloAttachment(const std::string& attachmentUrl,
                              const std::string& apiKey,
                              const std::string& apiToken,
                              const std::string& destinationPath,
                              std::string& outErrorMessage)
{
    // Append authentication query parameters if missing
    std::string fullUrl = attachmentUrl;
    if (fullUrl.find("key=") == std::string::npos) {
        char sep = (fullUrl.find('?') == std::string::npos) ? '?' : '&';
        fullUrl += sep + std::string("key=") + apiKey + "&token=" + apiToken;
    }

    std::wstring wUrl = StringToWString(fullUrl);

    // Parse URL components to isolate hostname and path (+ extra query parts)
    URL_COMPONENTS urlComp{};
    urlComp.dwStructSize = sizeof(urlComp);
    urlComp.dwHostNameLength = (DWORD)-1;
    urlComp.dwUrlPathLength = (DWORD)-1;
    urlComp.dwExtraInfoLength = (DWORD)-1;

    if (!WinHttpCrackUrl(wUrl.c_str(), (DWORD)wUrl.length(), 0, &urlComp)) {
        outErrorMessage = "Failed to parse target attachment URL.";
        return false;
    }

    std::wstring host(urlComp.lpszHostName, urlComp.dwHostNameLength);
    std::wstring path(urlComp.lpszUrlPath, urlComp.dwUrlPathLength + urlComp.dwExtraInfoLength);

    std::vector<uint8_t> fileData;
    std::string httpError;
    if (!HttpGetBinary(host, path, fileData, httpError)) {
        outErrorMessage = httpError.empty() ? "HTTP GET request failed." : httpError;
        return false;
    }

    if (!WriteLocalFile(destinationPath, fileData)) {
        outErrorMessage = "Failed to write downloaded payload to local disk path.";
        return false;
    }

    return true;
}

// Orchestration Function: Finds first card in list, inspects attachments, downloads if present
bool DownloadFirstAttachmentFromList(const std::string& listId,
                                     const std::string& apiKey,
                                     const std::string& apiToken,
                                     const std::string& destinationDirectory,
                                     std::string& outMessage)
{
    std::wstring wHost = L"api.trello.com";

    // Step 1: Fetch cards in the specified list
    std::wstring wCardsPath = L"/1/lists/" + StringToWString(listId) +
                              L"/cards?key=" + StringToWString(apiKey) +
                              L"&token=" + StringToWString(apiToken);

    std::string cardsJson = HttpGetString(wHost, wCardsPath);
    if (cardsJson.empty() || cardsJson == "[]") {
        outMessage = "List is empty or contains no cards.";
        return false;
    }

    // Extract first card's ID
    std::string cardId = JsonExtractString(cardsJson, "id");
    if (cardId.empty()) {
        outMessage = "Failed to parse card ID from the list response.";
        return false;
    }

    // Step 2: Fetch attachments for the first card
    std::wstring wAttachPath = L"/1/cards/" + StringToWString(cardId) +
                               L"/attachments?key=" + StringToWString(apiKey) +
                               L"&token=" + StringToWString(apiToken);

    std::string attachJson = HttpGetString(wHost, wAttachPath);
    if (attachJson.empty() || attachJson == "[]") {
        outMessage = "First card (ID: " + cardId + ") exists, but has no attachments.";
        return false;
    }

    // Extract attachment download URL and filename
    std::string attachUrl = JsonExtractString(attachJson, "url");
    std::string fileName  = JsonExtractString(attachJson, "name");

    if (attachUrl.empty()) {
        outMessage = "First card has attachment metadata, but missing a valid download URL.";
        return false;
    }

    // Fallback filename if empty
    if (fileName.empty()) {
        fileName = "downloaded_attachment.dat";
    }

    std::string destinationPath = destinationDirectory + "\\" + fileName;

    // Step 3: Download attachment byte stream
    std::string downloadErr;
    if (!DownloadTrelloAttachment(attachUrl, apiKey, apiToken, destinationPath, downloadErr)) {
        outMessage = "Attachment found, but download failed: " + downloadErr;
        return false;
    }

    outMessage = "Successfully downloaded '" + fileName + "' to " + destinationPath;
    return true;
}


int main() {
    std::string listId     = "6a6ca4a36f0fdda9c3e26595";
    std::string apiKey     = "a2375382ce03d69998c5f008cea2d7fa";
    std::string apiToken    = "ATTA2fca34e54d2c1c8c415d35b806fd182c0ac1f2b5f92e555c4f0c53b3df5c75e4B1BBAEDA";
    std::string downloadDir = "C:\\Users\\abdul\\Downloads";

    std::string resultMessage;

    if (DownloadFirstAttachmentFromList(listId, apiKey, apiToken, downloadDir, resultMessage)) {
        std::cout << "[SUCCESS] " << resultMessage << std::endl;
    } else {
        std::cout << "[INFO] " << resultMessage << std::endl;
    }

    return 0;
}