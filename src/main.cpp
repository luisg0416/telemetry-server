#include <iostream>
#include <cstring>
#include <cstdio>
#include <netinet/in.h>
#include <sys/socket.h>
#include <string>
#include <unistd.h>
#include <charconv>
#include <cstdint>
#include <cmath>
#include <system_error>
#include <cctype>

using std::cout;
using std::endl;
using std::string;

constexpr int kPort = 9000;
constexpr int kListenBacklog = 5;
constexpr size_t kMaxMessageLength = 256;

constexpr size_t kMaxSensorIdLength = 32;
constexpr double kMinValue = -10000.0;
constexpr double kMaxValue = 10000.0;

constexpr char kSuccessResponse[] = "OK\n";
constexpr char kErrorResponse[] = "ERROR\n";

struct TelemetryData {
    string sensor_id;
    double value;
    std::int64_t timestamp;
};

bool parse_telemetry(const string& line, TelemetryData& result) {
    size_t first_comma = line.find(',');

    if (first_comma == string::npos) {
        return false;
    }

    size_t second_comma = line.find(',', first_comma + 1);

    if (second_comma == string::npos) {
        return false;
    }

    if (line.find(',', second_comma + 1) != string::npos) {
        return false;
    }

    string sensor_id = line.substr(0, first_comma);

    string value_str = line.substr(
        first_comma + 1,
        second_comma - first_comma - 1
    );

    string timestamp_str = line.substr(second_comma + 1);

    if (sensor_id.empty() ||
        value_str.empty() ||
        timestamp_str.empty()) {
        return false;
    }

    // NEW: Validate sensor ID length
    if (sensor_id.size() > kMaxSensorIdLength) {
        return false;
    }

    // NEW: Validate sensor ID characters
    for (char ch : sensor_id) {
        if (!std::isalnum(static_cast<unsigned char>(ch))
            && ch != '_') {
            return false;
        }
    }

    // Parse VALUE
    double value;

    auto value_result = std::from_chars(
        value_str.data(),
        value_str.data() + value_str.size(),
        value
    );

    if (value_result.ec != std::errc{} ||
        value_result.ptr != value_str.data() + value_str.size() ||
        !std::isfinite(value)) {
        return false;
    }

    // NEW: Validate value bounds
    if (value < kMinValue || value > kMaxValue) {
        return false;
    }

    // Parse TIMESTAMP
    std::int64_t timestamp;

    auto timestamp_result = std::from_chars(
        timestamp_str.data(),
        timestamp_str.data() + timestamp_str.size(),
        timestamp
    );

    if (timestamp_result.ec != std::errc{} ||
        timestamp_result.ptr != timestamp_str.data() + timestamp_str.size() ||
        timestamp < 0) {
        return false;
    }

    result.sensor_id = sensor_id;
    result.value = value;
    result.timestamp = timestamp;

    return true;
}

bool send_all(int client_fd, const char* data, size_t length) {
    size_t total_sent = 0;

    while (total_sent < length) {
        ssize_t bytes_sent = send(
            client_fd,
            data + total_sent,
            length - total_sent,
            MSG_NOSIGNAL
        );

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
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);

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

    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(kPort);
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
    string pending;
    bool send_failed = false;
    bool protocol_error = false;

    while (true) {
        ssize_t bytes_received = recv(
            clientSocket, buffer, sizeof(buffer), 0
        );

        if (bytes_received > 0) {
            pending.append(buffer, bytes_received);

            size_t pos = pending.find('\n');

            while (pos != string::npos) {

                // Check complete message length
                if (pos > kMaxMessageLength) {
                    protocol_error = true;
                    break;
                }

                string message = pending.substr(0, pos);

                if (!message.empty() && message.back() == '\r') {
                    message.pop_back();
                }

                cout << "Received (" << message.size()
                    << " bytes): " << message << '\n';

                TelemetryData telemetry{};

                bool valid = parse_telemetry(message, telemetry);

                if (valid) {
                    cout << "Sensor ID: " << telemetry.sensor_id << '\n';
                    cout << "Value: " << telemetry.value << '\n';
                    cout << "Timestamp: " << telemetry.timestamp << '\n';

                    if (!send_all(clientSocket,
                                kSuccessResponse,
                                sizeof(kSuccessResponse) - 1)) {
                        send_failed = true;
                        break;
                    }
                }
                else {
                    cout << "Invalid telemetry message" << endl;

                    if (!send_all(clientSocket,
                                kErrorResponse,
                                sizeof(kErrorResponse) - 1)) {
                        send_failed = true;
                        break;
                    }
                }

                pending.erase(0, pos + 1);
                pos = pending.find('\n');
            }

            if (send_failed) {
                break;
            }

            // Check remaining incomplete message length
            if (pending.size() > kMaxMessageLength) {
                protocol_error = true;
            }

            if (protocol_error) {
                cout << "Message exceeds maximum length" << endl;

                if (!send_all(clientSocket, kErrorResponse, sizeof(kErrorResponse) - 1)) {
                    cout << "Failed to send error response" << endl;
                }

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