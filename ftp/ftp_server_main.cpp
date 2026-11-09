#include <iostream>
#include "../common/net_compat.h"
#include "../common/utils.h"
#include "FtpServer.h"

int main(int argc, char* argv[]) {
    init_network();
    ignore_sigpipe();

    ArgParser parser(argc, argv);

    if (!parser.has("port") || !parser.has("root")) {
        std::cerr << "Usage: ftp-server --port P --root DIR" << std::endl;
        cleanup_network();
        return 1;
    }

    int port = 0;
    if (!Utils::is_valid_port(parser.get("port"), port)) {
        std::cerr << "Error: Invalid port: " << parser.get("port") << std::endl;
        cleanup_network();
        return 1;
    }

    std::string root = parser.get("root");
    if (root.empty()) {
        std::cerr << "Error: Root directory cannot be empty" << std::endl;
        cleanup_network();
        return 1;
    }

    FtpServer server(port, root);
    if (!server.init()) {
        cleanup_network();
        return 1;
    }

    server.run();

    cleanup_network();
    return 0;
}

