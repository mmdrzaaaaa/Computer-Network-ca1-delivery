#ifndef CHAT_CONSTANTS_H
#define CHAT_CONSTANTS_H

#include <string>

namespace ChatConstants {
    constexpr size_t MAX_LINE_LENGTH = 1024;
    inline const std::string GREETING = "HELLO UT-CHAT/1.0\n";
    inline const std::string PONG_RESP = "PONG\n";
    inline const std::string QUIT_RESP = "OK BYE\n";

    // Error Responses
    inline const std::string ERR_LINE_TOO_LONG     = "ERR 413 LINE_TOO_LONG\n";
    inline const std::string ERR_UNKNOWN_COMMAND   = "ERR 400 UNKNOWN_COMMAND\n";
    inline const std::string ERR_NOT_REGISTERED    = "ERR 401 NOT_REGISTERED\n";
    inline const std::string ERR_BAD_SYNTAX        = "ERR 400 BAD_SYNTAX\n";
    inline const std::string ERR_NOT_IN_ROOM       = "ERR 403 NOT_IN_ROOM\n";
    inline const std::string ERR_NO_SUCH_NICK      = "ERR 404 NO_SUCH_NICK\n";
    inline const std::string ERR_NO_SUCH_ROOM      = "ERR 404 NO_SUCH_ROOM\n";
    inline const std::string ERR_NICK_IN_USE       = "ERR 409 NICK_IN_USE\n";
    inline const std::string ERR_ALREADY_REGISTERED= "ERR 409 ALREADY_REGISTERED\n";
    inline const std::string ERR_ALREADY_IN_ROOM   = "ERR 409 ALREADY_IN_ROOM\n";
}

#endif // CHAT_CONSTANTS_H

