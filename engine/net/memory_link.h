#pragma once
// Verbindungen im Speicher: Tests treiben damit Host und Mitspieler in einem Prozess ohne Sockets.
#include <deque>
#include <memory>

#include "net/link.h"

namespace gruntz::net {

// Zwei verbundene Enden. Was das eine schickt, liest das andere in derselben Reihenfolge.
struct LinkPair {
    std::unique_ptr<Link> a, b;
};
LinkPair memory_pair();

// Host-Seite im Speicher: connect() gibt das Ende des Mitspielers, accept() danach das des Hosts.
class MemoryAcceptor : public Acceptor {
public:
    std::unique_ptr<Link> connect();
    std::unique_ptr<Link> accept() override;

private:
    std::deque<std::unique_ptr<Link>> waiting_;
};

}  // namespace gruntz::net
