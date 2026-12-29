#pragma once
// The socket calls of tcp.cpp and udp.cpp under one set of names, for .cpp files of this folder only. winsock2.h has to
// come before windows.h, which would bring in the old winsock.h. Only functions XP has: no WSAPoll, no inet_pton.
// Elsewhere BSD sockets behind the same names.
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#endif
#include <string>

namespace gruntz::net {

#ifdef _WIN32
using SocketLen = int;
inline int nfds_of(SOCKET) {
    return 0;  // Winsock ignoriert das Argument
}
inline int last_socket_error() {
    return WSAGetLastError();
}
inline bool would_block() {
    return WSAGetLastError() == WSAEWOULDBLOCK;
}
inline bool connect_pending() {
    return WSAGetLastError() == WSAEWOULDBLOCK;
}
#else
// The names of Winsock. NOLINTBEGIN(readability-identifier-naming)
using SOCKET = int;
using SocketLen = socklen_t;
constexpr SOCKET INVALID_SOCKET = -1;
constexpr int SOCKET_ERROR = -1;
constexpr int SD_SEND = SHUT_WR;
inline int closesocket(SOCKET s) {
    return close(s);
}
inline void WSACleanup() {}
// NOLINTEND(readability-identifier-naming)
inline int nfds_of(SOCKET s) {
    return s + 1;
}
inline int last_socket_error() {
    return errno;
}
inline bool would_block() {
    return errno == EWOULDBLOCK || errno == EAGAIN;
}
inline bool connect_pending() {
    return errno == EINPROGRESS;
}
#endif

#ifdef _WIN32
// WSAStartup zählt selbst mit: jedes Objekt hält Winsock für seine Lebenszeit offen.
inline bool wsa_start() {
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

inline bool set_nonblocking(SOCKET s) {
    u_long on = 1;
    return ioctlsocket(s, FIONBIO, &on) == 0;
}

inline std::string socket_error(const char* what) {
    return std::string(what) + " (Winsock " + std::to_string(WSAGetLastError()) + ")";
}
#else
inline bool wsa_start() {
    return true;
}

inline bool set_nonblocking(SOCKET s) {
    const int flags = fcntl(s, F_GETFL, 0);
    if (flags < 0 || fcntl(s, F_SETFL, flags | O_NONBLOCK) != 0) return false;
    // Kein SIGPIPE, wenn das Gegenüber weg ist: send meldet dann nur einen Fehler.
#ifdef __APPLE__
    const int on = 1;
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
    return true;
}

inline std::string socket_error(const char* what) {
    return std::string(what) + " (errno " + std::to_string(errno) + ")";
}
#endif

}  // namespace gruntz::net
