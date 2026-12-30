// Lobby-Server ohne Socket: Anmelden, Auffrischen, Liste in Seiten, Vermittlung, Ablauf und Schutz
// (engine/net/lobby.h). Der Server ist nur die Schleife um LobbyRegistry (lobby_server/main.cpp), deshalb prüft das
// hier seine ganze Logik.
#include <string>
#include <vector>

#include "check.h"
#include "net/lobby.h"
#include "re/lobby_server.h"

using namespace gruntz;
using namespace gruntz::net;
using gruntz::test::check;

namespace {

constexpr uint32_t kHostIp = (203u << 24) | (0u << 16) | (113u << 8) | 7u;
constexpr uint32_t kPlayerIp = (198u << 24) | (51u << 16) | (100u << 8) | 9u;

struct Lobby {
    LobbyRegistry registry;
    double now = 100;

    explicit Lobby(const LobbyConfig& cfg = LobbyConfig()) : registry(cfg) {}

    std::vector<Datagram> send(const NetAddress& from, const std::vector<uint8_t>& packet) {
        std::vector<Datagram> out;
        registry.handle(from, packet.data(), packet.size(), now, &out);
        return out;
    }
};

SessionInfo make_info(uint64_t key, const std::string& name = "Nacht in der Stadt") {
    SessionInfo info;
    info.key = key;
    info.players = 1;
    info.max_players = 4;
    info.mode = 2;
    info.game_version = 7;
    info.name = name;
    return info;
}

// Antwort lesen: Typ prüfen, Leser hinter dem Kopf zurückgeben.
bool open(const Datagram& d, LobbyMsg want, uint32_t nonce, ByteReader* body) {
    ByteReader r(d.data.data(), d.data.size());
    LobbyHeader h;
    if (!read_lobby_header(r, &h) || h.type != want || h.nonce != nonce) return false;
    *body = r;
    return true;
}

ListingMsg list_page(Lobby& lobby, uint16_t page) {
    const NetAddress player{kPlayerIp, 40000};
    const auto out = lobby.send(player, encode_list(5, page));
    ListingMsg msg;
    ByteReader body(nullptr, 0);
    if (out.size() != 1 || !open(out[0], LobbyMsg::Listing, 5, &body) || !decode_listing(body, &msg))
        msg.total = 0xffff;
    return msg;
}

}  // namespace

GRUNTZ_TEST(lobby_register_list_join) {
    Lobby lobby;
    const NetAddress host{kHostIp, 26200};
    const NetAddress player{kPlayerIp, 40000};

    auto out = lobby.send(host, encode_register(11, make_info(1)));
    ByteReader body(nullptr, 0);
    RegisteredMsg reg;
    check(out.size() == 1 && out[0].addr.ip == kHostIp && open(out[0], LobbyMsg::Registered, 11, &body) &&
              decode_registered(body, &reg),
          "Register wird mit Registered beantwortet");
    check(reg.id == 1 && reg.seen_ip == kHostIp && reg.seen_port == 26200 && reg.refresh_seconds == 10,
          "Registered nennt Kennung, gesehene Adresse und Takt");

    ListingMsg listing = list_page(lobby, 0);
    check(listing.total == 1 && listing.pages == 1 && listing.entries.size() == 1, "die Liste zeigt eine Sitzung");
    if (listing.entries.empty()) return;
    const ListingEntry& e = listing.entries[0];
    check(e.id == reg.id && e.ip == kHostIp && e.port == 26200 && e.players == 1 && e.max_players == 4 && e.mode == 2 &&
              e.game_version == 7 && e.name == "Nacht in der Stadt",
          "Eintrag mit Adresse, Spielern, Spielart und Name");

    out = lobby.send(player, encode_join(21, reg.id));
    AddressMsg info;
    AddressMsg intro;
    check(out.size() == 2 && out[0].addr.ip == kPlayerIp && open(out[0], LobbyMsg::JoinInfo, 21, &body) &&
              decode_address_msg(body, &info) && info.id == reg.id && info.ip == kHostIp && info.port == 26200,
          "Join: der Spieler bekommt die Adresse des Hosts");
    check(out.size() == 2 && out[1].addr.ip == kHostIp && out[1].addr.port == 26200 &&
              open(out[1], LobbyMsg::Introduce, 0, &body) && decode_address_msg(body, &intro) &&
              intro.ip == kPlayerIp && intro.port == 40000,
          "Join: der Host bekommt die Adresse des Spielers (Lochstanzen)");

    out = lobby.send(player, encode_join(22, 999));
    check(out.size() == 1 && open(out[0], LobbyMsg::JoinInfo, 22, &body) && decode_address_msg(body, &info) &&
              info.ip == 0,
          "Join auf eine unbekannte Sitzung: Adresse 0, nichts an einen Host");
}

GRUNTZ_TEST(lobby_refresh_expire_unregister) {
    Lobby lobby;
    const NetAddress host{kHostIp, 26200};
    lobby.send(host, encode_register(1, make_info(1)));
    lobby.now += 20;
    auto out = lobby.send(host, encode_register(2, make_info(1, "neuer Name")));
    ByteReader body(nullptr, 0);
    RegisteredMsg reg;
    check(out.size() == 1 && open(out[0], LobbyMsg::Registered, 2, &body) && decode_registered(body, &reg) &&
              reg.id == 1 && lobby.registry.sessions().size() == 1,
          "Auffrischen behält Kennung und Sitzung");
    check(lobby.registry.sessions()[0].info.name == "neuer Name", "Auffrischen ändert den Namen");
    lobby.now += 20;
    lobby.registry.expire(lobby.now);
    check(lobby.registry.sessions().size() == 1, "20 s nach dem Lebenszeichen ist die Sitzung noch da");
    lobby.now += 20;
    lobby.registry.expire(lobby.now);
    check(lobby.registry.sessions().empty() && lobby.registry.stats().expired == 1,
          "nach 40 s ohne Lebenszeichen fällt sie aus der Liste");

    lobby.send(host, encode_register(3, make_info(5)));
    lobby.send({kPlayerIp, 26200}, encode_unregister(4, 5));
    check(lobby.registry.sessions().size() == 1, "Abmelden von einer fremden Adresse zählt nicht");
    lobby.send(host, encode_unregister(4, 6));
    check(lobby.registry.sessions().size() == 1, "Abmelden mit falschem Schlüssel zählt nicht");
    lobby.send(host, encode_unregister(4, 5));
    check(lobby.registry.sessions().empty(), "Abmelden mit Schlüssel und Adresse entfernt die Sitzung");
}

GRUNTZ_TEST(lobby_pages_and_limits) {
    LobbyConfig cfg;
    cfg.max_per_address = 100;
    cfg.max_sessions = 20;
    cfg.rate_burst = 1000;
    Lobby lobby(cfg);
    for (uint32_t i = 0; i < 20; ++i) lobby.send({kHostIp + i, 26200}, encode_register(i, make_info(i + 1)));
    check(lobby.registry.sessions().size() == 20, "20 Sitzungen von 20 Adressen");
    auto out = lobby.send({kHostIp + 50, 26200}, encode_register(99, make_info(77)));
    ByteReader body(nullptr, 0);
    check(out.size() == 1 && open(out[0], LobbyMsg::Refused, 99, &body) && body.u8() == uint8_t(LobbyRefuse::Full),
          "volle Lobby lehnt mit Full ab");

    const ListingMsg p0 = list_page(lobby, 0);
    const ListingMsg p2 = list_page(lobby, 2);
    const ListingMsg p3 = list_page(lobby, 3);
    check(p0.pages == 3 && p0.total == 20 && p0.entries.size() == kListPageSize, "Seite 0: 8 von 20, 3 Seiten");
    check(p2.entries.size() == 4 && p3.entries.empty() && p3.total == 20, "Seite 2 hat den Rest, Seite 3 ist leer");

    const NetAddress player{kPlayerIp, 40000};
    std::vector<uint8_t> small = encode_list(1, 0);
    small.resize(kListRequestBytes - 1);
    out = lobby.send(player, small);
    check(out.empty(), "zu kleine List-Anfrage bleibt ohne Antwort (Verstärkung)");

    LobbyConfig per;
    per.max_per_address = 2;
    Lobby few(per);
    const NetAddress host{kHostIp, 26200};
    few.send(host, encode_register(1, make_info(1)));
    few.send(host, encode_register(2, make_info(2)));
    out = few.send(host, encode_register(3, make_info(3)));
    check(few.registry.sessions().size() == 2 && out.size() == 1 && open(out[0], LobbyMsg::Refused, 3, &body) &&
              body.u8() == uint8_t(LobbyRefuse::PerAddress),
          "höchstens max_per_address Sitzungen je Adresse");
    out = few.send({kHostIp, 26201}, encode_register(4, make_info(1)));
    check(few.registry.sessions().size() == 2, "den Schlüssel einer Sitzung ändert nur ihre Adresse");
    out = few.send({kPlayerIp, 26200}, encode_register(4, make_info(1)));
    check(out.size() == 1 && open(out[0], LobbyMsg::Refused, 4, &body) && body.u8() == uint8_t(LobbyRefuse::BadRequest),
          "fremde Adresse mit bekanntem Schlüssel: BadRequest");
}

GRUNTZ_TEST(lobby_rejects_garbage_and_floods) {
    Lobby lobby;
    const NetAddress host{kHostIp, 26200};
    const std::vector<uint8_t> noise(40, 0xab);
    check(lobby.send(host, noise).empty() && lobby.registry.stats().malformed == 1, "fremdes Datagramm wird verworfen");
    check(lobby.send({0, 0}, encode_register(1, make_info(1))).empty(), "ungültiger Absender wird verworfen");
    check(lobby.send(host, std::vector<uint8_t>(kMaxDatagram + 1, 'N')).empty(), "zu großes Datagramm wird verworfen");

    std::vector<uint8_t> cut = encode_register(1, make_info(1));
    cut.resize(cut.size() - 6);
    check(lobby.send(host, cut).empty() && lobby.registry.sessions().empty(),
          "abgeschnittenes Register legt nichts an");

    std::vector<uint8_t> old = encode_register(1, make_info(1));
    old[4] = 9;  // Protokollversion
    auto out = lobby.send(host, old);
    ByteReader body(nullptr, 0);
    check(out.size() == 1 && open(out[0], LobbyMsg::Refused, 0, &body) && body.u8() == uint8_t(LobbyRefuse::Version) &&
              out[0].data.size() < old.size(),
          "andere Protokollversion: kurze Ablehnung");

    out = lobby.send(host, encode_registered(1, RegisteredMsg()));
    check(out.empty(), "Antworttypen von Clients werden verworfen");

    LobbyConfig cfg;
    cfg.rate_burst = 5;
    cfg.rate_per_second = 1;
    Lobby limited(cfg);
    size_t answered = 0;
    for (int i = 0; i < 50; ++i) answered += limited.send({kPlayerIp, 40000}, encode_list(1, 0)).size();
    check(answered == 5 && limited.registry.stats().rate_limited == 45,
          "50 Anfragen auf einmal: 5 beantwortet, 45 still");
    limited.now += 3;
    check(limited.send({kPlayerIp, 40000}, encode_list(1, 0)).size() == 1, "nach ein paar Sekunden wieder frei");
    check(limited.send({kPlayerIp + 1, 40000}, encode_list(1, 0)).size() == 1,
          "eine andere Adresse hat ihren eigenen Eimer");
}

GRUNTZ_TEST(lobby_names_and_wire) {
    // Die Kennung im Kopf steht fest (probe.py und andere Lobby-Server sprechen sie): eigener Wert je Spiel.
    const std::vector<uint8_t> probe = encode_list(1, 0);
    check(probe.size() >= 4 && std::string(probe.begin(), probe.begin() + 4) == "GZLB", "Kopf beginnt mit GZLB");
    Lobby lobby;
    const NetAddress host{kHostIp, 26200};
    lobby.send(host, encode_register(1, make_info(1, std::string("A\x01") + "B\xc3\xa4" + std::string(60, 'x'))));
    const std::string name = lobby.registry.sessions().empty() ? "" : lobby.registry.sessions()[0].info.name;
    check(name.size() == kMaxSessionNameBytes && name.substr(0, 3) == "ABx",
          "Name: Steuerzeichen und Nicht-ASCII weg, auf 32 gekürzt");
    lobby.send({kHostIp, 26201}, encode_register(2, make_info(2, "\x01\x02")));
    check(lobby.registry.sessions().size() == 2 && lobby.registry.sessions()[1].info.name == "Gruntz",
          "leerer Name wird Gruntz");

    ListingMsg in;
    in.page = 1;
    in.pages = 3;
    in.total = 17;
    ListingEntry e;
    e.id = 4;
    e.ip = kHostIp;
    e.port = 26200;
    e.players = 2;
    e.max_players = 6;
    e.mode = 3;
    e.game_version = 0x01020304;
    e.age_seconds = 65000;
    e.name = "Drag";
    in.entries.push_back(e);
    const auto bytes = encode_listing(8, in);
    ByteReader r(bytes.data(), bytes.size());
    LobbyHeader h;
    ListingMsg back;
    check(read_lobby_header(r, &h) && h.type == LobbyMsg::Listing && h.nonce == 8 && decode_listing(r, &back) &&
              back.page == 1 && back.pages == 3 && back.total == 17 && back.entries.size() == 1 &&
              back.entries[0].game_version == 0x01020304 && back.entries[0].age_seconds == 65000 &&
              back.entries[0].name == "Drag",
          "Liste übersteht Kodieren und Dekodieren");
    ByteReader cut(bytes.data(), bytes.size() - 2);
    ListingMsg partial;
    read_lobby_header(cut, &h);
    check(!decode_listing(cut, &partial), "abgeschnittene Liste wird als kaputt erkannt");
    check(address_string({kHostIp, 26200}) == "203.0.113.7:26200", "Adresse als Text");
}

// The page as the server sends it (re::lobby::route), not only the fields of LobbyProtocol::describe.
GRUNTZ_TEST(lobby_hosts_page_without_addresses) {
    static const re::lobby::ServerSpec spec{"gruntz-lobby", "", "GRUNTZ_LOBBY", kDefaultLobbyPort, 0};
    Lobby lobby;
    auto hosts = [&lobby] {
        return re::lobby::route<LobbyProtocol>(spec, lobby.registry, re::lobby::HttpRuntime(), {"GET", "/hosts"},
                                               lobby.now);
    };
    const re::lobby::HttpResponse empty = hosts();
    check(empty.status == 200 && empty.body.find("\"hosts\":[]") != std::string::npos, "nobody hosts: empty list");

    lobby.send({kHostIp, 26200}, encode_register(1, make_info(987654321)));
    lobby.now += 5;
    // The whole text: a new field, above all an address, port or session key, fails here.
    check(hosts().body ==
              "{\"program\":\"gruntz-lobby\",\"total\":1,\"shown\":1,\"truncated\":false,\"hosts\":["
              "{\"age_seconds\":5,\"name\":\"Nacht in der Stadt\",\"mode\":2,\"players\":1,"
              "\"max_players\":4}]}",
          "one host: name, mode, players, maximum and age, nothing else");
}

namespace {

// Golden bytes: released programs and the running lobby server speak exactly these (GRU-7619). Every datagram starts
// with "GZLB", u16 version 1, u8 type, u8 0, u32 nonce (here 0xA1B2C3D4), all little-endian.
using Bytes = std::vector<uint8_t>;

constexpr uint32_t kGoldenNonce = 0xA1B2C3D4;
constexpr uint64_t kGoldenKey = 0x1122334455667788;

// header type 1 | u64 key | u8 players 3 | u8 max 4 | u8 mode 1 | u32 game_version | u8 length 6, "Golden"
const Bytes register_bytes = {0x47, 0x5a, 0x4c, 0x42, 0x01, 0x00, 0x01, 0x00, 0xd4, 0xc3, 0xb2, 0xa1,  //
                              0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0x03, 0x04, 0x01,        //
                              0x04, 0x03, 0x02, 0x01, 0x06, 'G',  'o',  'l',  'd',  'e',  'n'};

// header type 2 | u32 id | u16 refresh seconds | u32 seen ip 203.0.113.7 | u16 seen port
const Bytes registered_bytes = {0x47, 0x5a, 0x4c, 0x42, 0x01, 0x00, 0x02, 0x00, 0xd4, 0xc3, 0xb2, 0xa1,  //
                                0x0d, 0x0c, 0x0b, 0x0a, 0x34, 0x12, 0x07, 0x71, 0x00, 0xcb, 0x77, 0x66};

// header type 3 | u64 key
const Bytes unregister_bytes = {0x47, 0x5a, 0x4c, 0x42, 0x01, 0x00, 0x03, 0x00, 0xd4, 0xc3,
                                0xb2, 0xa1, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11};

// header type 4 | u16 page, then zeros up to kListRequestBytes (128)
const Bytes list_start = {0x47, 0x5a, 0x4c, 0x42, 0x01, 0x00, 0x04, 0x00, 0xd4, 0xc3, 0xb2, 0xa1, 0x02, 0x01};

// header type 5 | u16 page | u16 pages | u16 total | u8 count 2, then per entry: u32 id | u32 ip | u16 port |
// u8 players | u8 max | u8 mode | u32 game_version | u16 age seconds | u8 length, name
const Bytes listing_bytes = {0x47, 0x5a, 0x4c, 0x42, 0x01, 0x00, 0x05, 0x00, 0xd4, 0xc3, 0xb2, 0xa1,        //
                             0x02, 0x01, 0x04, 0x03, 0x06, 0x05, 0x02,                                      //
                             0x0d, 0x0c, 0x0b, 0x0a, 0x07, 0x71, 0x00, 0xcb, 0x77, 0x66, 0x02, 0x06, 0x01,  //
                             0x04, 0x03, 0x02, 0x01, 0xe8, 0xfd, 0x06, 'G',  'o',  'l',  'd',  'e',  'n',   //
                             0x11, 0x10, 0x0f, 0x0e, 0x09, 0x64, 0x33, 0xc6, 0x34, 0x12, 0x01, 0x04, 0x02,  //
                             0x08, 0x07, 0x06, 0x05, 0x41, 0x00, 0x04, 'Z',  'w',  'e',  'i'};

// header type 6 | u32 id
const Bytes join_bytes = {0x47, 0x5a, 0x4c, 0x42, 0x01, 0x00, 0x06, 0x00,
                          0xd4, 0xc3, 0xb2, 0xa1, 0x0d, 0x0c, 0x0b, 0x0a};

// header type 7 and 8 | u32 id | u32 ip | u16 port
const Bytes join_info_bytes = {0x47, 0x5a, 0x4c, 0x42, 0x01, 0x00, 0x07, 0x00, 0xd4, 0xc3, 0xb2,
                               0xa1, 0x0d, 0x0c, 0x0b, 0x0a, 0x07, 0x71, 0x00, 0xcb, 0x77, 0x66};
const Bytes introduce_bytes = {0x47, 0x5a, 0x4c, 0x42, 0x01, 0x00, 0x08, 0x00, 0xd4, 0xc3, 0xb2,
                               0xa1, 0x11, 0x10, 0x0f, 0x0e, 0x09, 0x64, 0x33, 0xc6, 0x34, 0x12};

// header type 9 | u8 reason (PerAddress)
const Bytes refused_bytes = {0x47, 0x5a, 0x4c, 0x42, 0x01, 0x00, 0x09, 0x00, 0xd4, 0xc3, 0xb2, 0xa1, 0x02};

const SessionInfo golden_info{kGoldenKey, 3, 4, kModeBattlez, 0x01020304, "Golden"};
const RegisteredMsg golden_registered{0x0A0B0C0D, 0x1234, kHostIp, 0x6677};
const ListingMsg golden_listing{0x0102,
                                0x0304,
                                0x0506,
                                {{0x0A0B0C0D, kHostIp, 0x6677, 2, 6, 1, 0x01020304, 0xFDE8, "Golden"},
                                 {0x0E0F1011, kPlayerIp, 0x1234, 1, 4, 2, 0x05060708, 0x0041, "Zwei"}}};
const AddressMsg golden_address{0x0A0B0C0D, kHostIp, 0x6677};

// Reads the header of a golden datagram and leaves the reader at the body.
ByteReader golden_body(const Bytes& bytes, LobbyMsg type) {
    ByteReader reader(bytes.data(), bytes.size());
    LobbyHeader header;
    check(read_lobby_header(reader, &header) && header.type == type && header.nonce == kGoldenNonce, "golden header");
    return reader;
}

bool same_entry(const ListingEntry& a, const ListingEntry& b) {
    return a.id == b.id && a.ip == b.ip && a.port == b.port && a.players == b.players &&
           a.max_players == b.max_players && a.mode == b.mode && a.game_version == b.game_version &&
           a.age_seconds == b.age_seconds && a.name == b.name;
}

}  // namespace

// The LAN search (engine/net/lan.cpp) builds no bytes of its own, it sends what encode_list and encode_listing return.
GRUNTZ_TEST(lobby_golden_bytes) {
    Bytes list = list_start;
    list.resize(kListRequestBytes, 0);
    check(encode_register(kGoldenNonce, golden_info) == register_bytes, "Register bytes");
    check(encode_registered(kGoldenNonce, golden_registered) == registered_bytes, "Registered bytes");
    check(encode_unregister(kGoldenNonce, kGoldenKey) == unregister_bytes, "Unregister bytes");
    check(encode_list(kGoldenNonce, 0x0102) == list, "List bytes");
    check(encode_listing(kGoldenNonce, golden_listing) == listing_bytes, "Listing bytes");
    check(encode_join(kGoldenNonce, 0x0A0B0C0D) == join_bytes, "Join bytes");
    check(encode_address_msg(LobbyMsg::JoinInfo, kGoldenNonce, golden_address) == join_info_bytes, "JoinInfo bytes");
    check(encode_address_msg(LobbyMsg::Introduce, kGoldenNonce, {0x0E0F1011, kPlayerIp, 0x1234}) == introduce_bytes,
          "Introduce bytes");
    check(encode_refused(kGoldenNonce, LobbyRefuse::PerAddress) == refused_bytes, "Refused bytes");

    ByteReader body = golden_body(register_bytes, LobbyMsg::Register);
    SessionInfo info;
    check(decode_register(body, &info) && info.key == kGoldenKey && info.players == 3 && info.max_players == 4 &&
              info.mode == kModeBattlez && info.game_version == 0x01020304 && info.name == "Golden",
          "Register decoded");

    body = golden_body(registered_bytes, LobbyMsg::Registered);
    RegisteredMsg reg;
    check(decode_registered(body, &reg) && reg.id == 0x0A0B0C0D && reg.refresh_seconds == 0x1234 &&
              reg.seen_ip == kHostIp && reg.seen_port == 0x6677,
          "Registered decoded");

    body = golden_body(listing_bytes, LobbyMsg::Listing);
    ListingMsg listing;
    check(decode_listing(body, &listing) && listing.page == 0x0102 && listing.pages == 0x0304 &&
              listing.total == 0x0506 && listing.entries.size() == 2 &&
              same_entry(listing.entries[0], golden_listing.entries[0]) &&
              same_entry(listing.entries[1], golden_listing.entries[1]),
          "Listing decoded");

    body = golden_body(join_info_bytes, LobbyMsg::JoinInfo);
    AddressMsg address;
    check(decode_address_msg(body, &address) && address.id == 0x0A0B0C0D && address.ip == kHostIp &&
              address.port == 0x6677,
          "address message decoded");
}
