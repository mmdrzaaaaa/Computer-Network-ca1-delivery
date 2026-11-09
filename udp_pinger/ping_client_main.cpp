#include <iostream>
#include "../common/net_compat.h"
#include "../common/utils.h"
#include "PingClient.h"

int main(int argc, char* argv[]) {
    init_network();
    ignore_sigpipe();

    ArgParser parser(argc, argv);

    std::string host = parser.get("host", "127.0.0.1");

    if (!parser.has("port")) {
        std::cerr << "Usage: ping-client --host H --port P [--count N] [--timeout MS] [--interval MS]" << std::endl;
        cleanup_network();
        return 1;
    }

    int port = 0;
    if (!Utils::is_valid_port(parser.get("port"), port)) {
        std::cerr << "Error: Invalid port number: " << parser.get("port") << std::endl;
        cleanup_network();
        return 1;
    }

    int count = parser.get_int("count", 10);
    if (count <= 0) {
        std::cerr << "Error: Count must be positive" << std::endl;
        cleanup_network();
        return 1;
    }

    int timeout_ms = parser.get_int("timeout", 1000);
    if (timeout_ms < 0) {
        std::cerr << "Error: Timeout cannot be negative" << std::endl;
        cleanup_network();
        return 1;
    }

    int interval_ms = parser.get_int("interval", 0);
    if (interval_ms < 0) {
        std::cerr << "Error: Interval cannot be negative" << std::endl;
        cleanup_network();
        return 1;
    }

    PingClient client(host, port, count, timeout_ms, interval_ms);
    if (!client.init()) {
        cleanup_network();
        return 1;
    }

    client.run();

    cleanup_network();
    return 0;
}

