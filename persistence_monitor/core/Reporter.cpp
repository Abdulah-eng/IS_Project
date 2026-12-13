#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>

#include "Reporter.h"
#include "HealthReport.h"

#include <iostream>

#pragma comment(lib, "ws2_32.lib")

Reporter::Reporter(std::string remote_ip, int remote_port)
    : remote_ip_(std::move(remote_ip)), remote_port_(remote_port) {}

std::string Reporter::BuildJson(const IPersistenceChecker& checker,
                                const std::wstring& payload_path,
                                const HealthSnapshot& health) const {
    return BuildHealthReportJson(checker, payload_path, health);
}

bool Reporter::Publish(const IPersistenceChecker& checker,
                       const std::wstring& payload_path,
                       const HealthSnapshot& health) {
    return Send(BuildJson(checker, payload_path, health));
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