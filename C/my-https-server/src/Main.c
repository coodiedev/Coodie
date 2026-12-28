#include <winsock2.h>
#include <string.h>
#include <stdio.h>
#include <windows.h>

const char *html = "<!DOCTYPE html><html><body><h1>Hello from C!</h1></body></html>";
int main()
{
    struct WSAData wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    SOCKET psock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    SOCKET csock = INVALID_SOCKET; 
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    addr.sin_port = htons(8080);
    bind(psock, (const struct sockaddr*)&addr, sizeof(addr));
    listen(psock, 5);
    char response[1024];
    char requestmade[1024];
    while (1)
    {
        SOCKET csock = accept(psock, NULL, NULL);
        int bytesrecived = recv(csock, requestmade, sizeof(requestmade) - 1, 0);
        int response_len = snprintf(
            response,
            sizeof(response),
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/html\r\n"
            "Content-Length: %zu\r\n"
            "Connection: close\r\n"
            "\r\n"
            "%s",
            strlen(html),
            html
        );
        if (response_len > 0) {
            send(csock, response, response_len, 0);
        }
        closesocket(csock);
    }
    closesocket(psock);
    WSACleanup();
    return 0;
}
//http://127.0.0.1:8080/