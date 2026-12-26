#include <stdio.h>
#include <winsock2.h>
#include <string.h>
#ifdef _WIN32
    #include <winsock2.h>
    #pragma comment(lib, "ws2_32.lib")
    typedef int socklen_t;
#else
    
#endif

#pragma comment(lib,"ws2_32.lib")
int main()
{
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    SOCKET s;
    printf("Initializing winsock");
    if (WSAStartup(MAKEWORD(2,2),&wsa) != 0)
	{
		printf("Failed. Error Code : %d",WSAGetLastError());
		return 1;
	}

    print("initialized");
    s = socket(AF_INET, SOCK_STREAM, 0);
    if(s == INVALID_SOCKET)
	{
		printf("Could not create socket : %d" , WSAGetLastError());
	}
    struct sockaddr_in server_addr =
    {
        0
    };
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(8080);
    printf("socket created successfully");
    if (bind(s, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        printf("Bind failed!\n");
        closesocket(s);
        return 1;
    }
    while(true)
    {
        listen(s, 3);
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
         SOCKET client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &addr_le

    }

    return 0;
}