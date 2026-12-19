#include <winsock2.h>
#include <iostream>
#include <thread>
#include <vector>
#include <mutex>
#include <algorithm>

std::vector<SOCKET> clients;
std::mutex clientsMutex;
void handleclient(SOCKET newclient);
WSADATA wsaData;
int main()
{
    std::cout << "server started On port 8080";
    sockaddr_in suii = {
        .sin_family = AF_INET,
        .sin_port = htons(8080),
    };
    suii.sin_addr.s_addr = INADDR_ANY;

	WSAStartup(MAKEWORD(2, 2), &wsaData);
    SOCKET mySocket = socket(AF_INET, SOCK_STREAM, 0);
    bind(mySocket, (sockaddr*)&suii, sizeof(suii));
    listen(mySocket, SOMAXCONN);
    while (true)
    {
        SOCKET newclient = accept(mySocket, NULL, NULL);
        std::lock_guard<std::mutex> lock(clientsMutex);
        clients.push_back(newclient);
        std::thread worker(handleclient, newclient);  
        worker.detach();
    }  

    return 0;

}

void handleclient(SOCKET newclient)
{
    while (true)
    {
        std::cout << "new client connected";
        char buffer[1024];
        int bytesReceived = recv(newclient, buffer, sizeof(buffer) - 1, 0);
        if(bytesReceived <= 0) break;
        std::string message(buffer, bytesReceived);
        std::lock_guard<std::mutex> lock(clientsMutex);
        for (SOCKET client : clients)
        {
            if(client != newclient)
            {
                send(client, buffer, bytesReceived, 0);
            }


        }  

    }
    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        clients.erase(std::remove(clients.begin(), clients.end(), newclient), clients.end());
    }
    closesocket(newclient);
}