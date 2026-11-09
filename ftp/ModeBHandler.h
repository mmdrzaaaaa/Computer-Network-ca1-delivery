#ifndef MODE_B_HANDLER_H
#define MODE_B_HANDLER_H

#include <string>
#include <cstdint>
#include "../common/net_compat.h"

class ModeBHandler {
public:
    static bool send_stream(socket_t data_sock, const char* data, size_t total_size);
    static bool receive_to_file(socket_t data_sock, const std::string& out_filepath);
    static bool receive_to_string(socket_t data_sock, std::string& out_str);

private:
    static bool send_all(socket_t s, const char* data, size_t len);
    static bool recv_exact(socket_t s, char* data, size_t len);
};

#endif // MODE_B_HANDLER_H

