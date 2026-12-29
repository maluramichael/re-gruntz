#pragma once
// Nachrichtenverbindung für den Mehrspieler (Karte 3440, docs/module-netz.md). Das Modul engine/net weiß nichts vom
// Spiel und nichts vom Fenster. Alles ist nicht blockierend und wird aus der Hauptschleife abgefragt. Hinter dieser
// Schnittstelle liegen TCP (net/tcp.h) und ein Paar im Speicher für Tests (net/memory_link.h).
#include <cstdint>
#include <memory>
#include <vector>

namespace gruntz::net {

using Bytes = std::vector<uint8_t>;

// Längste Nachricht. Wer mehr schickt, wird getrennt.
constexpr size_t kMaxMessage = 4096;

class Link {
public:
    Link() = default;
    virtual ~Link() = default;
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;

    // Nachricht einreihen. false: die Verbindung ist zu.
    virtual bool send(const Bytes& message) = 0;
    // Nächste vollständige Nachricht. false: gerade keine.
    virtual bool receive(Bytes& message) = 0;
    // false erst, wenn die Verbindung zu ist UND nichts mehr zu lesen wartet.
    virtual bool open() const = 0;
    virtual void close() = 0;
};

// Wartet auf neue Verbindungen (Host).
class Acceptor {
public:
    Acceptor() = default;
    virtual ~Acceptor() = default;
    Acceptor(const Acceptor&) = delete;
    Acceptor& operator=(const Acceptor&) = delete;

    // nullptr: niemand wartet.
    virtual std::unique_ptr<Link> accept() = 0;
    // TCP port others connect to, 0 if there is none (memory).
    virtual uint16_t port() const { return 0; }
};

}  // namespace gruntz::net
