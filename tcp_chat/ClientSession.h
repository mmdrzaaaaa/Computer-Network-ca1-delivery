#ifndef CLIENT_SESSION_H
#define CLIENT_SESSION_H

#include <string>
#include <set>
#include <mutex>
#include "../common/net_compat.h"

class ClientSession {
public:
    ClientSession(int id, socket_t sock, const std::string& ip, int port);
    ~ClientSession();

    int get_id() const;
    socket_t get_socket() const;
    std::string get_ip() const;
    int get_port() const;

    bool is_registered() const;
    std::string get_nick() const;
    void register_nick(const std::string& nick);

    bool is_in_room(const std::string& room) const;
    void add_room(const std::string& room);
    void remove_room(const std::string& room);
    const std::set<std::string>& get_joined_rooms() const;
    void clear_rooms();

    bool is_disconnected() const;
    void mark_disconnected();

    void send_raw(const std::string& msg);

private:
    int id_;
    socket_t sock_;
    std::string ip_;
    int port_;
    bool registered_ = false;
    std::string nick_;
    std::set<std::string> joined_rooms_;
    bool disconnected_ = false;
    std::mutex send_mutex_;
};

#endif // CLIENT_SESSION_H

