#include <winsock2.h>

int main()
{
    struct WSAData wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    SOCKET psock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); 
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    addr.sin_port = htons(8080);
    
    WSACleanup();
    return 0;
}