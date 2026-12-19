#include <winsock2.h>
#include <iostream>
#include <thread>
#include <vector>
#include <mutex>
#include <algorithm>
#include <iomanip>

WSADATA wsaData;
int main()
{
    std::cout << "server started On port 8080" << "\n";
    sockaddr_in suii = {
        .sin_family = AF_INET,
        .sin_port = htons(8080)
    }; 
    suii.sin_addr.s_addr = inet_addr("127.0.0.1");
	WSAStartup(MAKEWORD(2, 2), &wsaData);
    SOCKET mySocket = socket(AF_INET, SOCK_STREAM, 0);
    connect(mySocket, (sockaddr*)&suii, sizeof(suii)); 


}
