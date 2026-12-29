#include "net/udp.h"

#include <array>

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
    // Takes over the socket and one open Winsock reference.
    explicit UdpLink(SOCKET s) : socket_(s) {}
    ~UdpLink() override {
        closesocket(socket_);
        WSACleanup();
    }
    UdpLink(const UdpLink&) = delete;
    UdpLink& operator=(const UdpLink&) = delete;
    UdpLink(UdpLink&&) = delete;
    UdpLink& operator=(UdpLink&&) = delete;

    void send(const Bytes& data) override {
        ::send(socket_, reinterpret_cast<const char*>(data.data()), int(data.size()), 0);
    }

    std::optional<Bytes> receive() override {
        std::array<char, kMaxDatagram + 1> buffer{};  // one more to notice longer ones
        for (int tries = 0; tries < kMaxDropped; ++tries) {
            const auto n = recv(socket_, buffer.data(), int(buffer.size()), 0);
            if (n < 0) {
                if (only_this_one_failed()) continue;
                return std::nullopt;
            }
            if (size_t(n) <= kMaxDatagram) return Bytes(buffer.data(), buffer.data() + n);
        }
        return std::nullopt;
    }

private:
    SOCKET socket_;
};

}  // namespace

std::unique_ptr<DatagramLink> udp_connect(const NetAddress& server, std::string& error) {
    if (!wsa_start()) {
        error = "Winsock 2 not available";
        return nullptr;
    }
    const SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(server.port);
    addr.sin_addr.s_addr = htonl(server.ip);
    if (s == INVALID_SOCKET || !set_nonblocking(s) ||
        connect(s, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0) {
        error = socket_error("UDP");
        if (s != INVALID_SOCKET) closesocket(s);
        WSACleanup();
        return nullptr;
    }
    return std::make_unique<UdpLink>(s);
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
