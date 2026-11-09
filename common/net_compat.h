#ifndef NET_COMPAT_H
#define NET_COMPAT_H

#include <iostream>
#include <string>
#include <cstring>
#include <cstdint>

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>
    #include <io.h>

    typedef SOCKET socket_t;
    #define INVALID_SOCKET_VAL INVALID_SOCKET
    #define SOCKET_ERROR_VAL   SOCKET_ERROR
    typedef int socklen_t;

    inline void init_network() {
        WSADATA wsaData;
        int res = WSAStartup(MAKEWORD(2, 2), &wsaData);
        if (res != 0) {
            std::cerr << "WSAStartup failed with error: " << res << std::endl;
        }
    }

    inline void cleanup_network() {
        WSACleanup();
    }

    inline bool is_valid_socket(socket_t s) {
        return s != INVALID_SOCKET;
    }

    inline int close_socket(socket_t s) {
        return closesocket(s);
    }

    inline int net_poll(struct pollfd* fds, unsigned long nfds, int timeout_ms) {
        fd_set readfds;
        fd_set writefds;
        fd_set exceptfds;
        FD_ZERO(&readfds);
        FD_ZERO(&writefds);
        FD_ZERO(&exceptfds);
        for (unsigned long i = 0; i < nfds; ++i) {
            if (fds[i].events & POLLIN) FD_SET(fds[i].fd, &readfds);
            if (fds[i].events & POLLOUT) FD_SET(fds[i].fd, &writefds);
            fds[i].revents = 0;
        }
        struct timeval tv;
        struct timeval* ptv = nullptr;
        if (timeout_ms >= 0) {
            tv.tv_sec = timeout_ms / 1000;
            tv.tv_usec = (timeout_ms % 1000) * 1000;
            ptv = &tv;
        }
        int res = select(0, &readfds, &writefds, &exceptfds, ptv);
        if (res > 0) {
            for (unsigned long i = 0; i < nfds; ++i) {
                if (FD_ISSET(fds[i].fd, &readfds)) fds[i].revents |= POLLIN;
                if (FD_ISSET(fds[i].fd, &writefds)) fds[i].revents |= POLLOUT;
            }
        }
        return res;
    }

    inline void ignore_sigpipe() {
        // No SIGPIPE on Windows
    }

    inline int set_socket_blocking(socket_t s, bool blocking) {
        u_long mode = blocking ? 0 : 1;
        return ioctlsocket(s, FIONBIO, &mode);
    }

    inline int set_socket_reuseaddr(socket_t s) {
        BOOL opt = TRUE;
        return setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
    }

#else
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <poll.h>
    #include <fcntl.h>
    #include <netdb.h>
    #include <signal.h>
    #include <errno.h>

    typedef int socket_t;
    #define INVALID_SOCKET_VAL (-1)
    #define SOCKET_ERROR_VAL   (-1)

    inline void init_network() {
        // Nothing needed on POSIX
    }

    inline void cleanup_network() {
        // Nothing needed on POSIX
    }

    inline bool is_valid_socket(socket_t s) {
        return s >= 0;
    }

    inline int close_socket(socket_t s) {
        return close(s);
    }

    inline int net_poll(struct pollfd* fds, nfds_t nfds, int timeout_ms) {
        return poll(fds, nfds, timeout_ms);
    }

    inline void ignore_sigpipe() {
        signal(SIGPIPE, SIG_IGN);
    }

    inline int set_socket_blocking(socket_t s, bool blocking) {
        int flags = fcntl(s, F_GETFL, 0);
        if (flags == -1) return -1;
        flags = blocking ? (flags & ~O_NONBLOCK) : (flags | O_NONBLOCK);
        return fcntl(s, F_SETFL, flags);
    }

    inline int set_socket_reuseaddr(socket_t s) {
        int opt = 1;
        return setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    }

#endif

#endif // NET_COMPAT_H
