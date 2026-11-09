#include "FtpClient.h"
#include <iostream>
#include <fstream>
#include <regex>
#include "../common/utils.h"
#include "ModeBHandler.h"

FtpClient::FtpClient(const std::string& host, int port)
    : host_(host), port_(port) {}

FtpClient::~FtpClient() {
    close_connection();
}

bool FtpClient::connect_server() {
    ctrl_sock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (!is_valid_socket(ctrl_sock_)) {
        std::cerr << "Error: Failed to create socket" << std::endl;
        return false;
    }

    sockaddr_in srv_addr{};
    srv_addr.sin_family = AF_INET;
    srv_addr.sin_port = htons(port_);
    if (inet_pton(AF_INET, host_.c_str(), &srv_addr.sin_addr) <= 0) {
        std::cerr << "Error: Invalid host address: " << host_ << std::endl;
        return false;
    }

    if (connect(ctrl_sock_, reinterpret_cast<struct sockaddr*>(&srv_addr), sizeof(srv_addr)) == SOCKET_ERROR_VAL) {
        std::cerr << "Error: Failed to connect to FTP server " << host_ << ":" << port_ << std::endl;
        return false;
    }

    std::string greeting = read_response();
    std::cout << greeting;
    return true;
}

void FtpClient::run_interactive() {
    std::string line;
    while (std::getline(std::cin, line)) {
        std::string trimmed = Utils::trim(line);
        if (trimmed.empty()) {
            continue;
        }

        std::string cmd;
        std::string arg;
        size_t sp = trimmed.find(' ');
        if (sp == std::string::npos) {
            cmd = trimmed;
        } else {
            cmd = trimmed.substr(0, sp);
            arg = trimmed.substr(sp + 1);
        }

        std::string upper_cmd = Utils::to_upper(cmd);

        if (upper_cmd == "LIST") {
            handle_list();
        } else if (upper_cmd == "RETR") {
            handle_retr(arg);
        } else if (upper_cmd == "STOR") {
            handle_stor(arg);
        } else {
            send_command(trimmed);
            std::string resp = read_response();
            std::cout << resp;
            if (upper_cmd == "QUIT") {
                break;
            }
        }
    }
}

void FtpClient::close_connection() {
    if (is_valid_socket(ctrl_sock_)) {
        close_socket(ctrl_sock_);
        ctrl_sock_ = INVALID_SOCKET_VAL;
    }
}

void FtpClient::send_command(const std::string& cmd) {
    std::string to_send = cmd + "\r\n";
    int total = static_cast<int>(to_send.size());
    int sent = 0;
    while (sent < total) {
        int n = send(ctrl_sock_, to_send.c_str() + sent, total - sent, 0);
        if (n <= 0) break;
        sent += n;
    }
}

std::string FtpClient::read_response() {
    std::string line;
    char ch;
    while (recv(ctrl_sock_, &ch, 1, 0) > 0) {
        line.push_back(ch);
        if (ch == '\n') {
            break;
        }
    }
    return line;
}

bool FtpClient::parse_pasv_response(const std::string& resp, std::string& out_ip, int& out_port) {
    // 227 Entering Passive Mode (h1,h2,h3,h4,p1,p2)
    std::regex re(R"(\((\d+),(\d+),(\d+),(\d+),(\d+),(\d+)\))");
    std::smatch match;
    if (std::regex_search(resp, match, re) && match.size() == 7) {
        out_ip = match[1].str() + "." + match[2].str() + "." + match[3].str() + "." + match[4].str();
        int p1 = std::stoi(match[5].str());
        int p2 = std::stoi(match[6].str());
        out_port = p1 * 256 + p2;
        return true;
    }
    return false;
}

socket_t FtpClient::connect_data_socket() {
    send_command("PASV");
    std::string pasv_resp = read_response();
    std::cout << pasv_resp;

    std::string data_ip;
    int data_port = 0;
    if (!parse_pasv_response(pasv_resp, data_ip, data_port)) {
        std::cerr << "Error: Failed to parse PASV response" << std::endl;
        return INVALID_SOCKET_VAL;
    }

    socket_t data_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (!is_valid_socket(data_sock)) {
        return INVALID_SOCKET_VAL;
    }

    sockaddr_in data_addr{};
    data_addr.sin_family = AF_INET;
    data_addr.sin_port = htons(data_port);
    inet_pton(AF_INET, data_ip.c_str(), &data_addr.sin_addr);

    if (connect(data_sock, reinterpret_cast<struct sockaddr*>(&data_addr), sizeof(data_addr)) == SOCKET_ERROR_VAL) {
        std::cerr << "Error: Failed to connect to data port " << data_port << std::endl;
        close_socket(data_sock);
        return INVALID_SOCKET_VAL;
    }

    return data_sock;
}

void FtpClient::handle_list() {
    socket_t data_sock = connect_data_socket();
    if (!is_valid_socket(data_sock)) return;

    send_command("LIST");
    std::string resp150 = read_response();
    std::cout << resp150;

    if (resp150.rfind("150", 0) != 0) {
        close_socket(data_sock);
        return;
    }

    std::string listing;
    ModeBHandler::receive_to_string(data_sock, listing);
    close_socket(data_sock);

    std::cout << listing;

    std::string resp226 = read_response();
    std::cout << resp226;
}

void FtpClient::handle_retr(const std::string& filename) {
    if (filename.empty()) {
        send_command("RETR");
        std::cout << read_response();
        return;
    }

    socket_t data_sock = connect_data_socket();
    if (!is_valid_socket(data_sock)) return;

    send_command("RETR " + filename);
    std::string resp = read_response();
    std::cout << resp;

    if (resp.rfind("150", 0) != 0) {
        close_socket(data_sock);
        return;
    }

    bool ok = ModeBHandler::receive_to_file(data_sock, filename);
    close_socket(data_sock);

    std::string resp226 = read_response();
    std::cout << resp226;
    if (!ok) {
        std::cerr << "Error receiving file data" << std::endl;
    }
}

void FtpClient::handle_stor(const std::string& filename) {
    if (filename.empty()) {
        send_command("STOR");
        std::cout << read_response();
        return;
    }

    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Local file not found: " << filename << std::endl;
        return;
    }

    std::string content((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());
    file.close();

    socket_t data_sock = connect_data_socket();
    if (!is_valid_socket(data_sock)) return;

    send_command("STOR " + filename);
    std::string resp = read_response();
    std::cout << resp;

    if (resp.rfind("150", 0) != 0) {
        close_socket(data_sock);
        return;
    }

    ModeBHandler::send_stream(data_sock, content.data(), content.size());
    close_socket(data_sock);

    std::string resp226 = read_response();
    std::cout << resp226;
}

