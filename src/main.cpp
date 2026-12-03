#include <iostream>
#include <cstring>
#include <cstdio>
#include <netinet/in.h>
#include <sys/socket.h>
#include <string>
#include <unistd.h>

using std::cout;
using std::endl;
using std::string;

constexpr int kPort = 9000;
constexpr int kListenBacklog = 5;

bool send_all(int client_fd, const char* data, size_t length) {
    size_t total_sent = 0;

    while (total_sent < length) {
        ssize_t bytes_sent = send(client_fd, data + total_sent, length - total_sent, MSG_NOSIGNAL);

        if (bytes_sent == -1) {
            perror("send failed");
            return false;
        }

        if (bytes_sent == 0) {
            return false;
        }

        total_sent += bytes_sent;
    }

    return true;
}

int main() {
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0); // Params are address format, communication semantic (stream or datagram), specific protocol within domain (tcp or udp)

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

    if (clientSocket == -1) {
        perror("accept failed");
        close(serverSocket);
        return 1;
    }

    cout << "Client connected" << endl;

    char buffer[4096];

    while (true) {
        ssize_t bytes_received = recv(
            clientSocket, buffer, sizeof(buffer), 0
        );

        if (bytes_received > 0) {
            string message(buffer, bytes_received);

            cout << "Received (" << bytes_received
                << " bytes): " << message << '\n';

            if (!send_all(clientSocket, buffer, bytes_received)) {
                break;
            }
        }
        else if (bytes_received == 0) {
            cout << "Client disconnected" << endl;
            break;
        }
        else {
            perror("recv failed");
            break;
        }
    }

    close(clientSocket);
    close(serverSocket);

    return 0;
}