#include <iostream>
#include <string>
#include <sstream>
#include <iomanip>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

// Automatically link required libraries on MSVC
#pragma comment(lib, "IPHLPAPI.lib")
#pragma comment(lib, "Ws2_32.lib")

std::string get_ipconfig() {
    std::ostringstream output;

    ULONG outBufLen = 15000; // Recommended initial buffer size
    PIP_ADAPTER_ADDRESSES pAddresses = (IP_ADAPTER_ADDRESSES*)malloc(outBufLen);

    if (pAddresses == nullptr) {
        return "Error: Memory allocation failed.\n";
    }

    // Retrieve network adapters
    DWORD dwRetVal = GetAdaptersAddresses(
        AF_UNSPEC, 
        GAA_FLAG_INCLUDE_GATEWAYS, 
        NULL, 
        pAddresses, 
        &outBufLen
    );

    // If buffer was too small, resize and try once more
    if (dwRetVal == ERROR_BUFFER_OVERFLOW) {
        free(pAddresses);
        pAddresses = (IP_ADAPTER_ADDRESSES*)malloc(outBufLen);
        if (pAddresses == nullptr) {
            return "Error: Memory allocation failed.\n";
        }
        dwRetVal = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_GATEWAYS, NULL, pAddresses, &outBufLen);
    }

    if (dwRetVal == NO_ERROR) {
        PIP_ADAPTER_ADDRESSES pCurrAddresses = pAddresses;

        while (pCurrAddresses) {
            // Skip adapters that are down/disconnected
            if (pCurrAddresses->OperStatus == IfOperStatusUp) {
                // Adapter Name
                std::wstring wFriendlyName(pCurrAddresses->FriendlyName);
                std::string friendlyName(wFriendlyName.begin(), wFriendlyName.end());
                output << "Ethernet adapter " << friendlyName << ":\n\n";

                // Description
                std::wstring wDesc(pCurrAddresses->Description);
                std::string desc(wDesc.begin(), wDesc.end());
                output << "   Description . . . . . . . . . . . : " << desc << '\n';

                // MAC Address
                if (pCurrAddresses->PhysicalAddressLength != 0) {
                    output << "   Physical Address. . . . . . . . . : ";
                    for (ULONG i = 0; i < pCurrAddresses->PhysicalAddressLength; i++) {
                        if (i == pCurrAddresses->PhysicalAddressLength - 1)
                            output << std::hex << std::uppercase << std::setfill('0') << std::setw(2) << (int)pCurrAddresses->PhysicalAddress[i] << '\n';
                        else
                            output << std::hex << std::uppercase << std::setfill('0') << std::setw(2) << (int)pCurrAddresses->PhysicalAddress[i] << "-";
                    }
                    output << std::dec; // Reset to decimal format
                }

                // IP Addresses (IPv4 and IPv6)
                PIP_ADAPTER_UNICAST_ADDRESS pUnicast = pCurrAddresses->FirstUnicastAddress;
                while (pUnicast) {
                    SOCKET_ADDRESS sockAddr = pUnicast->Address;
                    char ipStr[INET6_ADDRSTRLEN] = {0};

                    if (sockAddr.lpSockaddr->sa_family == AF_INET) {
                        sockaddr_in* sa_in = (sockaddr_in*)sockAddr.lpSockaddr;
                        inet_ntop(AF_INET, &(sa_in->sin_addr), ipStr, sizeof(ipStr));
                        output << "   IPv4 Address. . . . . . . . . . . : " << ipStr << '\n';
                    } else if (sockAddr.lpSockaddr->sa_family == AF_INET6) {
                        sockaddr_in6* sa_in6 = (sockaddr_in6*)sockAddr.lpSockaddr;
                        inet_ntop(AF_INET6, &(sa_in6->sin6_addr), ipStr, sizeof(ipStr));
                        output << "   IPv6 Address. . . . . . . . . . . : " << ipStr << '\n';
                    }
                    pUnicast = pUnicast->Next;
                }

                // Default Gateway
                PIP_ADAPTER_GATEWAY_ADDRESS pGateway = pCurrAddresses->FirstGatewayAddress;
                while (pGateway) {
                    SOCKET_ADDRESS sockAddr = pGateway->Address;
                    char ipStr[INET6_ADDRSTRLEN] = {0};

                    if (sockAddr.lpSockaddr->sa_family == AF_INET) {
                        sockaddr_in* sa_in = (sockaddr_in*)sockAddr.lpSockaddr;
                        inet_ntop(AF_INET, &(sa_in->sin_addr), ipStr, sizeof(ipStr));
                        output << "   Default Gateway . . . . . . . . . : " << ipStr << '\n';
                    } else if (sockAddr.lpSockaddr->sa_family == AF_INET6) {
                        sockaddr_in6* sa_in6 = (sockaddr_in6*)sockAddr.lpSockaddr;
                        inet_ntop(AF_INET6, &(sa_in6->sin6_addr), ipStr, sizeof(ipStr));
                        output << "   Default Gateway . . . . . . . . . : " << ipStr << '\n';
                    }
                    pGateway = pGateway->Next;
                }
                output << "\n";
            }
            pCurrAddresses = pCurrAddresses->Next;
        }
    } else {
        output << "Error retrieving network details: " << dwRetVal << '\n';
    }

    free(pAddresses);
    return output.str();
}

int main() {
    std::string ip_info = get_ipconfig();
    std::cout << ip_info;

    return 0;
}