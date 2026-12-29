#pragma once
// Datagrams to and from one server. Never waits, asked from the main loop like net/tcp.h.
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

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

// A socket connected to the server: the system drops what others send, and nothing listens for strangers, so the
// Windows firewall has no reason to ask. nullptr with a message in error if it does not work.
std::unique_ptr<DatagramLink> udp_connect(const NetAddress& server, std::string& error);

// IPv4 address of a host name in host byte order. Waits for the system, which may take seconds: see net/host_lookup.h.
std::optional<uint32_t> look_up_host(const std::string& name);

}  // namespace gruntz::net
