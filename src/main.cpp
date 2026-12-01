#include <iostream>
#include <cstring>
#include <cstdio>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

using std::cout;
using std::endl;

constexpr int kPort = 9000;
constexpr int kListenBacklog = 5;

int main() {
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0); // Params are address format, communication semantic (stream or datagram), specific protocal within domain (tcp or udp)

    if (serverSocket == -1) {
        perror("socket failed");
        return 1;
    }

    int optval = 1;
    if (setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval)) == -1) {
        perror("setsockopt(SO_REUSEADDR) failed");
        close(serverSocket);
        return 1;
    }

    sockaddr_in serverAddress;
    memset(&serverAddress, 0, sizeof serverAddress);
    serverAddress.sin_family = AF_INET; // IPv4
    serverAddress.sin_port = htons(kPort); // Port
    serverAddress.sin_addr.s_addr = htonl(INADDR_ANY);


    if (bind(serverSocket, reinterpret_cast<sockaddr*>(&serverAddress), sizeof(serverAddress)) == -1) {
        perror("bind failed");
        close(serverSocket);
        return 1;
    }

    if (listen(serverSocket, kListenBacklog) == -1) {
        perror("listen failed");
        close(serverSocket);
        return 1;
    }

    int clientSocket = accept(serverSocket, nullptr, nullptr);

    if (clientSocket >= 0) {
        cout << "Client connected" << endl;
        close(clientSocket);
    }

    else {
        perror("accept failed");
        close(serverSocket);
        return 1;
    }

    close(serverSocket);

    return 0;
}