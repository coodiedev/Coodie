#include <stdio.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#define MAX_CLIENT 5
DWORD WINAPI ClientThread(LPVOID param);
void HandleClient(SOCKET newclient);
SOCKET clients[MAX_CLIENT];
int client_count = 0;
int main()
{
    SOCKET csock = INVALID_SOCKET;
    struct WSAData wsa; 
    WSAStartup(MAKEWORD(2, 2), &wsa);
    SOCKET psock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    struct sockaddr_in sockaddress = {0};
    sockaddress.sin_family = AF_INET;
    inet_pton(AF_INET, ("127.0.0.1"), &sockaddress.sin_addr);
    sockaddress.sin_port = htons(8080);
    bind(psock, (SOCKADDR*)&sockaddress,sizeof(sockaddress));
    listen(psock, 5);
    char buffer[1024];
    while (true){
        SOCKET csock = accept(psock, NULL, NULL);
        if(csock == INVALID_SOCKET) continue;
        if(client_count <= 5)
        {
            clients[client_count++] = csock;
            HANDLE hThread = CreateThread(NULL, 0, ClientThread, (LPVOID)csock, 0, NULL);
            if (hThread != NULL) {
                CloseHandle(hThread);
            }
            printf("Client connected! Total clients: %d\n", client_count);
        }
        else 
        {
            printf("Server full!\n");
            closesocket(csock);
        }
    }
    closesocket(csock);
    closesocket(psock);
    WSACleanup();
    return 0;
}
void HandleClient(SOCKET newclient) {
    char buffer[1024];

    while (1) {
        int bytes_received = recv(newclient, buffer, sizeof(buffer) - 1, 0);
        if (bytes_received <= 0) {
            printf("Client disconnected.\n");
            closesocket(newclient);
            return; 
        }

        buffer[bytes_received] = '\0';
        printf("%s\n", buffer);

        // Uses the global client_count so it always sees newly joined clients
        for (int i = 0; i < client_count; i++) {
            if (clients[i] != newclient) {
                send(clients[i], buffer, bytes_received, 0);
            }
        }
    }
}

DWORD WINAPI ClientThread(LPVOID param) {
    // Unpack the SOCKET passed into CreateThread and hand it to HandleClient
    SOCKET newclient = (SOCKET)param;
    HandleClient(newclient);
    return 0;
}