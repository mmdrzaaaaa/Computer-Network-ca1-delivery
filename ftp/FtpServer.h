#ifndef FTP_SERVER_H
#define FTP_SERVER_H

#include <string>
#include "../common/net_compat.h"
#include "FtpSession.h"

class FtpServer {
public:
    FtpServer(int port, const std::string& root_dir);
    ~FtpServer();

    bool init();
    void run();
    void stop();

private:
    int port_;
    std::string root_dir_;
    socket_t server_sock_ = INVALID_SOCKET_VAL;
    bool is_running_ = false;

    void handle_client(socket_t ctrl_sock, sockaddr_in ctrl_addr);
    bool process_command(FtpSession& session, const std::string& line);

    // Command Handlers
    bool handle_user(FtpSession& session, const std::string& arg, bool has_arg);
    bool handle_pass(FtpSession& session, const std::string& arg, bool has_arg);
    bool handle_mode(FtpSession& session, const std::string& arg, bool has_arg);
    bool handle_pasv(FtpSession& session);
    bool handle_list(FtpSession& session);
    bool handle_retr(FtpSession& session, const std::string& arg, bool has_arg);
    bool handle_stor(FtpSession& session, const std::string& arg, bool has_arg);
    bool handle_quit(FtpSession& session);
};

#endif // FTP_SERVER_H

