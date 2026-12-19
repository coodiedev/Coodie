#include <winsock2.h>
#include <iphlpapi.h>
#include <iostream>
#include <iomanip>

// Remember to link: -liphlpapi -lws2_32

int main() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    IPAddr targetIP = inet_addr("192.168.1.2"); // Convert IP text to number
    ULONG macAddr[2] = {0}; // Buffer big enough to hold 6 bytes
    ULONG macLen = 6;       // Tell Windows we expect a 6-byte MAC address

    DWORD result = SendARP(targetIP, 0, macAddr, &macLen);

    if (result == NO_ERROR && macLen == 6) {
        // Cast macAddr to unsigned char* so we can read it 1 byte at a time
        unsigned char* bytes = reinterpret_cast<unsigned char*>(macAddr);

        std::cout << "Device found! MAC: ";
        for (int i = 0; i < 6; i++) {
            std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)bytes[i];
            if (i < 5) std::cout << ":";
        }
        std::cout << std::dec << "\n";
    }

    WSACleanup();
    return 0;
}
