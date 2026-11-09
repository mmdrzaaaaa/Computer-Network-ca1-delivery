#!/bin/bash
set -e

echo "=== Building UT-Chat Network Assignment Projects ==="

CXX=${CXX:-g++}
CXXFLAGS="-std=c++17 -Wall -Wextra -O2 -pthread"
COMMON_SRCS="common/utils.cpp"

if [[ "$OSTYPE" == "msys" || "$OSTYPE" == "win32" ]]; then
    LDFLAGS="-lws2_32"
    EXT=".exe"
else
    LDFLAGS="-pthread"
    EXT=""
fi

echo "Compiling ping-server..."
$CXX $CXXFLAGS udp_pinger/PingServer.cpp udp_pinger/ping_server_main.cpp $COMMON_SRCS -o ping-server$EXT $LDFLAGS

echo "Compiling ping-client..."
$CXX $CXXFLAGS udp_pinger/PingClient.cpp udp_pinger/ping_client_main.cpp $COMMON_SRCS -o ping-client$EXT $LDFLAGS

echo "Compiling chat-server..."
$CXX $CXXFLAGS tcp_chat/ClientSession.cpp tcp_chat/Room.cpp tcp_chat/ChatServer.cpp tcp_chat/chat_server_main.cpp $COMMON_SRCS -o chat-server$EXT $LDFLAGS

echo "Compiling chat-client..."
$CXX $CXXFLAGS tcp_chat/ChatClient.cpp tcp_chat/chat_client_main.cpp $COMMON_SRCS -o chat-client$EXT $LDFLAGS

echo "Compiling ftp-server..."
$CXX $CXXFLAGS ftp/ModeBHandler.cpp ftp/FtpSession.cpp ftp/FtpServer.cpp ftp/ftp_server_main.cpp $COMMON_SRCS -o ftp-server$EXT $LDFLAGS

echo "Compiling ftp-client..."
$CXX $CXXFLAGS ftp/ModeBHandler.cpp ftp/FtpClient.cpp ftp/ftp_client_main.cpp $COMMON_SRCS -o ftp-client$EXT $LDFLAGS

echo "=== Build Completed Successfully! ==="
