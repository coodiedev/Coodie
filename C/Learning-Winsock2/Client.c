#include <stdio.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <string.h>

char* getinput(char *buffer, size_t size)
{
    while (fgets(buffer, (int)size, stdin) != NULL)
    {
        buffer[strcspn(buffer, "\n")] = '\0';
        if (buffer[0] == '\0') continue;
        return buffer;
    }
    return NULL;
}

DWORD WINAPI InputThread(LPVOID param) {
    SOCKET sock = *(SOCKET *)param;
    char msg[240];
    char packet[260];

    while (getinput(msg, sizeof(msg)) != NULL) {
        if (strcmp(msg, "/exit") == 0) {
            closesocket(sock); // Wakes up recv() in main() so the client exits cleanly
            break;
        }
        snprintf(packet, sizeof(packet), "Ahmad:%s", msg);
        send(sock, packet, (int)strlen(packet), 0);
    }

    return 0;
}

int main()
{
    struct WSAData wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    SOCKET psock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    struct sockaddr_in sockaddress = {0};
    sockaddress.sin_family = AF_INET;
    inet_pton(AF_INET, "127.0.0.1", &sockaddress.sin_addr);
    sockaddress.sin_port = htons(8080);

    if (connect(psock, (SOCKADDR*)&sockaddress, sizeof(sockaddress)) == SOCKET_ERROR) {
        printf("Failed to connect to server.\n");
        closesocket(psock);
        WSACleanup();
        return 1;
    }

    const char *message = "Suiii";
    send(psock, message, (int)strlen(message), 0);
    printf("Message Sent (type /exit to quit)\n");

    HANDLE userinp = CreateThread(NULL, 0, InputThread, &psock, 0, NULL);
    if (userinp == NULL)
    {
        printf("Failed to create input thread\n");
        closesocket(psock);
        WSACleanup();
        return 1;
    }

    char buffer[260]; // Match packet size (260) so full messages fit cleanly
    while (1)
    {
        int bytes_received = recv(psock, buffer, sizeof(buffer) - 1, 0);
        if (bytes_received > 0)
        {
            buffer[bytes_received] = '\0';
            printf("%s\n", buffer);
        }
        else
        {
            printf("Disconnected from server.\n");
            break;
        }
    }

    CloseHandle(userinp);
    closesocket(psock);
    WSACleanup();
    return 0;
}
