#ifndef PING_CLIENT_H
#define PING_CLIENT_H

#include <string>
#include <vector>
#include "../common/net_compat.h"

class PingClient {
public:
    PingClient(const std::string& host, int port, int count, int timeout_ms, int interval_ms);
    ~PingClient();

    bool init();
    void run();

private:
    std::string host_;
    int port_;
    int count_;
    int timeout_ms_;
    int interval_ms_;

    socket_t client_sock_ = INVALID_SOCKET_VAL;
    sockaddr_in server_addr_{};

    int received_count_ = 0;
    std::vector<double> rtts_;

    bool send_and_wait_pong(int seq, double& out_rtt);
    void print_statistics() const;
};

#endif // PING_CLIENT_H

