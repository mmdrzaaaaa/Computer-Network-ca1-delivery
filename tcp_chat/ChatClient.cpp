#include "ChatClient.h"
#include <iostream>
#include <chrono>

ChatClient::ChatClient(const std::string& host, int port)
    : host_(host), port_(port) {}

ChatClient::~ChatClient() {
    stop();
}

bool ChatClient::connect_to_server() {
    client_sock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (!is_valid_socket(client_sock_)) {
        std::cerr << "Error: Failed to create socket" << std::endl;
        return false;
    }

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port_);
    if (inet_pton(AF_INET, host_.c_str(), &server_addr.sin_addr) <= 0) {
        std::cerr << "Error: Invalid server host: " << host_ << std::endl;
        close_socket(client_sock_);
        client_sock_ = INVALID_SOCKET_VAL;
        return false;
    }

    if (connect(client_sock_, reinterpret_cast<struct sockaddr*>(&server_addr), sizeof(server_addr)) == SOCKET_ERROR_VAL) {
        std::cerr << "Error: Failed to connect to server " << host_ << ":" << port_ << std::endl;
        close_socket(client_sock_);
        client_sock_ = INVALID_SOCKET_VAL;
        return false;
    }

    return true;
}

void ChatClient::run() {
    if (!is_valid_socket(client_sock_)) {
        if (!connect_to_server()) return;
    }

    is_running_.store(true);
    reader_thread_ = std::thread(&ChatClient::reader_worker, this);

    input_loop();

    stop();
}

void ChatClient::stop() {
    if (is_running_.load()) {
        is_running_.store(false);
    }

    if (is_valid_socket(client_sock_)) {
        close_socket(client_sock_);
        client_sock_ = INVALID_SOCKET_VAL;
    }

    if (reader_thread_.joinable()) {
        reader_thread_.join();
    }
}

void ChatClient::reader_worker() {
    char buf[2048];
    std::string line_buf;

    while (is_running_.load()) {
        int n = recv(client_sock_, buf, sizeof(buf), 0);
        if (n <= 0) {
            is_running_.store(false);
            break;
        }

        for (int i = 0; i < n; ++i) {
            char ch = buf[i];
            if (ch == '\n') {
                if (!line_buf.empty() && line_buf.back() == '\r') {
                    line_buf.pop_back();
                }
                std::cout << line_buf << std::endl;
                line_buf.clear();
            } else {
                line_buf.push_back(ch);
            }
        }
    }
}

void ChatClient::input_loop() {
    std::string input;
    while (is_running_.load() && std::getline(std::cin, input)) {
        std::string to_send = input + "\n";
        int total = static_cast<int>(to_send.size());
        int sent = 0;

        while (sent < total) {
            int n = send(client_sock_, to_send.c_str() + sent, total - sent, 0);
            if (n <= 0) {
                is_running_.store(false);
                break;
            }
            sent += n;
        }

        if (input == "QUIT") {
            // Brief pause to allow OK BYE to arrive before socket closes
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            break;
        }
    }
}

