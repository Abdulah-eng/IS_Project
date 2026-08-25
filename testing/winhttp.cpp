// winhttp_get_example.cpp
// A complete, minimal WinHTTP GET request.
// Build:  cl winhttp.cpp Winhttp.lib
 
#include <windows.h>
#include <winhttp.h>
#include <iostream>
#include <string>
#include <vector>
 
#pragma comment(lib, "Winhttp.lib")
 
int main()
{
    HINTERNET hSession = nullptr;
    HINTERNET hConnect = nullptr;
    HINTERNET hRequest = nullptr;
 
    // Step 1: Open a session
    hSession = WinHttpOpen(
        L"MyFirstWinHttpApp/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
 
    if (!hSession) {
        std::cerr << "WinHttpOpen failed: " << GetLastError() << "\n";
        return 1;
    }
 
    // Step 2: Point at a server (no network traffic yet)
    hConnect = WinHttpConnect(
        hSession,
        L"httpbin.org",
        INTERNET_DEFAULT_HTTPS_PORT,
        0);
 
    if (!hConnect) {
        std::cerr << "WinHttpConnect failed: " << GetLastError() << "\n";
        WinHttpCloseHandle(hSession);
        return 1;
    }
 
    // Step 3: Describe the request (verb + path)
    hRequest = WinHttpOpenRequest(
        hConnect,
        L"GET",
        L"/get",
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE);   // use HTTPS
 
    if (!hRequest) {
        std::cerr << "WinHttpOpenRequest failed: " << GetLastError() << "\n";
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return 1;
    }
 
    // Step 4: Actually send it over the network
    BOOL ok = WinHttpSendRequest(
        hRequest,
        WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        WINHTTP_NO_REQUEST_DATA, 0,
        0, 0);
 
    // Step 5: Wait for the server's response headers
    if (ok) {
        ok = WinHttpReceiveResponse(hRequest, nullptr);
    }
 
    // Step 6: Read the response body in a loop
    std::string response;
    if (ok) {
        DWORD bytesAvailable = 0;
        do {
            bytesAvailable = 0;
            if (!WinHttpQueryDataAvailable(hRequest, &bytesAvailable)) break;
            if (bytesAvailable == 0) break;
 
            std::vector<char> buffer(bytesAvailable);
            DWORD bytesRead = 0;
            if (!WinHttpReadData(hRequest, buffer.data(), bytesAvailable, &bytesRead)) break;
 
            response.append(buffer.data(), bytesRead);
        } while (bytesAvailable > 0);
    }
 
    // Step 7: Always close handles, child first
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
 
    std::cout << "Response:\n" << response << "\n";
    return 0;
}
