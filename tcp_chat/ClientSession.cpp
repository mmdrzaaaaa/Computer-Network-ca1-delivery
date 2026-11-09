#include "ClientSession.h"

ClientSession::ClientSession(int id, socket_t sock, const std::string& ip, int port)
    : id_(id), sock_(sock), ip_(ip), port_(port) {}

ClientSession::~ClientSession() {
    mark_disconnected();
}

int ClientSession::get_id() const {
    return id_;
}

socket_t ClientSession::get_socket() const {
    return sock_;
}

std::string ClientSession::get_ip() const {
    return ip_;
}

int ClientSession::get_port() const {
    return port_;
}

bool ClientSession::is_registered() const {
    return registered_;
}

std::string ClientSession::get_nick() const {
    return nick_;
}

void ClientSession::register_nick(const std::string& nick) {
    nick_ = nick;
    registered_ = true;
}

bool ClientSession::is_in_room(const std::string& room) const {
    return joined_rooms_.find(room) != joined_rooms_.end();
}

void ClientSession::add_room(const std::string& room) {
    joined_rooms_.insert(room);
}

void ClientSession::remove_room(const std::string& room) {
    joined_rooms_.erase(room);
}

const std::set<std::string>& ClientSession::get_joined_rooms() const {
    return joined_rooms_;
}

void ClientSession::clear_rooms() {
    joined_rooms_.clear();
}

bool ClientSession::is_disconnected() const {
    return disconnected_;
}

void ClientSession::mark_disconnected() {
    std::lock_guard<std::mutex> lock(send_mutex_);
    if (!disconnected_) {
        disconnected_ = true;
        close_socket(sock_);
    }
}

void ClientSession::send_raw(const std::string& msg) {
    std::lock_guard<std::mutex> lock(send_mutex_);
    if (disconnected_ || !is_valid_socket(sock_)) {
        return;
    }

    const char* ptr = msg.c_str();
    int total = static_cast<int>(msg.size());
    int sent = 0;

    while (sent < total) {
        int n = send(sock_, ptr + sent, total - sent, 0);
        if (n <= 0) {
            // Wake the owning worker so it performs room/nickname cleanup.
#ifdef _WIN32
            shutdown(sock_, SD_BOTH);
#else
            shutdown(sock_, SHUT_RDWR);
#endif
            break;
        }
        sent += n;
    }
}

