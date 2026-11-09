#ifndef FTP_CLIENT_H
#define FTP_CLIENT_H

#include <string>
#include "../common/net_compat.h"

class FtpClient {
public:
    FtpClient(const std::string& host, int port);
    ~FtpClient();

    bool connect_server();
    void run_interactive();
    void close_connection();

private:
    std::string host_;
    int port_;
    socket_t ctrl_sock_ = INVALID_SOCKET_VAL;

    void send_command(const std::string& cmd);
    std::string read_response();
    bool parse_pasv_response(const std::string& resp, std::string& out_ip, int& out_port);
    socket_t connect_data_socket();

    void handle_list();
    void handle_retr(const std::string& filename);
    void handle_stor(const std::string& filename);
};

#endif // FTP_CLIENT_H

