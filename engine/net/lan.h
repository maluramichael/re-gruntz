#pragma once
// Games in the home network, found without an address and without the lobby server (docs/module-netz.md). A player
// asks everyone with the list question of the lobby protocol on a fixed UDP port, an open game answers with a list of
// one. The address of a host is the sender of its answer.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "net/lobby_protocol.h"
#include "net/udp.h"

namespace gruntz::net {

constexpr uint16_t kLanPort = 28801;  // next to the TCP port of a game, 28800
// Ids of games from this search. Those of the lobby server count up from 1.
constexpr uint32_t kFirstLanId = 0x80000000u;

// Host: answers while the game is open.
class LanHost {
public:
    // nullptr with a message in error if the port is taken.
    static std::unique_ptr<LanHost> open(uint16_t port, std::string& error);

    // Once per frame. lobby_id: number of this game on the lobby server, 0 if it is not listed there.
    void update(const SessionInfo& game, uint32_t lobby_id);

private:
    explicit LanHost(std::unique_ptr<UdpSocket> socket);

    std::unique_ptr<UdpSocket> socket_;
    uint32_t token_;  // the same for every answer, so a player who hears us twice lists us once
};

// Player: keeps asking and forgets games that stop answering.
class LanSearch {
public:
    struct Game {
        ListingEntry entry;     // id from kFirstLanId on, ip and game_version are those to connect to
        uint32_t lobby_id = 0;  // the same game in the list of the lobby server, 0: not there
    };

    // Asks the port of everyone in the home network, in background mode of this computer only. nullptr with a message
    // in error if it does not work.
    static std::unique_ptr<LanSearch> open(uint16_t port, std::string& error);

    // Once per frame, ms since the last call.
    void update(int ms);
    // Games a player of this version can connect to, in the order they were found. Names are clean.
    const std::vector<Game>& games() const { return games_; }

private:
    struct Heard {
        uint32_t token = 0;
        int64_t at = 0;
    };

    LanSearch(std::unique_ptr<UdpSocket> socket, std::vector<NetAddress> everyone);
    void take(const Datagram& answer);

    std::unique_ptr<UdpSocket> socket_;
    std::vector<NetAddress> everyone_;
    uint32_t nonce_;
    uint32_t next_id_ = kFirstLanId;
    int64_t now_ = 0;
    int64_t next_question_ = 0;
    std::vector<Game> games_;
    std::vector<Heard> heard_;  // one for each of games_
};

}  // namespace gruntz::net
