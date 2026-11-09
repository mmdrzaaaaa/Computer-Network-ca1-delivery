#include <iostream>
#include "../common/net_compat.h"
#include "../common/utils.h"
#include "FtpClient.h"

int main(int argc, char* argv[]) {
    init_network();
    ignore_sigpipe();

    ArgParser parser(argc, argv);

    std::string host = parser.get("host", "127.0.0.1");

    if (!parser.has("port")) {
        std::cerr << "Usage: ftp-client --host H --port P" << std::endl;
        cleanup_network();
        return 1;
    }

    int port = 0;
    if (!Utils::is_valid_port(parser.get("port"), port)) {
        std::cerr << "Error: Invalid port: " << parser.get("port") << std::endl;
        cleanup_network();
        return 1;
    }

    FtpClient client(host, port);
    if (!client.connect_server()) {
        cleanup_network();
        return 1;
    }

    client.run_interactive();
    client.close_connection();

    cleanup_network();
    return 0;
}

