// The search in the home network on 127.0.0.1: a host is found and forgotten, and neither side minds broken or foreign
// packets. The flows through the menu are in test_online_lobby.cpp.
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "check.h"
#include "net/lan.h"
#include "net/lobby_client.h"
#include "net/protocol.h"
#include "os_compat.h"

using namespace gruntz::net;
using gruntz::test::check;

namespace {

constexpr uint32_t kThisComputer = 0x7f000001u;
constexpr uint32_t kThisVersion = pack_game_version(28800, kProtocolVersion);

std::unique_ptr<UdpSocket> local_socket() {
    std::string error;
    std::unique_ptr<UdpSocket> socket = udp_open(0, Reach::ThisComputer, error);
    check(socket != nullptr, error);
    return socket;
}

SessionInfo game_of_ann() {
    SessionInfo game;
    game.players = 1;
    game.max_players = 4;
    game.mode = kModeBattlez;
    game.game_version = kThisVersion;
    game.name = "Ann";
    return game;
}

template <class F>
bool until(F done, int rounds = 500) {
    for (int i = 0; i < rounds; ++i) {
        if (done()) return true;
        Sleep(1);
    }
    return done();
}

// An answer of a host, as LanHost writes it.
ListingMsg answer_of(const std::string& name, uint32_t version) {
    ListingMsg msg;
    ListingEntry e;
    e.ip = 17;  // the token of the host
    e.players = 1;
    e.max_players = 2;
    e.game_version = version;
    e.name = name;
    msg.entries.push_back(e);
    return msg;
}

}  // namespace

GRUNTZ_TEST(lan_search_finds_and_forgets_a_host) {
    const uint16_t port = local_socket()->port();
    std::string error;
    std::unique_ptr<LanHost> host = LanHost::open(port, error);
    const std::unique_ptr<LanSearch> search = LanSearch::open(port, error);
    if (!host || !search) return check(false, error);
    check(!LanHost::open(port, error), "a second host on the same port is refused");

    const SessionInfo game = game_of_ann();
    const auto round = [&](uint32_t lobby_id) {
        search->update(20);
        if (host) host->update(game, lobby_id);
    };
    check(until([&] {
              round(0);
              return !search->games().empty();
          }),
          "found");
    if (search->games().empty()) return;
    const LanSearch::Game found = search->games()[0];
    check(found.entry.name == "Ann" && found.entry.ip == kThisComputer && found.entry.id == kFirstLanId &&
              tcp_port_of(found.entry.game_version) == 28800 && found.lobby_id == 0,
          "with the address of the sender");
    check(until([&] {
              round(5);
              return !search->games().empty() && search->games()[0].lobby_id == 5;
          }),
          "the number of the lobby server arrives");
    for (int i = 0; i < 300; ++i) {  // 6 s of game time
        round(5);
        Sleep(1);
    }
    check(search->games().size() == 1 && search->games()[0].entry.id == kFirstLanId, "one host, one stable entry");

    host.reset();
    check(until([&] {
              round(0);
              return search->games().empty();
          }),
          "gone after the host left");
}

GRUNTZ_TEST(lan_host_ignores_broken_packets) {
    const uint16_t port = local_socket()->port();
    std::string error;
    const std::unique_ptr<LanHost> host = LanHost::open(port, error);
    const std::unique_ptr<UdpSocket> stranger = local_socket();
    if (!host || !stranger) return check(false, error);

    Bytes short_question = encode_list(1, 0);
    short_question.resize(kListRequestBytes - 1);
    Bytes other_protocol = encode_list(2, 0);
    other_protocol[0] = 'X';
    for (const Bytes& packet : {Bytes{}, Bytes{1, 2, 3}, Bytes(2000, 0xff), short_question, other_protocol,
                                encode_listing(3, answer_of("Eve", kThisVersion))})
        stranger->send_to({kThisComputer, port}, packet);
    stranger->send_to({kThisComputer, port}, encode_list(4, 0));

    std::vector<uint32_t> answered;
    until(
        [&] {
            host->update(game_of_ann(), 0);
            while (const std::optional<Datagram> d = stranger->receive()) {
                ByteReader reader(d->data.data(), d->data.size());
                LobbyHeader header;
                if (read_lobby_header(reader, &header)) answered.push_back(header.nonce);
            }
            return false;
        },
        100);
    check(answered == std::vector<uint32_t>{4}, "only the whole question is answered");
}

GRUNTZ_TEST(lan_search_ignores_broken_answers) {
    const std::unique_ptr<UdpSocket> fake = local_socket();
    if (!fake) return;
    std::string error;
    const std::unique_ptr<LanSearch> search = LanSearch::open(fake->port(), error);
    if (!search) return check(false, error);

    std::optional<Datagram> question;
    until([&] {
        search->update(20);
        question = fake->receive();
        return question.has_value();
    });
    if (!question) return check(false, "no question");
    ByteReader reader(question->data.data(), question->data.size());
    LobbyHeader header;
    check(read_lobby_header(reader, &header) && header.type == LobbyMsg::List, "asks for the list");

    ListingMsg two = answer_of("two", kThisVersion);
    two.entries.push_back(two.entries.front());
    Bytes cut = encode_listing(header.nonce, answer_of("cut", kThisVersion));
    cut.pop_back();
    for (const Bytes& packet :
         {Bytes{}, Bytes(2000, 0xff), cut, encode_list(header.nonce, 0), encode_listing(header.nonce, two),
          encode_listing(header.nonce + 1, answer_of("other question", kThisVersion)),
          encode_listing(header.nonce, answer_of("no port", pack_game_version(0, kProtocolVersion))),
          encode_listing(header.nonce, answer_of("older", pack_game_version(28800, kProtocolVersion - 1))),
          encode_listing(header.nonce, answer_of("Z\x01"
                                                 "ed",
                                                 kThisVersion))})
        fake->send_to(question->addr, packet);
    until(
        [&] {
            search->update(1);
            return false;
        },
        100);
    check(search->games().size() == 1 && search->games()[0].entry.name == "Zed",
          "only the good answer, with a clean name");
}
