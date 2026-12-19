#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "Ws2_32.lib")

int main()
{
    WSAData wsa;
    WSAStartup(MAKEWORD(2,2), &wsa);

    SOCKET serversocket = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(5600);

    bind(serversocket, (sockaddr*)&serverAddr, sizeof(serverAddr));

    sockaddr_in clientAddr{};
    int clientSize = sizeof(clientAddr);
    
    closesocket(serversocket);
    WSACleanup();


    ExitProcess(EXIT_SUCCESS);
}