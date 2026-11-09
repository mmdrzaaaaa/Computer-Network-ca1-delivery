CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -O2 -pthread
COMMON_SRCS = common/utils.cpp

# Detect OS
ifeq ($(OS),Windows_NT)
    LDFLAGS ?= -lws2_32
    EXT = .exe
else
    LDFLAGS ?= -pthread
    EXT =
endif

TARGETS = ping-server$(EXT) ping-client$(EXT) chat-server$(EXT) chat-client$(EXT) ftp-server$(EXT) ftp-client$(EXT)

all: $(TARGETS)

ping-server$(EXT): udp_pinger/PingServer.cpp udp_pinger/ping_server_main.cpp $(COMMON_SRCS)
	$(CXX) $(CXXFLAGS) udp_pinger/PingServer.cpp udp_pinger/ping_server_main.cpp $(COMMON_SRCS) -o $@ $(LDFLAGS)

ping-client$(EXT): udp_pinger/PingClient.cpp udp_pinger/ping_client_main.cpp $(COMMON_SRCS)
	$(CXX) $(CXXFLAGS) udp_pinger/PingClient.cpp udp_pinger/ping_client_main.cpp $(COMMON_SRCS) -o $@ $(LDFLAGS)

chat-server$(EXT): tcp_chat/ClientSession.cpp tcp_chat/Room.cpp tcp_chat/ChatServer.cpp tcp_chat/chat_server_main.cpp $(COMMON_SRCS)
	$(CXX) $(CXXFLAGS) tcp_chat/ClientSession.cpp tcp_chat/Room.cpp tcp_chat/ChatServer.cpp tcp_chat/chat_server_main.cpp $(COMMON_SRCS) -o $@ $(LDFLAGS)

chat-client$(EXT): tcp_chat/ChatClient.cpp tcp_chat/chat_client_main.cpp $(COMMON_SRCS)
	$(CXX) $(CXXFLAGS) tcp_chat/ChatClient.cpp tcp_chat/chat_client_main.cpp $(COMMON_SRCS) -o $@ $(LDFLAGS)

ftp-server$(EXT): ftp/ModeBHandler.cpp ftp/FtpSession.cpp ftp/FtpServer.cpp ftp/ftp_server_main.cpp $(COMMON_SRCS)
	$(CXX) $(CXXFLAGS) ftp/ModeBHandler.cpp ftp/FtpSession.cpp ftp/FtpServer.cpp ftp/ftp_server_main.cpp $(COMMON_SRCS) -o $@ $(LDFLAGS)

ftp-client$(EXT): ftp/ModeBHandler.cpp ftp/FtpClient.cpp ftp/ftp_client_main.cpp $(COMMON_SRCS)
	$(CXX) $(CXXFLAGS) ftp/ModeBHandler.cpp ftp/FtpClient.cpp ftp/ftp_client_main.cpp $(COMMON_SRCS) -o $@ $(LDFLAGS)

clean:
	rm -f $(TARGETS) *.o

.PHONY: all clean
