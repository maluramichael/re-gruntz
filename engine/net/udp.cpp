#include "net/udp.h"

#include <array>
#include <utility>

#include "core/background.h"
#include "net/lobby_protocol.h"
#include "net/sockets.h"

namespace gruntz::net {

namespace {

constexpr int kMaxDropped = 16;  // useless datagrams in one call, so a flood does not hold it up

// The next datagram may still be good: an earlier one found nobody, or this one is longer than ours.
bool only_this_one_failed() {
#ifdef _WIN32
    const int error = WSAGetLastError();
    return error == WSAECONNRESET || error == WSAEMSGSIZE;
#else
    return errno == ECONNREFUSED || errno == EINTR;
#endif
}

class UdpLink : public DatagramLink {
public:
    explicit UdpLink(std::unique_ptr<UdpSocket> socket, SOCKET raw) : socket_(std::move(socket)), raw_(raw) {}

    void send(const Bytes& data) override {
        ::send(raw_, reinterpret_cast<const char*>(data.data()), int(data.size()), 0);
    }

    std::optional<Bytes> receive() override {
        std::optional<Datagram> got = socket_->receive();
        if (!got) return std::nullopt;
        return std::move(got->data);
    }

private:
    std::unique_ptr<UdpSocket> socket_;  // closes raw_
    SOCKET raw_;
};

// A non-blocking UDP socket that holds one Winsock reference, or INVALID_SOCKET with a message.
SOCKET new_socket(std::string& error) {
    if (!wsa_start()) {
        error = "Winsock 2 not available";
        return INVALID_SOCKET;
    }
    const SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s != INVALID_SOCKET && set_nonblocking(s)) return s;
    error = socket_error("UDP");
    if (s != INVALID_SOCKET) closesocket(s);
    WSACleanup();
    return INVALID_SOCKET;
}

sockaddr_in socket_address(uint32_t ip, uint16_t port) {
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(ip);
    return addr;
}

}  // namespace

UdpSocket::~UdpSocket() {
    closesocket(SOCKET(socket_));
    WSACleanup();
}

void UdpSocket::send_to(const NetAddress& to, const Bytes& data) const {
    if (background_mode() && to.ip != INADDR_LOOPBACK) return;
    const sockaddr_in addr = socket_address(to.ip, to.port);
    sendto(SOCKET(socket_), reinterpret_cast<const char*>(data.data()), int(data.size()), 0,
           reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
}

std::optional<Datagram> UdpSocket::receive() const {
    std::array<char, kMaxDatagram + 1> buffer{};  // one more to notice longer ones
    for (int tries = 0; tries < kMaxDropped; ++tries) {
        sockaddr_in from = {};
        SocketLen size = sizeof(from);
        const auto n =
            recvfrom(SOCKET(socket_), buffer.data(), int(buffer.size()), 0, reinterpret_cast<sockaddr*>(&from), &size);
        if (n < 0) {
            if (only_this_one_failed()) continue;
            return std::nullopt;
        }
        if (size_t(n) <= kMaxDatagram)
            return Datagram{{ntohl(from.sin_addr.s_addr), ntohs(from.sin_port)},
                            Bytes(buffer.data(), buffer.data() + n)};
    }
    return std::nullopt;
}

uint16_t UdpSocket::port() const {
    sockaddr_in addr = {};
    SocketLen size = sizeof(addr);
    if (getsockname(SOCKET(socket_), reinterpret_cast<sockaddr*>(&addr), &size) != 0) return 0;
    return ntohs(addr.sin_port);
}

std::unique_ptr<UdpSocket> udp_open(uint16_t port, Reach reach, std::string& error) {
    const SOCKET s = new_socket(error);
    if (s == INVALID_SOCKET) return nullptr;
    auto socket = std::make_unique<UdpSocket>(uintptr_t(s));
    const sockaddr_in addr =
        socket_address(reach == Reach::ThisComputer || background_mode() ? INADDR_LOOPBACK : INADDR_ANY, port);
    const int on = 1;
    if (bind(s, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0 ||
        setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&on), sizeof(on)) != 0) {
        error = socket_error("UDP");
        return nullptr;
    }
    return socket;
}

std::unique_ptr<DatagramLink> udp_connect(const NetAddress& server, std::string& error) {
    const SOCKET s = new_socket(error);
    if (s == INVALID_SOCKET) return nullptr;
    auto socket = std::make_unique<UdpSocket>(uintptr_t(s));
    const sockaddr_in addr = socket_address(server.ip, server.port);
    if (connect(s, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0) {
        error = socket_error("UDP");
        return nullptr;
    }
    return std::make_unique<UdpLink>(std::move(socket), s);
}

std::vector<uint32_t> broadcast_addresses() {
    std::vector<uint32_t> to{INADDR_BROADCAST};
    if (!wsa_start()) return to;
    char name[256] = {};
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* found = nullptr;
    if (gethostname(name, int(sizeof(name) - 1)) == 0 && getaddrinfo(name, nullptr, &hints, &found) == 0) {
        for (const addrinfo* a = found; a; a = a->ai_next) {
            const uint32_t ip = ntohl(reinterpret_cast<const sockaddr_in*>(a->ai_addr)->sin_addr.s_addr);
            // ponytail: takes every home network for a /24. The netmask of each adapter would take GetAdaptersInfo.
            if (ip >> 24 != 127) to.push_back(ip | 0xff);
        }
        freeaddrinfo(found);
    }
    WSACleanup();
    return to;
}

std::optional<uint32_t> look_up_host(const std::string& name) {
    if (!wsa_start()) return std::nullopt;
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* found = nullptr;
    std::optional<uint32_t> ip;
    if (getaddrinfo(name.c_str(), nullptr, &hints, &found) == 0 && found) {
        ip = ntohl(reinterpret_cast<const sockaddr_in*>(found->ai_addr)->sin_addr.s_addr);
        freeaddrinfo(found);
    }
    WSACleanup();
    return ip;
}

}  // namespace gruntz::net
