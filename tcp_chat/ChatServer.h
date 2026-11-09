#ifndef CHAT_SERVER_H
#define CHAT_SERVER_H

#include <string>
#include <map>
#include <memory>
#include <mutex>
#include "../common/net_compat.h"
#include "ClientSession.h"
#include "Room.h"

class ChatServer {
public:
    explicit ChatServer(int port);
    ~ChatServer();

    bool init();
    void run();
    void stop();

private:
    int port_;
    socket_t server_sock_ = INVALID_SOCKET_VAL;
    int next_client_id_ = 0;
    bool is_running_ = false;

    std::mutex state_mutex_;
    std::map<int, std::shared_ptr<ClientSession>> clients_;
    std::map<std::string, int> nick_to_id_;
    std::map<std::string, Room> rooms_;

    void client_worker(std::shared_ptr<ClientSession> session);
    bool process_line(std::shared_ptr<ClientSession> session, const std::string& line);

    // Command Handlers
    bool handle_nick(std::shared_ptr<ClientSession> session, const std::string& args);
    bool handle_join(std::shared_ptr<ClientSession> session, const std::string& args);
    bool handle_part(std::shared_ptr<ClientSession> session, const std::string& args);
    bool handle_msg(std::shared_ptr<ClientSession> session, const std::string& args);
    bool handle_privmsg(std::shared_ptr<ClientSession> session, const std::string& args);
    bool handle_list(std::shared_ptr<ClientSession> session, const std::string& args);
    bool handle_who(std::shared_ptr<ClientSession> session, const std::string& args);
    bool handle_ping(std::shared_ptr<ClientSession> session, const std::string& args);
    bool handle_quit(std::shared_ptr<ClientSession> session, const std::string& args);

    void disconnect_client(std::shared_ptr<ClientSession> session);
};

#endif // CHAT_SERVER_H

