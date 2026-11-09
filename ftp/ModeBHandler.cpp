#include "ModeBHandler.h"
#include <fstream>
#include <vector>
#include "FtpConstants.h"

bool ModeBHandler::send_stream(socket_t data_sock, const char* data, size_t total_size) {
    if (total_size == 0) {
        // Empty file or listing: single block with descriptor 0x40 and count 00 00
        uint8_t eof_block[3] = {FtpConstants::DESC_EOF, 0x00, 0x00};
        return send_all(data_sock, reinterpret_cast<const char*>(eof_block), 3);
    }

    size_t offset = 0;
    while (offset < total_size) {
        size_t remaining = total_size - offset;
        bool is_last = (remaining <= FtpConstants::MAX_BLOCK_CHUNK);
        size_t chunk_size = is_last ? remaining : FtpConstants::MAX_BLOCK_CHUNK;

        uint8_t header[3];
        header[0] = is_last ? FtpConstants::DESC_EOF : FtpConstants::DESC_DATA;
        header[1] = static_cast<uint8_t>((chunk_size >> 8) & 0xFF);
        header[2] = static_cast<uint8_t>(chunk_size & 0xFF);

        if (!send_all(data_sock, reinterpret_cast<const char*>(header), 3)) {
            return false;
        }
        if (!send_all(data_sock, data + offset, chunk_size)) {
            return false;
        }

        offset += chunk_size;
    }
    return true;
}

bool ModeBHandler::receive_to_file(socket_t data_sock, const std::string& out_filepath) {
    std::ofstream out(out_filepath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    std::vector<char> buffer(65536);

    while (true) {
        uint8_t header[3];
        if (!recv_exact(data_sock, reinterpret_cast<char*>(header), 3)) {
            out.close();
            return false;
        }

        uint8_t descriptor = header[0];
        uint16_t count = (static_cast<uint16_t>(header[1]) << 8) | static_cast<uint16_t>(header[2]);

        // Allowed descriptors: 0x00 and 0x40
        if (descriptor != FtpConstants::DESC_DATA && descriptor != FtpConstants::DESC_EOF) {
            out.close();
            return false;
        }

        if (count > 0) {
            if (count > buffer.size()) {
                buffer.resize(count);
            }
            if (!recv_exact(data_sock, buffer.data(), count)) {
                out.close();
                return false;
            }
            out.write(buffer.data(), count);
            if (!out.good()) {
                out.close();
                return false;
            }
        }

        if (descriptor == FtpConstants::DESC_EOF) {
            out.close();
            return true;
        }
    }
}

bool ModeBHandler::receive_to_string(socket_t data_sock, std::string& out_str) {
    out_str.clear();
    std::vector<char> buffer(65536);

    while (true) {
        uint8_t header[3];
        if (!recv_exact(data_sock, reinterpret_cast<char*>(header), 3)) {
            return false;
        }

        uint8_t descriptor = header[0];
        uint16_t count = (static_cast<uint16_t>(header[1]) << 8) | static_cast<uint16_t>(header[2]);

        if (descriptor != FtpConstants::DESC_DATA && descriptor != FtpConstants::DESC_EOF) {
            return false;
        }

        if (count > 0) {
            if (count > buffer.size()) {
                buffer.resize(count);
            }
            if (!recv_exact(data_sock, buffer.data(), count)) {
                return false;
            }
            out_str.append(buffer.data(), count);
        }

        if (descriptor == FtpConstants::DESC_EOF) {
            return true;
        }
    }
}

bool ModeBHandler::send_all(socket_t s, const char* data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = send(s, data + sent, static_cast<int>(len - sent), 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

bool ModeBHandler::recv_exact(socket_t s, char* data, size_t len) {
    size_t received = 0;
    while (received < len) {
        int n = recv(s, data + received, static_cast<int>(len - received), 0);
        if (n <= 0) return false;
        received += n;
    }
    return true;
}

