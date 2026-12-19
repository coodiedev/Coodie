#include <iostream>
#include <thread>
#include <vector>
#include <iomanip>
#include <string>
#include <winsock2.h>

void receiveMessages(SOCKET sock);
WSADATA wsaData;
std::vector<char> allowedChars;
int main()
{

    for (char c = 32; c <= 126; c++)
    {
            allowedChars.push_back(c);
    }
    std::cout << "server started On port 8080" << "\n";
    sockaddr_in suii = {
        .sin_family = AF_INET,
        .sin_port = htons(8080)
    }; 
    suii.sin_addr.s_addr = inet_addr("127.0.0.1");
	WSAStartup(MAKEWORD(2, 2), &wsaData);
    SOCKET mySocket = socket(AF_INET, SOCK_STREAM, 0);
    connect(mySocket, (sockaddr*)&suii, sizeof(suii)); 
    std::thread receiver(receiveMessages, mySocket);
    receiver.detach();
    std::string msg; 
    std::cin.get();


}


void receiveMessages(SOCKET sock)
{
    std::cout << "new client connected\n";
    while (true)
    {
        char buffer[1024];
        int bytesReceived = recv(sock, buffer, sizeof(buffer) - 1, 0);
        if(bytesReceived <= 0) break;
        std::string message(buffer, bytesReceived);
        for(char testkey: allowedChars ){ 
            std::string attempt(buffer, bytesReceived);
            for (int i = 0; i < bytesReceived; i++)
            {
                attempt[i] ^= testkey;       
            }
            std::cout << "[" << testkey << "]" << "\n";
            std::cout << attempt << "\n";
        }
        std::cout << std::dec << "\n";
        buffer[bytesReceived] = '\0'; 
        std::cout << " " << buffer << "\n";  
    }
    
}

