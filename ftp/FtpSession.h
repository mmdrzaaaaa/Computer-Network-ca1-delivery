#ifndef FTP_SESSION_H
#define FTP_SESSION_H

#include <string>
#include "../common/net_compat.h"
#include "FtpConstants.h"

class FtpSession {
public:
    FtpSession(socket_t ctrl_sock, sockaddr_in ctrl_addr);
    ~FtpSession();

    socket_t get_control_socket() const;
    const sockaddr_in& get_control_addr() const;

    bool is_user_provided() const;
    void set_user(const std::string& username);
    std::string get_username() const;

    bool is_logged_in() const;
    void set_logged_in(bool logged_in);

    FtpConstants::TransferMode get_mode() const;
    void set_mode(FtpConstants::TransferMode mode);

    bool has_active_pasv() const;
    bool open_pasv_listener(std::string& out_pasv_reply);
    socket_t accept_data_connection(int timeout_ms = 10000);
    void close_pasv();

    void send_resp(const std::string& msg);

private:
    socket_t ctrl_sock_ = INVALID_SOCKET_VAL;
    sockaddr_in ctrl_addr_{};

    bool user_provided_ = false;
    std::string username_;
    bool logged_in_ = false;
    FtpConstants::TransferMode mode_ = FtpConstants::MODE_NONE;

    bool pasv_active_ = false;
    socket_t pasv_listen_sock_ = INVALID_SOCKET_VAL;
    int pasv_port_ = 0;
};

#endif // FTP_SESSION_H

