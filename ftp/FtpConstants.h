#ifndef FTP_CONSTANTS_H
#define FTP_CONSTANTS_H

#include <string>
#include <cstdint>

namespace FtpConstants {
    constexpr size_t MAX_BLOCK_CHUNK = 1024;
    constexpr uint8_t DESC_DATA = 0x00;
    constexpr uint8_t DESC_EOF  = 0x40;

    enum TransferMode {
        MODE_NONE,
        MODE_BLOCK_B
    };

    inline const std::string RESP_220_READY      = "220 UT-FTP ready\r\n";
    inline const std::string RESP_200_OK         = "200 OK\r\n";
    inline const std::string RESP_230_LOGGED_IN  = "230 Logged in\r\n";
    inline const std::string RESP_331_PASS_REQ   = "331 Password required\r\n";
    inline const std::string RESP_150_OPEN_DATA  = "150 Opening data connection\r\n";
    inline const std::string RESP_226_COMPLETE   = "226 Transfer complete\r\n";
    inline const std::string RESP_221_GOODBYE    = "221 Goodbye\r\n";

    // Error Responses
    inline const std::string ERR_500_UNKNOWN     = "500 UNKNOWN_COMMAND\r\n";
    inline const std::string ERR_501_SYNTAX      = "501 SYNTAX_ERROR_PARAMS\r\n";
    inline const std::string ERR_503_SEQUENCE    = "503 BAD_SEQUENCE\r\n";
    inline const std::string ERR_504_NOT_IMPL    = "504 COMMAND_NOT_IMPLEMENTED\r\n";
    inline const std::string ERR_530_NOT_LOGGED  = "530 NOT_LOGGED_IN\r\n";
    inline const std::string ERR_550_NOT_FOUND   = "550 FILE_NOT_FOUND\r\n";
    inline const std::string ERR_553_NAME_ERR    = "553 NAME_NOT_ALLOWED\r\n";
    inline const std::string ERR_425_CANT_OPEN   = "425 CANT_OPEN_DATA_CONNECTION\r\n";
    inline const std::string ERR_426_CONN_CLOSED = "426 CONNECTION_CLOSED\r\n";
}

#endif // FTP_CONSTANTS_H

