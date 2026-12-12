#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>

#include "Reporter.h"
#include "Utils.h"

#include <ctime>
#include <iostream>
#include <sstream>
#include <string>

#pragma comment(lib, "ws2_32.lib")

namespace {

std::string JsonEscape(const std::string& value) {
    std::ostringstream out;
    out << '"';
    for (char ch : value) {
        switch (ch) {
            case '"':
                out << "\\\"";
                break;
            case '\\':
                out << "\\\\";
                break;
            case '\b':
                out << "\\b";
                break;
            case '\f':
                out << "\\f";
                break;
            case '\n':
                out << "\\n";
                break;
            case '\r':
                out << "\\r";
                break;
            case '\t':
                out << "\\t";
                break;
            default:
                if (static_cast<unsigned char>(ch) < 0x20) {
                    out << "\\u" << std::hex << std::uppercase;
                    out.width(4);
                    out.fill('0');
                    out << static_cast<int>(static_cast<unsigned char>(ch)) << std::dec;
                } else {
                    out << ch;
                }
                break;
        }
    }
    out << '"';
    return out.str();
}

}  // namespace

Reporter::Reporter(std::string remote_ip, int remote_port)
    : remote_ip_(std::move(remote_ip)), remote_port_(remote_port) {}

std::string Reporter::BuildJson(const IPersistenceChecker& checker,
                                const std::wstring& payload_path,
                                const HealthSnapshot& health) const {
    std::ostringstream report;
    report << '{'
           << "\"timestamp\":" << std::time(nullptr) << ','
           << "\"technique\":" << JsonEscape(WideToUtf8(checker.TechniqueName())) << ','
           << "\"persistence_target\":" << JsonEscape(WideToUtf8(checker.PersistenceTarget()))
           << ','
           << "\"payload_path\":" << JsonEscape(WideToUtf8(payload_path)) << ','
           << "\"file_present\":" << (health.file_present ? "true" : "false") << ','
           << "\"process_alive\":" << (health.process_alive ? "true" : "false") << ','
           << "\"persistence_alive\":" << (health.persistence_alive ? "true" : "false") << '}';
    return report.str();
}

bool Reporter::Send(const std::string& json_str) const {
    WSADATA wsa_data{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        std::wcerr << L"WSAStartup failed\n";
        return false;
    }

    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        WSACleanup();
        return false;
    }

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(static_cast<u_short>(remote_port_));
    if (inet_pton(AF_INET, remote_ip_.c_str(), &server_addr.sin_addr) != 1) {
        closesocket(sock);
        WSACleanup();
        return false;
    }

    if (connect(sock, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) ==
        SOCKET_ERROR) {
        closesocket(sock);
        WSACleanup();
        return false;
    }

    int total_sent = 0;
    int to_send = static_cast<int>(json_str.size());
    while (total_sent < to_send) {
        int sent = send(sock, json_str.c_str() + total_sent, to_send - total_sent, 0);
        if (sent == SOCKET_ERROR) {
            break;
        }
        total_sent += sent;
    }

    closesocket(sock);
    WSACleanup();
    return total_sent == to_send;
}