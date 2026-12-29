#pragma once
// Datagrams. Never waits, asked from the main loop like net/tcp.h.
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "net/address.h"
#include "net/link.h"

namespace gruntz::net {

class DatagramLink {
public:
    DatagramLink() = default;
    virtual ~DatagramLink() = default;
    DatagramLink(const DatagramLink&) = delete;
    DatagramLink& operator=(const DatagramLink&) = delete;
    DatagramLink(DatagramLink&&) = delete;
    DatagramLink& operator=(DatagramLink&&) = delete;

    // An error counts as a lost datagram.
    virtual void send(const Bytes& data) = 0;
    [[nodiscard]] virtual std::optional<Bytes> receive() = 0;
};

// A socket that takes datagrams from anyone, for the home network (net/lan.h).
class UdpSocket {
public:
    // Takes over the socket and one open Winsock reference.
    explicit UdpSocket(uintptr_t socket) : socket_(socket) {}
    ~UdpSocket();
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;
    UdpSocket(UdpSocket&&) = delete;
    UdpSocket& operator=(UdpSocket&&) = delete;

    // An error counts as a lost datagram. In background mode only 127.0.0.1 gets anything.
    void send_to(const NetAddress& to, const Bytes& data) const;
    // Also for a connected socket, then from is always the server.
    [[nodiscard]] std::optional<Datagram> receive() const;
    uint16_t port() const;

private:
    uintptr_t socket_;
};

// Who reaches a socket. In background mode only this computer does, whatever the caller says.
enum class Reach { Network, ThisComputer };

// Bound to the port (0: any free one), may send to everyone.
// nullptr with a message in error if it does not work.
std::unique_ptr<UdpSocket> udp_open(uint16_t port, Reach reach, std::string& error);

// Where a question to the home network goes: everyone, and the /24 of each own address, because a computer with
// several adapters sends to everyone over one of them only.
std::vector<uint32_t> broadcast_addresses();

// A socket connected to the server: the system drops what others send, and nothing listens for strangers, so the
// Windows firewall has no reason to ask. nullptr with a message in error if it does not work.
std::unique_ptr<DatagramLink> udp_connect(const NetAddress& server, std::string& error);

// IPv4 address of a host name in host byte order. Waits for the system, which may take seconds: see net/host_lookup.h.
std::optional<uint32_t> look_up_host(const std::string& name);

}  // namespace gruntz::net
