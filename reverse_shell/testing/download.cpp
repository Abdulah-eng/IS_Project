#include <windows.h>
#include <winhttp.h>
#include <fstream>
#include <string>

// command to compile: g++ -std=c++17 download.cpp -o download.exe -lwinhttp

static std::wstring ToWide(const std::string& s) {
    return std::wstring(s.begin(), s.end());
}

bool DownloadTrelloAttachment(const std::string& path,
                              const std::string& apiKey,
                              const std::string& apiToken,
                              const std::string& localSavePath) {
    // 1. Append auth parameters to URL path
    std::wstring authPath = ToWide(path) + L"?key=" + ToWide(apiKey) + L"&token=" + ToWide(apiToken);

    HINTERNET hSession = WinHttpOpen(L"TrelloAgent/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return false;

    HINTERNET hConnect = WinHttpConnect(hSession, L"trello.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); return false; }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", authPath.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hRequest) { WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession); return false; }

    // 2. Configure WinHTTP to automatically follow S3 redirects
    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

    // 3. Send request
    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, NULL)) {
        WinHttpCloseHandle(hRequest); WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession);
        return false;
    }

    // 4. Stream binary data directly to file
    std::ofstream outFile(localSavePath, std::ios::binary);
    if (outFile.is_open()) {
        DWORD bytesRead = 0;
        char buffer[8192];
        while (WinHttpReadData(hRequest, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
            outFile.write(buffer, bytesRead);
        }
        outFile.close();
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return true;
}

int main(){
    std::string filePath = "C:\\Users\\abdul\\Downloads\\User Manual.docx";
    std::string listId   = "6a8691ca5956e974af31a712";
    std::string apiKey   = "a2375382ce03d69998c5f008cea2d7fa";
    std::string apiToken = "ATTA2fca34e54d2c1c8c415d35b806fd182c0ac1f2b5f92e555c4f0c53b3df5c75e4B1BBAEDA";
    std::string localSavePath = "C:\\Users\\abdul\\Downloads\\User Manual.docx";
    DownloadTrelloAttachment(filePath, apiKey, apiToken, localSavePath);
    return 0;
}