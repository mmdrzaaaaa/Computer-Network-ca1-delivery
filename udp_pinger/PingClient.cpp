#include "PingClient.h"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <thread>
#include <numeric>
#include <algorithm>
#include "../common/utils.h"

PingClient::PingClient(const std::string& host, int port, int count, int timeout_ms, int interval_ms)
    : host_(host), port_(port), count_(count), timeout_ms_(timeout_ms), interval_ms_(interval_ms) {}

PingClient::~PingClient() {
    if (is_valid_socket(client_sock_)) {
        close_socket(client_sock_);
        client_sock_ = INVALID_SOCKET_VAL;
    }
}

bool PingClient::init() {
    client_sock_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (!is_valid_socket(client_sock_)) {
        std::cerr << "Error: Failed to create socket" << std::endl;
        return false;
    }

    server_addr_.sin_family = AF_INET;
    server_addr_.sin_port = htons(port_);
    if (inet_pton(AF_INET, host_.c_str(), &server_addr_.sin_addr) <= 0) {
        std::cerr << "Error: Invalid host address: " << host_ << std::endl;
        close_socket(client_sock_);
        client_sock_ = INVALID_SOCKET_VAL;
        return false;
    }

    return true;
}

void PingClient::run() {
    if (!is_valid_socket(client_sock_)) {
        if (!init()) return;
    }

    for (int seq = 1; seq <= count_; ++seq) {
        double rtt = 0.0;
        bool ok = send_and_wait_pong(seq, rtt);

        if (ok) {
            rtts_.push_back(rtt);
            received_count_++;
            std::cout << std::fixed << std::setprecision(3)
                      << "PONG seq=" << seq << " rtt=" << rtt << " ms" << std::endl;
        } else {
            std::cout << "TIMEOUT seq=" << seq << std::endl;
        }

        // Interval pause between pings (no wait after the last ping)
        if (seq < count_ && interval_ms_ > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms_));
        }
    }

    print_statistics();
}

bool PingClient::send_and_wait_pong(int seq, double& out_rtt) {
    std::string token = "ut_tok_" + std::to_string(seq);
    std::string ping_msg = "PING " + std::to_string(seq) + " " + token + "\n";

    auto t_send = std::chrono::steady_clock::now();

    int sent_bytes = sendto(client_sock_, ping_msg.c_str(), static_cast<int>(ping_msg.size()), 0,
                            reinterpret_cast<struct sockaddr*>(&server_addr_), sizeof(server_addr_));
    if (sent_bytes == SOCKET_ERROR_VAL) {
        std::cerr << "Error: sendto failed" << std::endl;
        return false;
    }

    char recv_buf[1024];

    while (true) {
        auto now = std::chrono::steady_clock::now();
        auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - t_send).count();
        int remaining_ms = timeout_ms_ - static_cast<int>(elapsed_ms);

        if (remaining_ms <= 0) {
            return false;
        }

        struct pollfd pfd{};
        pfd.fd = client_sock_;
        pfd.events = POLLIN;

        int poll_ret = net_poll(&pfd, 1, remaining_ms);
        if (poll_ret <= 0 || !(pfd.revents & POLLIN)) {
            return false;
        }

        sockaddr_in from_addr{};
        socklen_t from_len = sizeof(from_addr);
        int bytes = recvfrom(client_sock_, recv_buf, sizeof(recv_buf) - 1, 0,
                             reinterpret_cast<struct sockaddr*>(&from_addr), &from_len);
        if (bytes <= 0) {
            continue;
        }

        auto t_recv = std::chrono::steady_clock::now();
        recv_buf[bytes] = '\0';
        std::string resp(recv_buf, bytes);
        std::string clean_resp = Utils::rtrim_crlf(resp);

        // Validate response format: "PONG <seq> <token>"
        size_t sp1 = clean_resp.find(' ');
        if (sp1 != std::string::npos && clean_resp.substr(0, sp1) == "PONG") {
            size_t sp2 = clean_resp.find(' ', sp1 + 1);
            if (sp2 != std::string::npos) {
                std::string resp_seq_str = clean_resp.substr(sp1 + 1, sp2 - (sp1 + 1));
                std::string resp_token = clean_resp.substr(sp2 + 1);

                uint64_t resp_seq = 0;
                if (Utils::is_valid_seq(resp_seq_str, resp_seq)) {
                    if (resp_seq == static_cast<uint32_t>(seq) && resp_token == token) {
                        out_rtt = std::chrono::duration<double, std::milli>(t_recv - t_send).count();
                        return true;
                    }
                }
            }
        }
        // Late reply from earlier seq or unknown packet: ignore and continue waiting until timeout
    }
}

void PingClient::print_statistics() const {
    double loss_percent = ((count_ - received_count_) * 100.0) / count_;

    std::cout << "--- ping statistics ---" << std::endl;
    std::cout << "sent=" << count_ << " received=" << received_count_ << " loss="
              << std::fixed << std::setprecision(1) << loss_percent << "%" << std::endl;

    if (received_count_ > 0) {
        double min_rtt = *std::min_element(rtts_.begin(), rtts_.end());
        double max_rtt = *std::max_element(rtts_.begin(), rtts_.end());
        double sum_rtt = std::accumulate(rtts_.begin(), rtts_.end(), 0.0);
        double avg_rtt = sum_rtt / received_count_;

        std::cout << std::fixed << std::setprecision(3)
                  << "rtt min/avg/max = " << min_rtt << "/" << avg_rtt << "/" << max_rtt << " ms" << std::endl;
    } else {
        std::cout << "rtt min/avg/max = -/-/- ms" << std::endl;
    }
}

