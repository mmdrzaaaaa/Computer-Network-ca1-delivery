#include "PingServer.h"
#include <iostream>
#include <cstdlib>
#include <ctime>
#include "../common/utils.h"

PingServer::PingServer(int port, double loss, unsigned int seed, bool has_seed)
    : port_(port), loss_(loss), seed_(seed), has_seed_(has_seed) {
    if (has_seed_) {
        srand(seed_);
    } else {
        srand(static_cast<unsigned int>(time(nullptr)));
    }
}

PingServer::~PingServer() {
    stop();
}

bool PingServer::init() {
    server_sock_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (!is_valid_socket(server_sock_)) {
        std::cerr << "Error: Failed to create UDP socket" << std::endl;
        return false;
    }

    set_socket_reuseaddr(server_sock_);

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(port_);

    if (bind(server_sock_, reinterpret_cast<struct sockaddr*>(&server_addr), sizeof(server_addr)) == SOCKET_ERROR_VAL) {
        std::cerr << "Error: Failed to bind to port " << port_ << std::endl;
        close_socket(server_sock_);
        server_sock_ = INVALID_SOCKET_VAL;
        return false;
    }

    return true;
}

void PingServer::run() {
    if (!is_valid_socket(server_sock_)) {
        if (!init()) return;
    }

    is_running_ = true;
    std::cout << "ping-server listening on port " << port_
              << " with loss probability " << loss_ << std::endl;

    char buffer[1024];

    while (is_running_) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);

        int bytes_received = recvfrom(server_sock_, buffer, sizeof(buffer) - 1, 0,
                                      reinterpret_cast<struct sockaddr*>(&client_addr), &client_len);

        if (bytes_received < 0) {
            continue;
        }

        buffer[bytes_received] = '\0';
        std::string raw_msg(buffer, bytes_received);

        std::string seq_str;
        std::string token;
        bool is_valid = parse_ping_message(raw_msg, seq_str, token);

        if (!is_valid) {
            // ERR BAD_REQUEST is sent unconditionally without applying packet loss
            send_response(client_addr, client_len, "ERR BAD_REQUEST\n");
            continue;
        }

        // Apply packet loss simulation for valid PING
        if (should_drop_packet()) {
            continue;
        }

        std::string pong_resp = "PONG " + seq_str + " " + token + "\n";
        send_response(client_addr, client_len, pong_resp);
    }
}

void PingServer::stop() {
    if (is_valid_socket(server_sock_)) {
        close_socket(server_sock_);
        server_sock_ = INVALID_SOCKET_VAL;
    }
    is_running_ = false;
}

bool PingServer::parse_ping_message(const std::string& raw_msg, std::string& out_seq, std::string& out_token) const {
    if (raw_msg.size() > 512 || !Utils::is_all_ascii(raw_msg)) {
        return false;
    }

    std::string clean_msg = raw_msg;
    if (!clean_msg.empty() && clean_msg.back() == '\n') clean_msg.pop_back();

    // Exactly one space between "PING", <seq>, and <token>
    size_t first_space = clean_msg.find(' ');
    if (first_space == std::string::npos) {
        return false;
    }

    std::string cmd = clean_msg.substr(0, first_space);
    if (cmd != "PING") {
        return false;
    }

    size_t second_space = clean_msg.find(' ', first_space + 1);
    if (second_space == std::string::npos) {
        return false;
    }

    out_seq = clean_msg.substr(first_space + 1, second_space - (first_space + 1));
    out_token = clean_msg.substr(second_space + 1);

    uint64_t seq_val = 0;
    if (!Utils::is_valid_seq(out_seq, seq_val) || !Utils::is_valid_token(out_token)) {
        return false;
    }

    return true;
}

bool PingServer::should_drop_packet() const {
    double rand_val = static_cast<double>(rand()) / (static_cast<double>(RAND_MAX) + 1.0);
    return rand_val < loss_;
}

void PingServer::send_response(const sockaddr_in& client_addr, socklen_t client_len, const std::string& resp) {
    sendto(server_sock_, resp.c_str(), static_cast<int>(resp.size()), 0,
           reinterpret_cast<const struct sockaddr*>(&client_addr), client_len);
}

