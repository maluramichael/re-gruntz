// winsock2.h vor allem anderen, sonst zöge windows.h das alte winsock.h herein. Nur Funktionen, die XP hat: kein
// WSAPoll, kein inet_pton. Unter macOS BSD-Sockets, mit denselben Namen über die kleine Schicht unten.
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

#include "net/tcp.h"

#include <algorithm>

namespace gruntz::net {

namespace {

#ifdef _WIN32
using SocketLen = int;
int nfds_of(SOCKET) {
    return 0;  // Winsock ignoriert das Argument
}
bool would_block() {
    return WSAGetLastError() == WSAEWOULDBLOCK;
}
bool connect_pending() {
    return WSAGetLastError() == WSAEWOULDBLOCK;
}
#else
using SOCKET = int;
using SocketLen = socklen_t;
constexpr SOCKET INVALID_SOCKET = -1;
constexpr int SOCKET_ERROR = -1;
constexpr int SD_SEND = SHUT_WR;
int closesocket(SOCKET s) {
    return close(s);
}
int nfds_of(SOCKET s) {
    return s + 1;
}
bool would_block() {
    return errno == EWOULDBLOCK || errno == EAGAIN;
}
bool connect_pending() {
    return errno == EINPROGRESS;
}
#endif

constexpr size_t kMaxPending = 256 * 1024;  // so viel darf auf Senden oder Auswerten warten, dann ist Schluss

#ifdef _WIN32
// WSAStartup zählt selbst mit: jedes Objekt hält Winsock für seine Lebenszeit offen.
bool wsa_start() {
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

bool set_nonblocking(SOCKET s) {
    u_long on = 1;
    return ioctlsocket(s, FIONBIO, &on) == 0;
}

std::string socket_error(const char* what) {
    return std::string(what) + " (Winsock " + std::to_string(WSAGetLastError()) + ")";
}
#else
bool wsa_start() {
    return true;
}
void WSACleanup() {}

bool set_nonblocking(SOCKET s) {
    const int flags = fcntl(s, F_GETFL, 0);
    if (flags < 0 || fcntl(s, F_SETFL, flags | O_NONBLOCK) != 0) return false;
    // Kein SIGPIPE, wenn das Gegenüber weg ist: send meldet dann nur einen Fehler.
#ifdef __APPLE__
    const int on = 1;
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
    return true;
}

std::string socket_error(const char* what) {
    return std::string(what) + " (errno " + std::to_string(errno) + ")";
}
#endif

void set_nodelay(SOCKET s) {
    // Züge sind klein und eilig: nicht auf volle Pakete warten.
    const int on = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&on), sizeof(on));
}

class TcpLink : public Link {
public:
    // Übernimmt den Socket und eine offene Winsock-Referenz.
    TcpLink(SOCKET s, bool connecting) : socket_(s), connecting_(connecting) {}
    ~TcpLink() override {
        TcpLink::close();
        WSACleanup();
    }
    TcpLink(const TcpLink&) = delete;
    TcpLink& operator=(const TcpLink&) = delete;

    bool send(const Bytes& message) override {
        if (socket_ == INVALID_SOCKET || message.empty() || message.size() > kMaxMessage) return false;
        if (out_.size() + message.size() + 2 > kMaxPending) {
            drop();
            return false;
        }
        out_.push_back(uint8_t(message.size() & 255));
        out_.push_back(uint8_t(message.size() >> 8));
        out_.insert(out_.end(), message.begin(), message.end());
        flush();
        return socket_ != INVALID_SOCKET;
    }

    bool receive(Bytes& message) override {
        pump();
        if (in_.size() < 2) return false;
        const size_t n = size_t(in_[0]) | size_t(in_[1]) << 8;
        if (n == 0 || n > kMaxMessage) {  // kaputter Rahmen: nichts davon ist mehr brauchbar
            drop();
            in_.clear();
            return false;
        }
        if (in_.size() < 2 + n) return false;
        message.assign(in_.begin() + 2, in_.begin() + std::ptrdiff_t(2 + n));
        in_.erase(in_.begin(), in_.begin() + std::ptrdiff_t(2 + n));
        return true;
    }

    bool open() const override {
        if (socket_ != INVALID_SOCKET) return true;
        // Zu: nur noch offen, solange eine ganze Nachricht wartet.
        return in_.size() >= 2 && in_.size() >= 2 + (size_t(in_[0]) | size_t(in_[1]) << 8);
    }

    void close() override {
        if (socket_ == INVALID_SOCKET) return;
        flush();
        if (socket_ != INVALID_SOCKET) {
            // Erst das Senden beenden und Ungelesenes abholen: ein closesocket mit Daten im Empfangspuffer bricht die
            // Verbindung ab und das Gegenüber verlöre die letzte Nachricht.
            shutdown(socket_, SD_SEND);
            char sink[512];
            for (int i = 0; i < 64 && recv(socket_, sink, sizeof(sink), 0) > 0; ++i) {
            }
            drop();
        }
        in_.clear();
    }

private:
    void drop() {
        if (socket_ != INVALID_SOCKET) closesocket(socket_);
        socket_ = INVALID_SOCKET;
        out_.clear();
    }

    // true, sobald die Verbindung steht.
    bool connected() {
        if (socket_ == INVALID_SOCKET) return false;
        if (!connecting_) return true;
        fd_set write, failed;
        FD_ZERO(&write);
        FD_ZERO(&failed);
        FD_SET(socket_, &write);
        FD_SET(socket_, &failed);
        timeval now = {0, 0};
        const int n = select(nfds_of(socket_), nullptr, &write, &failed, &now);
        if (n == SOCKET_ERROR || FD_ISSET(socket_, &failed)) {
            drop();
            return false;
        }
        if (n == 0 || !FD_ISSET(socket_, &write)) return false;
        connecting_ = false;
        return true;
    }

    void flush() {
        if (!connected()) return;
        while (!out_.empty()) {
            // send und recv liefern unter POSIX ssize_t: der Schnitt ist dort nötig, unter Windows nur gleicher Typ.
            // NOLINTNEXTLINE(readability-redundant-casting)
            const int n = int(::send(socket_, reinterpret_cast<const char*>(out_.data()),
                                     int((std::min)(out_.size(), size_t(8192))), 0));
            if (n > 0) {
                out_.erase(out_.begin(), out_.begin() + n);
                continue;
            }
            if (n == SOCKET_ERROR && would_block()) return;
            drop();
            return;
        }
    }

    void pump() {
        if (!connected()) return;
        flush();
        char buf[2048];
        while (socket_ != INVALID_SOCKET && in_.size() < kMaxPending) {
            // send und recv liefern unter POSIX ssize_t: der Schnitt ist dort nötig, unter Windows nur gleicher Typ.
            // NOLINTNEXTLINE(readability-redundant-casting)
            const int n = int(recv(socket_, buf, sizeof(buf), 0));
            if (n > 0) {
                in_.insert(in_.end(), buf, buf + n);
                continue;
            }
            if (n == SOCKET_ERROR && would_block()) return;
            drop();  // Gegenüber hat geschlossen oder Fehler; Gelesenes bleibt
        }
    }

    SOCKET socket_;
    bool connecting_;
    Bytes in_, out_;
};

}  // namespace

std::unique_ptr<TcpListener> TcpListener::open(uint16_t port, bool loopback_only, std::string& error) {
    if (!wsa_start()) {
        error = "Winsock 2 nicht verfügbar";
        return nullptr;
    }
    const SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(loopback_only ? INADDR_LOOPBACK : INADDR_ANY);
    SocketLen len = sizeof(addr);
    if (s == INVALID_SOCKET || !set_nonblocking(s) ||
        bind(s, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0 || listen(s, 8) != 0 ||
        getsockname(s, reinterpret_cast<sockaddr*>(&addr), &len) != 0) {
        error = socket_error("Port nicht nutzbar");
        if (s != INVALID_SOCKET) closesocket(s);
        WSACleanup();
        return nullptr;
    }
    return std::unique_ptr<TcpListener>(new TcpListener(uintptr_t(s), ntohs(addr.sin_port)));
}

TcpListener::~TcpListener() {
    closesocket(SOCKET(socket_));
    WSACleanup();
}

std::unique_ptr<Link> TcpListener::accept() {
    const SOCKET s = ::accept(SOCKET(socket_), nullptr, nullptr);
    if (s == INVALID_SOCKET) return nullptr;
    if (!set_nonblocking(s) || !wsa_start()) {
        closesocket(s);
        return nullptr;
    }
    set_nodelay(s);
    return std::make_unique<TcpLink>(s, false);
}

std::unique_ptr<Link> tcp_connect(const std::string& host, uint16_t port, std::string& error) {
    if (!wsa_start()) {
        error = "Winsock 2 nicht verfügbar";
        return nullptr;
    }
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    addrinfo* found = nullptr;
    if (host.empty() || getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &found) != 0 || !found) {
        error = "Adresse unbekannt: " + host;
        WSACleanup();
        return nullptr;
    }
    const SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    bool ok = s != INVALID_SOCKET && set_nonblocking(s);
    if (ok && connect(s, found->ai_addr, int(found->ai_addrlen)) != 0) ok = connect_pending();
    freeaddrinfo(found);
    if (!ok) {
        error = socket_error("Verbindung nicht möglich");
        if (s != INVALID_SOCKET) closesocket(s);
        WSACleanup();
        return nullptr;
    }
    set_nodelay(s);
    return std::make_unique<TcpLink>(s, true);
}

}  // namespace gruntz::net
