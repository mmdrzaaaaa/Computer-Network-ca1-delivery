#include "FtpServer.h"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <thread>
#include <atomic>
#include <algorithm>
#include "../common/utils.h"
#include "FtpConstants.h"
#include "ModeBHandler.h"

namespace fs = std::filesystem;

FtpServer::FtpServer(int port, const std::string& root_dir)
    : port_(port), root_dir_(root_dir) {}

FtpServer::~FtpServer() {
    stop();
}

bool FtpServer::init() {
    std::error_code ec;
    fs::create_directories(root_dir_, ec);

    server_sock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (!is_valid_socket(server_sock_)) {
        std::cerr << "Error: Failed to create socket" << std::endl;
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

void FtpServer::run() {
    if (!is_valid_socket(server_sock_)) {
        if (!init()) return;
    }

    is_running_ = true;
    std::cout << "ftp-server listening on port " << port_ << " (root: " << root_dir_ << ")" << std::endl;

    while (is_running_) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        socket_t client_sock = accept(server_sock_, reinterpret_cast<struct sockaddr*>(&client_addr), &client_len);

        if (!is_valid_socket(client_sock)) {
            continue;
        }

        std::thread(&FtpServer::handle_client, this, client_sock, client_addr).detach();
    }
}

void FtpServer::stop() {
    is_running_ = false;
    if (is_valid_socket(server_sock_)) {
        close_socket(server_sock_);
        server_sock_ = INVALID_SOCKET_VAL;
    }
}

void FtpServer::handle_client(socket_t ctrl_sock, sockaddr_in ctrl_addr) {
    FtpSession session(ctrl_sock, ctrl_addr);
    session.send_resp(FtpConstants::RESP_220_READY);

    char buf[2048];
    std::string line_buffer;

    while (is_running_) {
        int n = recv(ctrl_sock, buf, sizeof(buf), 0);
        if (n <= 0) {
            break;
        }

        for (int i = 0; i < n; ++i) {
            char ch = buf[i];
            if (ch == '\r') {
                continue;
            }

            if (ch == '\n') {
                std::string line = line_buffer;
                line_buffer.clear();

                if (line.empty()) {
                    continue;
                }

                bool should_quit = process_command(session, line);
                if (should_quit) {
                    return;
                }
            } else {
                line_buffer.push_back(ch);
            }
        }
    }
}

bool FtpServer::process_command(FtpSession& session, const std::string& line) {
    std::string cmd;
    std::string arg;
    bool has_arg = false;

    size_t first_space = line.find(' ');
    if (first_space == std::string::npos) {
        cmd = line;
    } else {
        cmd = line.substr(0, first_space);
        arg = line.substr(first_space + 1);
        has_arg = true;
    }

    std::string upper_cmd = Utils::to_upper(cmd);

    // 1. Check Unknown Command (Evaluated before login per spec)
    static const std::vector<std::string> KNOWN_COMMANDS = {
        "USER", "PASS", "MODE", "PASV", "LIST", "RETR", "STOR", "QUIT"
    };

    if (std::find(KNOWN_COMMANDS.begin(), KNOWN_COMMANDS.end(), upper_cmd) == KNOWN_COMMANDS.end()) {
        session.send_resp(FtpConstants::ERR_500_UNKNOWN);
        return false;
    }

    // 2. Commands permitted before login
    if (upper_cmd == "USER") return handle_user(session, arg, has_arg);
    if (upper_cmd == "PASS") return handle_pass(session, arg, has_arg);
    if (upper_cmd == "QUIT") return handle_quit(session);

    // 3. For all subsequent commands, client must be authenticated (530)
    if (!session.is_logged_in()) {
        session.send_resp(FtpConstants::ERR_530_NOT_LOGGED);
        return false;
    }

    if (upper_cmd == "MODE") return handle_mode(session, arg, has_arg);
    if (upper_cmd == "PASV") return handle_pasv(session);
    if (upper_cmd == "LIST") return handle_list(session);
    if (upper_cmd == "RETR") return handle_retr(session, arg, has_arg);
    if (upper_cmd == "STOR") return handle_stor(session, arg, has_arg);

    session.send_resp(FtpConstants::ERR_500_UNKNOWN);
    return false;
}

bool FtpServer::handle_user(FtpSession& session, const std::string& arg, bool has_arg) {
    if (!has_arg || arg.empty()) {
        session.send_resp(FtpConstants::ERR_501_SYNTAX);
        return false;
    }
    session.set_user(arg);
    session.send_resp(FtpConstants::RESP_331_PASS_REQ);
    return false;
}

bool FtpServer::handle_pass(FtpSession& session, const std::string&, bool) {
    if (!session.is_user_provided()) {
        session.send_resp(FtpConstants::ERR_503_SEQUENCE);
        return false;
    }
    session.set_logged_in(true);
    session.send_resp(FtpConstants::RESP_230_LOGGED_IN);
    return false;
}

bool FtpServer::handle_mode(FtpSession& session, const std::string& arg, bool has_arg) {
    if (!has_arg || arg.empty()) {
        session.send_resp(FtpConstants::ERR_501_SYNTAX);
        return false;
    }
    if (Utils::to_upper(arg) == "B") {
        session.set_mode(FtpConstants::MODE_BLOCK_B);
        session.send_resp(FtpConstants::RESP_200_OK);
    } else {
        session.send_resp(FtpConstants::ERR_504_NOT_IMPL);
    }
    return false;
}

bool FtpServer::handle_pasv(FtpSession& session) {
    std::string pasv_reply;
    if (session.open_pasv_listener(pasv_reply)) {
        session.send_resp(pasv_reply);
    } else {
        session.send_resp(FtpConstants::ERR_425_CANT_OPEN);
    }
    return false;
}

bool FtpServer::handle_list(FtpSession& session) {
    // Evaluation Order: 530 (checked) -> 503 -> 425
    if (session.get_mode() != FtpConstants::MODE_BLOCK_B) {
        session.send_resp(FtpConstants::ERR_503_SEQUENCE);
        return false;
    }
    if (!session.has_active_pasv()) {
        session.send_resp(FtpConstants::ERR_425_CANT_OPEN);
        return false;
    }

    session.send_resp(FtpConstants::RESP_150_OPEN_DATA);
    socket_t data_sock = session.accept_data_connection();
    session.close_pasv();

    if (!is_valid_socket(data_sock)) {
        session.send_resp(FtpConstants::ERR_426_CONN_CLOSED);
        return false;
    }

    // Build directory listing
    std::string listing;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(root_dir_, ec)) {
        if (entry.is_regular_file(ec)) {
            std::string filename = entry.path().filename().string();
            if (Utils::is_valid_ftp_filename(filename)) {
                uintmax_t file_size = entry.file_size(ec);
                listing += filename + " " + std::to_string(file_size) + "\n";
            }
        }
    }

    bool ok = ModeBHandler::send_stream(data_sock, listing.data(), listing.size());
    close_socket(data_sock);

    if (ok) {
        session.send_resp(FtpConstants::RESP_226_COMPLETE);
    } else {
        session.send_resp(FtpConstants::ERR_426_CONN_CLOSED);
    }
    return false;
}

bool FtpServer::handle_retr(FtpSession& session, const std::string& arg, bool has_arg) {
    // Evaluation Order: 530 (checked) -> 501 -> 553 -> 503 -> 425 -> 550
    if (!has_arg || arg.empty()) {
        session.send_resp(FtpConstants::ERR_501_SYNTAX);
        return false;
    }
    if (!Utils::is_valid_ftp_filename(arg)) {
        session.send_resp(FtpConstants::ERR_553_NAME_ERR);
        return false;
    }
    if (session.get_mode() != FtpConstants::MODE_BLOCK_B) {
        session.send_resp(FtpConstants::ERR_503_SEQUENCE);
        return false;
    }
    if (!session.has_active_pasv()) {
        session.send_resp(FtpConstants::ERR_425_CANT_OPEN);
        return false;
    }

    fs::path file_path = fs::path(root_dir_) / arg;
    std::error_code ec;
    if (!fs::exists(file_path, ec) || !fs::is_regular_file(file_path, ec)) {
        session.send_resp(FtpConstants::ERR_550_NOT_FOUND);
        return false;
    }

    session.send_resp(FtpConstants::RESP_150_OPEN_DATA);
    socket_t data_sock = session.accept_data_connection();
    session.close_pasv();

    if (!is_valid_socket(data_sock)) {
        session.send_resp(FtpConstants::ERR_426_CONN_CLOSED);
        return false;
    }

    std::ifstream file(file_path, std::ios::binary);
    if (!file.is_open()) {
        close_socket(data_sock);
        session.send_resp(FtpConstants::ERR_426_CONN_CLOSED);
        return false;
    }

    std::string content((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());
    file.close();

    bool ok = ModeBHandler::send_stream(data_sock, content.data(), content.size());
    close_socket(data_sock);

    if (ok) {
        session.send_resp(FtpConstants::RESP_226_COMPLETE);
    } else {
        session.send_resp(FtpConstants::ERR_426_CONN_CLOSED);
    }
    return false;
}

bool FtpServer::handle_stor(FtpSession& session, const std::string& arg, bool has_arg) {
    // Evaluation Order: 530 (checked) -> 501 -> 553 -> 503 -> 425
    if (!has_arg || arg.empty()) {
        session.send_resp(FtpConstants::ERR_501_SYNTAX);
        return false;
    }
    if (!Utils::is_valid_ftp_filename(arg)) {
        session.send_resp(FtpConstants::ERR_553_NAME_ERR);
        return false;
    }
    if (session.get_mode() != FtpConstants::MODE_BLOCK_B) {
        session.send_resp(FtpConstants::ERR_503_SEQUENCE);
        return false;
    }
    if (!session.has_active_pasv()) {
        session.send_resp(FtpConstants::ERR_425_CANT_OPEN);
        return false;
    }

    session.send_resp(FtpConstants::RESP_150_OPEN_DATA);
    socket_t data_sock = session.accept_data_connection();
    session.close_pasv();

    if (!is_valid_socket(data_sock)) {
        session.send_resp(FtpConstants::ERR_426_CONN_CLOSED);
        return false;
    }

    // Atomic STOR: write to temp file first
    static std::atomic<uint64_t> tmp_counter(0);
    std::string tmp_name = arg + ".tmp." + std::to_string(++tmp_counter) + "~";
    fs::path tmp_path = fs::path(root_dir_) / tmp_name;
    fs::path target_path = fs::path(root_dir_) / arg;

    bool success = ModeBHandler::receive_to_file(data_sock, tmp_path.string());
    close_socket(data_sock);

    if (success) {
        std::error_code ec;
        fs::rename(tmp_path, target_path, ec);
        if (ec) {
            fs::remove(tmp_path, ec);
            session.send_resp(FtpConstants::ERR_426_CONN_CLOSED);
        } else {
            session.send_resp(FtpConstants::RESP_226_COMPLETE);
        }
    } else {
        std::error_code ec;
        fs::remove(tmp_path, ec);
        session.send_resp(FtpConstants::ERR_426_CONN_CLOSED);
    }
    return false;
}

bool FtpServer::handle_quit(FtpSession& session) {
    session.send_resp(FtpConstants::RESP_221_GOODBYE);
    return true;
}

