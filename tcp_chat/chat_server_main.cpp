#include <iostream>
#include "../common/net_compat.h"
#include "../common/utils.h"
#include "ChatServer.h"

int main(int argc, char* argv[]) {
    init_network();
    ignore_sigpipe();

    ArgParser parser(argc, argv);

    if (!parser.has("port")) {
        std::cerr << "Usage: chat-server --port P" << std::endl;
        cleanup_network();
        return 1;
    }

    int port = 0;
    if (!Utils::is_valid_port(parser.get("port"), port)) {
        std::cerr << "Error: Invalid port: " << parser.get("port") << std::endl;
        cleanup_network();
        return 1;
    }

    ChatServer server(port);
    if (!server.init()) {
        cleanup_network();
        return 1;
    }

    server.run();

    cleanup_network();
    return 0;
}

