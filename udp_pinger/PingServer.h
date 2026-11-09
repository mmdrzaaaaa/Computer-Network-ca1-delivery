#ifndef PING_SERVER_H
#define PING_SERVER_H

#include <string>
#include "../common/net_compat.h"

class PingServer {
public:
    PingServer(int port, double loss, unsigned int seed, bool has_seed);
    ~PingServer();

    bool init();
    void run();
    void stop();

private:
    int port_;
    double loss_;
    unsigned int seed_;
    bool has_seed_;
    socket_t server_sock_ = INVALID_SOCKET_VAL;
    bool is_running_ = false;

    bool parse_ping_message(const std::string& raw_msg, std::string& out_seq, std::string& out_token) const;
    bool should_drop_packet() const;
    void send_response(const sockaddr_in& client_addr, socklen_t client_len, const std::string& resp);
};

#endif // PING_SERVER_H

