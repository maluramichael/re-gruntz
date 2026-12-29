#pragma once
// TCP mit Winsock 2 (ws2_32, auf XP vorhanden): nicht blockierend, abgefragt aus der Hauptschleife. Eine Nachricht auf
// der Leitung ist 2 Byte Länge (little-endian, 1 bis kMaxMessage) und dann der Inhalt.
#include <cstdint>
#include <memory>
#include <string>

#include "net/address.h"
#include "net/link.h"

namespace gruntz::net {

constexpr uint16_t kDefaultPort = 28800;

class TcpListener : public Acceptor {
public:
    // loopback_only: nur 127.0.0.1 (Tests und Hintergrundmodus, sonst fragt die Windows-Firewall mit einem Dialog
    // nach). port 0: freier Port, port() nennt ihn. nullptr mit Meldung in error, wenn es nicht geht.
    static std::unique_ptr<TcpListener> open(uint16_t port, bool loopback_only, std::string& error);
    ~TcpListener() override;
    TcpListener(const TcpListener&) = delete;
    TcpListener& operator=(const TcpListener&) = delete;

    std::unique_ptr<Link> accept() override;
    uint16_t port() const override { return port_; }

private:
    TcpListener(uintptr_t socket, uint16_t port) : socket_(socket), port_(port) {}
    uintptr_t socket_;
    uint16_t port_;
};

struct ConnectError {
    std::string text;  // for the log, without the address
    bool local_network_blocked = false;
};

// macOS keeps programs without the permission "Local Network" out of the home network. A connection then fails at once
// with "no route to host"; a computer that is off gives "host is down" (measured on macOS 26.6, docs/macos.md).
bool blocks_local_network(const NetAddress& to, int code);

// Verbindung zu host (IPv4-Adresse oder Name) beginnen. Sie steht erst später; bis dahin sammelt send.
// Die Namensauflösung blockiert kurz. nullptr mit Meldung in error, wenn schon der Anfang scheitert.
std::unique_ptr<Link> tcp_connect(const std::string& host, uint16_t port, ConnectError& error);

}  // namespace gruntz::net
