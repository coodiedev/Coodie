#include <winsock2.h>
#include <iostream>
#include <thread>
#include <vector>
#include <mutex>
#include <algorithm>
#include <iomanip>

void receiveMessages(SOCKET sock, char key, char key2);
void readInput(std::string &result);
WSADATA wsaData;
int main()
{
    char secretKey = 'K';
    char secretKey2 = 'Y';
    std::cout << "server started On port 8080" << "\n";
    sockaddr_in suii = {
        .sin_family = AF_INET,
        .sin_port = htons(8080)
    }; 
    suii.sin_addr.s_addr = inet_addr("127.0.0.1");
	WSAStartup(MAKEWORD(2, 2), &wsaData);
    SOCKET mySocket = socket(AF_INET, SOCK_STREAM, 0);
    connect(mySocket, (sockaddr*)&suii, sizeof(suii)); 
    std::thread receiver(receiveMessages, mySocket, secretKey, secretKey2);
    receiver.detach();
    std::string msg;
    while (std::getline(std::cin, msg)) {
        if (msg.empty()) continue; // Skip empty Enter presses
        msg = "Ahmad:" + msg;
        // Scramble every character in 'msg' using your XOR key:
        for (char& c : msg) {
            c ^= secretKey ^ secretKey2;
        }

        // Send the scrambled bytes over the socket:
        send(mySocket, msg.c_str(), (int)msg.size(), 0);
    }


}

void readInput(std::string &result)
{




}
void receiveMessages(SOCKET sock, char key, char key2)
{
    std::cout << "new client connected\n";
    while (true)
    {
        char buffer[1024];
        int bytesReceived = recv(sock, buffer, sizeof(buffer) - 1, 0);
        if(bytesReceived <= 0) break;
        std::string message(buffer, bytesReceived);
        
        for (int i = 0; i < bytesReceived; i++)
        {
            unsigned char byte = static_cast<unsigned char>(buffer[i]);
            std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)byte << " ";

            buffer[i] ^= key ^ key2;
        }

        std::cout << std::dec << "\n";
        buffer[bytesReceived] = '\0'; 
        std::cout << " " << buffer << "\n";  
    }
    


}