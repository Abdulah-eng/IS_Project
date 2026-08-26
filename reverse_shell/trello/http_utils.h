#pragma once
#include <windows.h>
#include <winhttp.h>
#include <string>
#include <vector>
#include <cstdint>
#include <ctime>

#pragma comment(lib, "winhttp.lib")

// RAII wrapper for HINTERNET handles.
struct WinHttpHandle {
    HINTERNET handle = NULL;
    WinHttpHandle(HINTERNET h = NULL) : handle(h) {}
    ~WinHttpHandle() { if (handle) WinHttpCloseHandle(handle); }
    operator HINTERNET() { return handle; }
};

std::string HttpGet(const wchar_t* server, const wchar_t* path);
std::string HttpPost(const wchar_t* server, const wchar_t* path, const std::string& body = "");
std::string HttpPut(const wchar_t* server, const wchar_t* path, const std::string& body);
bool        HttpDelete(const wchar_t* server, const wchar_t* path);
std::string HttpPostMultipart(const wchar_t* server, const wchar_t* path,
                              const std::string& fieldName,
                              const std::string& fileName,
                              const std::vector<uint8_t>& data);

std::string UnescapeJson(const std::string& s);
std::string JsonEscape(const std::string& s);
std::string JsonExtractString(const std::string& json, const std::string& key);
uint64_t    JsonExtractUint64(const std::string& json, const std::string& key);
std::vector<std::string> JsonExtractArrayStrings(const std::string& json, const std::string& key);

time_t      ParseTrelloDate(const std::string& dateStr);
std::string FormatUtcTime(time_t value);
