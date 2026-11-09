#ifndef CHAT_CLIENT_H
#define CHAT_CLIENT_H

#include <string>
#include <atomic>
#include <thread>
#include "../common/net_compat.h"

class ChatClient {
public:
    ChatClient(const std::string& host, int port);
    ~ChatClient();

    bool connect_to_server();
    void run();
    void stop();

private:
    std::string host_;
    int port_;
    socket_t client_sock_ = INVALID_SOCKET_VAL;
    std::atomic<bool> is_running_{false};
    std::thread reader_thread_;

    void reader_worker();
    void input_loop();
};

#endif // CHAT_CLIENT_H

