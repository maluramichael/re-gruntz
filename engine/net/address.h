#pragma once
// IPv4 addresses and datagrams, shared by the lobby server and the game. No system headers.
#include <cstdint>
#include <string>
#include <vector>

namespace gruntz::net {

struct NetAddress {
    uint32_t ip = 0;  // host byte order
    uint16_t port = 0;
    bool valid() const { return ip != 0 && port != 0; }
};

struct Datagram {
    NetAddress addr;
    std::vector<uint8_t> data;
};

// a.b.c.d and a.b.c.d:port.
inline std::string ip_string(uint32_t ip) {
    return std::to_string(ip >> 24) + "." + std::to_string((ip >> 16) & 255) + "." + std::to_string((ip >> 8) & 255) +
           "." + std::to_string(ip & 255);
}
inline std::string address_string(const NetAddress& addr) {
    return ip_string(addr.ip) + ":" + std::to_string(addr.port);
}

// Private and link-local addresses, the ones behind a home router.
constexpr bool is_home_address(uint32_t ip) {
    return ip >> 24 == 10 || ip >> 20 == (172u << 4 | 1) || ip >> 16 == (192u << 8 | 168) ||
           ip >> 16 == (169u << 8 | 254);
}

}  // namespace gruntz::net
