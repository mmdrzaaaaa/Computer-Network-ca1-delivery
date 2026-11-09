#include "ChatServer.h"
#include <iostream>
#include <vector>
#include <thread>
#include <algorithm>
#include "../common/utils.h"
#include "ChatConstants.h"

ChatServer::ChatServer(int port) : port_(port) {}

ChatServer::~ChatServer() {
    stop();
}

bool ChatServer::init() {
    server_sock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (!is_valid_socket(server_sock_)) {
        std::cerr << "Error: Failed to create TCP socket" << std::endl;
        return false;
    }

    set_socket_reuseaddr(server_sock_);

    sockaddr_in srv_addr{};
    srv_addr.sin_family = AF_INET;
    srv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    srv_addr.sin_port = htons(port_);

    if (bind(server_sock_, reinterpret_cast<struct sockaddr*>(&srv_addr), sizeof(srv_addr)) == SOCKET_ERROR_VAL) {
        std::cerr << "Error: Failed to bind to port " << port_ << std::endl;
        close_socket(server_sock_);
        server_sock_ = INVALID_SOCKET_VAL;
        return false;
    }

    if (listen(server_sock_, SOMAXCONN) == SOCKET_ERROR_VAL) {
        std::cerr << "Error: listen failed" << std::endl;
        close_socket(server_sock_);
        server_sock_ = INVALID_SOCKET_VAL;
        return false;
    }

    return true;
}

void ChatServer::run() {
    if (!is_valid_socket(server_sock_)) {
        if (!init()) return;
    }

    is_running_ = true;
    std::cout << "chat-server listening on port " << port_ << std::endl;

    while (is_running_) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        socket_t client_sock = accept(server_sock_, reinterpret_cast<struct sockaddr*>(&client_addr), &client_len);

        if (!is_valid_socket(client_sock)) {
            continue;
        }

        char ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, ip_str, INET_ADDRSTRLEN);
        int client_port = ntohs(client_addr.sin_port);

        int client_id = 0;
        std::shared_ptr<ClientSession> session;
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            client_id = ++next_client_id_;
            session = std::make_shared<ClientSession>(client_id, client_sock, ip_str, client_port);
            clients_[client_id] = session;
        }

        // Send initial greeting immediately
        session->send_raw(ChatConstants::GREETING);

        std::thread(&ChatServer::client_worker, this, session).detach();
    }
}

void ChatServer::stop() {
    is_running_ = false;
    if (is_valid_socket(server_sock_)) {
        close_socket(server_sock_);
        server_sock_ = INVALID_SOCKET_VAL;
    }
}

void ChatServer::client_worker(std::shared_ptr<ClientSession> session) {
    char buf[2048];
    std::string line_buffer;
    bool discarding_oversized_line = false;

    while (is_running_) {
        int n = recv(session->get_socket(), buf, sizeof(buf), 0);
        if (n <= 0) {
            break;
        }

        for (int i = 0; i < n; ++i) {
            char ch = buf[i];
            if (ch == '\r') {
                continue; // Ignore CR per protocol specification
            }

            if (ch == '\n') {
                if (discarding_oversized_line) {
                    discarding_oversized_line = false;
                    line_buffer.clear();
                    continue;
                }

                std::string line = line_buffer;
                line_buffer.clear();

                if (line.empty()) {
                    continue; // Empty lines are ignored
                }

                bool should_quit = process_line(session, line);
                if (should_quit) {
                    disconnect_client(session);
                    return;
                }
            } else {
                if (discarding_oversized_line) {
                    continue;
                }

                line_buffer.push_back(ch);
                if (line_buffer.size() > ChatConstants::MAX_LINE_LENGTH) {
                    discarding_oversized_line = true;
                    session->send_raw(ChatConstants::ERR_LINE_TOO_LONG);
                }
            }
        }
    }

    disconnect_client(session);
}

bool ChatServer::process_line(std::shared_ptr<ClientSession> session, const std::string& line) {
    std::string cmd;
    std::string rest;
    size_t first_space = line.find(' ');
    if (first_space == std::string::npos) {
        cmd = line;
    } else {
        cmd = line.substr(0, first_space);
        rest = line.substr(first_space + 1);
    }

    // 1. Unknown Command Check
    static const std::set<std::string> KNOWN_COMMANDS = {
        "NICK", "JOIN", "PART", "MSG", "PRIVMSG", "LIST", "WHO", "PING", "QUIT"
    };
    if (KNOWN_COMMANDS.find(cmd) == KNOWN_COMMANDS.end()) {
        session->send_raw(ChatConstants::ERR_UNKNOWN_COMMAND);
        return false;
    }

    // 2. Registration State Check
    bool is_reg = false;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        is_reg = session->is_registered();
    }
    if (!is_reg && cmd != "NICK" && cmd != "PING" && cmd != "QUIT") {
        session->send_raw(ChatConstants::ERR_NOT_REGISTERED);
        return false;
    }

    // A separator without an argument is not a valid no-argument command.
    if (first_space != std::string::npos && rest.empty()) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }

    // 3. Dispatch to Specific Command Handlers
    if (cmd == "NICK")    return handle_nick(session, rest);
    if (cmd == "JOIN")    return handle_join(session, rest);
    if (cmd == "PART")    return handle_part(session, rest);
    if (cmd == "MSG")     return handle_msg(session, rest);
    if (cmd == "PRIVMSG") return handle_privmsg(session, rest);
    if (cmd == "LIST")    return handle_list(session, rest);
    if (cmd == "WHO")     return handle_who(session, rest);
    if (cmd == "PING")    return handle_ping(session, rest);
    if (cmd == "QUIT")    return handle_quit(session, rest);

    return false;
}

bool ChatServer::handle_nick(std::shared_ptr<ClientSession> session, const std::string& args) {
    if (args.empty() || args.find(' ') != std::string::npos || !Utils::is_valid_nick(args)) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }

    std::string nick = args;
    std::lock_guard<std::mutex> lock(state_mutex_);
    if (session->is_registered()) {
        session->send_raw(ChatConstants::ERR_ALREADY_REGISTERED);
        return false;
    }

    if (nick_to_id_.find(nick) != nick_to_id_.end()) {
        session->send_raw(ChatConstants::ERR_NICK_IN_USE);
        return false;
    }

    session->register_nick(nick);
    nick_to_id_[nick] = session->get_id();
    session->send_raw("OK NICK " + nick + "\n");
    return false;
}

bool ChatServer::handle_join(std::shared_ptr<ClientSession> session, const std::string& args) {
    if (args.empty() || args.find(' ') != std::string::npos || !Utils::is_valid_room(args)) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }

    std::string room_name = args;
    std::vector<std::shared_ptr<ClientSession>> members_to_notify;

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        if (session->is_in_room(room_name)) {
            session->send_raw(ChatConstants::ERR_ALREADY_IN_ROOM);
            return false;
        }

        Room& room = rooms_[room_name];
        if (room.get_name().empty()) {
            room = Room(room_name);
        }

        for (int member_id : room.get_members()) {
            auto it = clients_.find(member_id);
            if (it != clients_.end() && it->second->get_id() != session->get_id()) {
                members_to_notify.push_back(it->second);
            }
        }

        room.add_member(session->get_id());
        session->add_room(room_name);
    }

    session->send_raw("OK JOIN " + room_name + "\n");

    std::string event_msg = "EVENT JOIN " + room_name + " " + session->get_nick() + "\n";
    for (auto& member : members_to_notify) {
        member->send_raw(event_msg);
    }
    return false;
}

bool ChatServer::handle_part(std::shared_ptr<ClientSession> session, const std::string& args) {
    if (args.empty() || args.find(' ') != std::string::npos || !Utils::is_valid_room(args)) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }

    std::string room_name = args;
    std::vector<std::shared_ptr<ClientSession>> members_to_notify;

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        if (!session->is_in_room(room_name)) {
            session->send_raw(ChatConstants::ERR_NOT_IN_ROOM);
            return false;
        }

        session->remove_room(room_name);
        auto it = rooms_.find(room_name);
        if (it != rooms_.end()) {
            it->second.remove_member(session->get_id());
            for (int member_id : it->second.get_members()) {
                auto c_it = clients_.find(member_id);
                if (c_it != clients_.end()) {
                    members_to_notify.push_back(c_it->second);
                }
            }
        }
    }

    session->send_raw("OK PART " + room_name + "\n");

    std::string event_msg = "EVENT LEAVE " + room_name + " " + session->get_nick() + "\n";
    for (auto& member : members_to_notify) {
        member->send_raw(event_msg);
    }
    return false;
}

bool ChatServer::handle_msg(std::shared_ptr<ClientSession> session, const std::string& args) {
    size_t second_space = args.find(' ');
    if (second_space == std::string::npos) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }

    std::string room_name = args.substr(0, second_space);
    std::string text = args.substr(second_space + 1);

    if (!Utils::is_valid_room(room_name) || text.empty() || Utils::trim(text).empty()) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }

    uint64_t msg_id = 0;
    std::vector<std::shared_ptr<ClientSession>> members_to_notify;

    // Keep ID allocation and delivery under one lock to preserve room order.
    std::lock_guard<std::mutex> lock(state_mutex_);
    if (!session->is_in_room(room_name)) {
        session->send_raw(ChatConstants::ERR_NOT_IN_ROOM);
        return false;
    }

    auto it = rooms_.find(room_name);
    if (it == rooms_.end()) {
        session->send_raw(ChatConstants::ERR_NOT_IN_ROOM);
        return false;
    }

    msg_id = it->second.next_message_id();

    for (int member_id : it->second.get_members()) {
        if (member_id != session->get_id()) {
            auto c_it = clients_.find(member_id);
            if (c_it != clients_.end()) {
                members_to_notify.push_back(c_it->second);
            }
        }
    }

    session->send_raw("OK MSG " + room_name + " " + std::to_string(msg_id) + "\n");

    std::string broadcast_msg = "FROM " + room_name + " " + session->get_nick() + " " +
                                std::to_string(msg_id) + " " + text + "\n";
    for (auto& member : members_to_notify) {
        member->send_raw(broadcast_msg);
    }
    return false;
}

bool ChatServer::handle_privmsg(std::shared_ptr<ClientSession> session, const std::string& args) {
    size_t second_space = args.find(' ');
    if (second_space == std::string::npos) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }

    std::string target_nick = args.substr(0, second_space);
    std::string text = args.substr(second_space + 1);

    if (!Utils::is_valid_nick(target_nick) || text.empty() || Utils::trim(text).empty()) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }

    std::shared_ptr<ClientSession> target_session;

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        auto it = nick_to_id_.find(target_nick);
        if (it == nick_to_id_.end()) {
            session->send_raw(ChatConstants::ERR_NO_SUCH_NICK);
            return false;
        }

        auto c_it = clients_.find(it->second);
        if (c_it == clients_.end() || !c_it->second->is_registered()) {
            session->send_raw(ChatConstants::ERR_NO_SUCH_NICK);
            return false;
        }

        target_session = c_it->second;
    }

    session->send_raw("OK PRIVMSG " + target_nick + "\n");
    target_session->send_raw("PRIV " + session->get_nick() + " " + text + "\n");
    return false;
}

bool ChatServer::handle_list(std::shared_ptr<ClientSession> session, const std::string& args) {
    if (!args.empty()) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }

    std::vector<std::pair<std::string, size_t>> room_list;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (const auto& kv : rooms_) {
            room_list.push_back({kv.first, kv.second.get_member_count()});
        }
    }

    std::sort(room_list.begin(), room_list.end(), [](const auto& a, const auto& b) {
        return a.first < b.first;
    });

    std::string response = "OK LIST " + std::to_string(room_list.size()) + "\n";
    for (const auto& item : room_list) {
        response += "ROOM " + item.first + " " + std::to_string(item.second) + "\n";
    }

    // Atomic send protects from async event interleaving
    session->send_raw(response);
    return false;
}

bool ChatServer::handle_who(std::shared_ptr<ClientSession> session, const std::string& args) {
    if (args.empty() || args.find(' ') != std::string::npos || !Utils::is_valid_room(args)) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }

    std::string room_name = args;
    std::vector<std::string> member_nicks;

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        auto it = rooms_.find(room_name);
        if (it == rooms_.end()) {
            session->send_raw(ChatConstants::ERR_NO_SUCH_ROOM);
            return false;
        }

        for (int m_id : it->second.get_members()) {
            auto c_it = clients_.find(m_id);
            if (c_it != clients_.end() && c_it->second->is_registered()) {
                member_nicks.push_back(c_it->second->get_nick());
            }
        }
    }

    std::sort(member_nicks.begin(), member_nicks.end());

    std::string response = "OK WHO " + room_name + " " + std::to_string(member_nicks.size()) + "\n";
    for (const auto& nick : member_nicks) {
        response += "USER " + nick + "\n";
    }

    session->send_raw(response);
    return false;
}

bool ChatServer::handle_ping(std::shared_ptr<ClientSession> session, const std::string& args) {
    if (!args.empty()) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }
    session->send_raw(ChatConstants::PONG_RESP);
    return false;
}

bool ChatServer::handle_quit(std::shared_ptr<ClientSession> session, const std::string& args) {
    if (!args.empty()) {
        session->send_raw(ChatConstants::ERR_BAD_SYNTAX);
        return false;
    }
    session->send_raw(ChatConstants::QUIT_RESP);
    return true;
}

void ChatServer::disconnect_client(std::shared_ptr<ClientSession> session) {
    std::vector<std::pair<std::shared_ptr<ClientSession>, std::string>> leaves_to_notify;

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        if (session->is_disconnected()) {
            return;
        }
        session->mark_disconnected();

        if (session->is_registered()) {
            std::string nick = session->get_nick();
            nick_to_id_.erase(nick);

            for (const std::string& room_name : session->get_joined_rooms()) {
                auto it = rooms_.find(room_name);
                if (it != rooms_.end()) {
                    it->second.remove_member(session->get_id());
                    for (int m_id : it->second.get_members()) {
                        auto c_it = clients_.find(m_id);
                        if (c_it != clients_.end()) {
                            std::string event = "EVENT LEAVE " + room_name + " " + nick + "\n";
                            leaves_to_notify.push_back({c_it->second, event});
                        }
                    }
                }
            }
            session->clear_rooms();
        }

        clients_.erase(session->get_id());
    }

    for (auto& item : leaves_to_notify) {
        item.first->send_raw(item.second);
    }
}

