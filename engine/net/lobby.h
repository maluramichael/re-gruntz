#pragma once
// Lobby-Server von re-gruntz als Adapter auf den gemeinsamen Kern (anvil include/re/lobby.h, Handbuch 40): Der Kern
// kennt Anmelden, Auffrischen, Ablauf, Liste in Seiten, Vermittlung und den Schutz gegen Missbrauch; hier steckt nur
// das Protokoll des Spiels (engine/net/lobby_protocol.h), die Pakete sind unverändert. tests/test_lobby.cpp prüft alles
// ohne Socket, lobby_server/main.cpp ist re::lobby::serve. Der Server hält nichts außer der Liste im Speicher und
// leitet nie Spielverkehr weiter. Ohne Windows-Header.
#include <cstdint>
#include <string>
#include <vector>

#include "net/lobby_protocol.h"
#include "re/lobby.h"
#include "re/lobby_server.h"

namespace gruntz::net {

struct NetAddress {
    uint32_t ip = 0;  // IPv4, Host-Byte-Reihenfolge
    uint16_t port = 0;
    bool valid() const { return ip != 0 && port != 0; }
};

struct Datagram {
    NetAddress addr;
    std::vector<uint8_t> data;
};

// a.b.c.d und a.b.c.d:port.
std::string ip_string(uint32_t ip);
std::string address_string(const NetAddress& addr);

struct LobbyProtocol {
    using Address = NetAddress;
    using Datagram = ::gruntz::net::Datagram;
    using Info = SessionInfo;
    static constexpr size_t kMaxDatagram = ::gruntz::net::kMaxDatagram;
    static constexpr size_t kPageSize = kListPageSize;
    static bool accepts(const uint8_t* data, size_t size) { return is_lobby_packet(data, size); }
    static re::lobby::Parsed<Info> parse(const uint8_t* data, size_t size);
    static std::vector<uint8_t> registered(uint32_t nonce, uint32_t id, uint16_t refresh, const Address& seen);
    static std::vector<uint8_t> refused(uint32_t nonce, re::lobby::Refuse why);
    static std::vector<uint8_t> listing(uint32_t nonce, uint16_t page, uint16_t pages, uint16_t total,
                                        const std::vector<re::lobby::Listed<LobbyProtocol>>& entries);
    static std::vector<uint8_t> join_info(uint32_t nonce, uint32_t id, const Address* host);
    static std::vector<uint8_t> introduce(uint32_t id, const Address& player);
    // What /hosts shows of a session: never its key or anything that leads to an address.
    static void describe(const Info& info, std::vector<re::lobby::HostField>* out);
    static std::vector<uint8_t> health_request(uint32_t nonce) { return encode_list(nonce, 0); }
    static bool health_reply(const uint8_t* data, size_t size, uint32_t nonce);
};

using LobbyConfig = re::lobby::Config;
using LobbyStats = re::lobby::Stats;
using LobbySession = re::lobby::Session<LobbyProtocol>;
using LobbyRegistry = re::lobby::Registry<LobbyProtocol>;

}  // namespace gruntz::net
