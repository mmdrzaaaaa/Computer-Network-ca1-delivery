#include "FtpSession.h"

FtpSession::FtpSession(socket_t ctrl_sock, sockaddr_in ctrl_addr)
    : ctrl_sock_(ctrl_sock), ctrl_addr_(ctrl_addr) {}

FtpSession::~FtpSession() {
    close_pasv();
    if (is_valid_socket(ctrl_sock_)) {
        close_socket(ctrl_sock_);
        ctrl_sock_ = INVALID_SOCKET_VAL;
    }
}

socket_t FtpSession::get_control_socket() const {
    return ctrl_sock_;
}

const sockaddr_in& FtpSession::get_control_addr() const {
    return ctrl_addr_;
}

bool FtpSession::is_user_provided() const {
    return user_provided_;
}

void FtpSession::set_user(const std::string& username) {
    username_ = username;
    user_provided_ = true;
    logged_in_ = false;
}

std::string FtpSession::get_username() const {
    return username_;
}

bool FtpSession::is_logged_in() const {
    return logged_in_;
}

void FtpSession::set_logged_in(bool logged_in) {
    logged_in_ = logged_in;
}

FtpConstants::TransferMode FtpSession::get_mode() const {
    return mode_;
}

void FtpSession::set_mode(FtpConstants::TransferMode mode) {
    mode_ = mode;
}

bool FtpSession::has_active_pasv() const {
    return pasv_active_ && is_valid_socket(pasv_listen_sock_);
}

bool FtpSession::open_pasv_listener(std::string& out_pasv_reply) {
    close_pasv();

    pasv_listen_sock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (!is_valid_socket(pasv_listen_sock_)) {
        return false;
    }

    set_socket_reuseaddr(pasv_listen_sock_);

    sockaddr_in pasv_addr{};
    pasv_addr.sin_family = AF_INET;
    pasv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    pasv_addr.sin_port = 0; // OS assigns ephemeral port

    if (bind(pasv_listen_sock_, reinterpret_cast<struct sockaddr*>(&pasv_addr), sizeof(pasv_addr)) == SOCKET_ERROR_VAL ||
        listen(pasv_listen_sock_, 1) == SOCKET_ERROR_VAL) {
        close_pasv();
        return false;
    }

    socklen_t addr_len = sizeof(pasv_addr);
    getsockname(pasv_listen_sock_, reinterpret_cast<struct sockaddr*>(&pasv_addr), &addr_len);
    pasv_port_ = ntohs(pasv_addr.sin_port);

    sockaddr_in local_ctrl_addr{};
    socklen_t local_ctrl_len = sizeof(local_ctrl_addr);
    getsockname(ctrl_sock_, reinterpret_cast<struct sockaddr*>(&local_ctrl_addr), &local_ctrl_len);

    uint32_t ip = ntohl(local_ctrl_addr.sin_addr.s_addr);
    if (ip == INADDR_ANY || ip == 0) {
        ip = 0x7F000001; // 127.0.0.1
    }

    int h1 = (ip >> 24) & 0xFF;
    int h2 = (ip >> 16) & 0xFF;
    int h3 = (ip >> 8) & 0xFF;
    int h4 = ip & 0xFF;
    int p1 = (pasv_port_ >> 8) & 0xFF;
    int p2 = pasv_port_ & 0xFF;

    pasv_active_ = true;
    out_pasv_reply = "227 Entering Passive Mode (" +
                     std::to_string(h1) + "," + std::to_string(h2) + "," +
                     std::to_string(h3) + "," + std::to_string(h4) + "," +
                     std::to_string(p1) + "," + std::to_string(p2) + ")\r\n";
    return true;
}

socket_t FtpSession::accept_data_connection(int timeout_ms) {
    if (!has_active_pasv()) {
        return INVALID_SOCKET_VAL;
    }

    struct pollfd pfd{};
    pfd.fd = pasv_listen_sock_;
    pfd.events = POLLIN;

    int ret = net_poll(&pfd, 1, timeout_ms);
    if (ret <= 0 || !(pfd.revents & POLLIN)) {
        return INVALID_SOCKET_VAL;
    }

    sockaddr_in data_client_addr{};
    socklen_t data_len = sizeof(data_client_addr);
    return accept(pasv_listen_sock_, reinterpret_cast<struct sockaddr*>(&data_client_addr), &data_len);
}

void FtpSession::close_pasv() {
    if (is_valid_socket(pasv_listen_sock_)) {
        close_socket(pasv_listen_sock_);
        pasv_listen_sock_ = INVALID_SOCKET_VAL;
    }
    pasv_active_ = false;
    pasv_port_ = 0;
}

void FtpSession::send_resp(const std::string& msg) {
    std::string to_send = msg;
    if (to_send.size() < 2 || to_send.substr(to_send.size() - 2) != "\r\n") {
        if (!to_send.empty() && to_send.back() == '\n') {
            to_send.pop_back();
        }
        to_send += "\r\n";
    }

    int total = static_cast<int>(to_send.size());
    int sent = 0;
    while (sent < total) {
        int n = send(ctrl_sock_, to_send.c_str() + sent, total - sent, 0);
        if (n <= 0) break;
        sent += n;
    }
}

