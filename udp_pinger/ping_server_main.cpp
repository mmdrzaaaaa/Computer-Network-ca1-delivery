#include <iostream>
#include "../common/net_compat.h"
#include "../common/utils.h"
#include "PingServer.h"

int main(int argc, char* argv[]) {
    init_network();
    ignore_sigpipe();

    ArgParser parser(argc, argv);

    if (!parser.has("port")) {
        std::cerr << "Usage: ping-server --port P --loss L [--seed S]" << std::endl;
        cleanup_network();
        return 1;
    }

    int port = 0;
    if (!Utils::is_valid_port(parser.get("port"), port)) {
        std::cerr << "Error: Invalid port number: " << parser.get("port") << std::endl;
        cleanup_network();
        return 1;
    }

    double loss = 0.0;
    if (parser.has("loss")) {
        if (!Utils::is_valid_loss(parser.get("loss"), loss)) {
            std::cerr << "Error: Invalid loss value: " << parser.get("loss") << std::endl;
            cleanup_network();
            return 1;
        }
    }

    unsigned int seed = 0;
    bool has_seed = false;
    if (parser.has("seed")) {
        try {
            seed = static_cast<unsigned int>(std::stoul(parser.get("seed")));
            has_seed = true;
        } catch (...) {
            std::cerr << "Error: Invalid seed value: " << parser.get("seed") << std::endl;
            cleanup_network();
            return 1;
        }
    }

    PingServer server(port, loss, seed, has_seed);
    if (!server.init()) {
        cleanup_network();
        return 1;
    }

    server.run();

    cleanup_network();
    return 0;
}

