#include "net/lobby.h"

namespace gruntz::net {

std::string ip_string(uint32_t ip) {
    return std::to_string(ip >> 24) + "." + std::to_string((ip >> 16) & 255) + "." + std::to_string((ip >> 8) & 255) +
           "." + std::to_string(ip & 255);
}

std::string address_string(const NetAddress& addr) {
    return ip_string(addr.ip) + ":" + std::to_string(addr.port);
}

namespace {

// Kürzt auf kMaxSessionNameBytes und wirft Steuerzeichen und Bytes ab 0x80 weg (die Liste wird ohne weitere Prüfung
// angezeigt).
std::string clean_name(const std::string& raw) {
    std::string out;
    for (const char c : raw) {
        const auto b = static_cast<unsigned char>(c);
        if (b >= 0x20 && b < 0x7f) out.push_back(c);
        if (out.size() >= kMaxSessionNameBytes) break;
    }
    return out;
}

}  // namespace

re::lobby::Parsed<SessionInfo> LobbyProtocol::parse(const uint8_t* data, size_t size) {
    re::lobby::Parsed<SessionInfo> p;
    ByteReader reader(data, size);
    LobbyHeader header;
    uint16_t version = 0;
    if (!read_lobby_header(reader, &header, &version)) {
        // Andere Version: kurz ablehnen (die Antwort ist kleiner als jede Anfrage).
        if (version != kLobbyVersion) p.kind = re::lobby::Kind::WrongVersion;
        return p;
    }
    p.nonce = header.nonce;
    switch (header.type) {
        case LobbyMsg::Register:
            if (!decode_register(reader, &p.info)) return p;
            p.info.name = clean_name(p.info.name);
            if (p.info.name.empty()) p.info.name = "Gruntz";
            p.kind = re::lobby::Kind::Register;
            return p;
        case LobbyMsg::Unregister:
            p.key = reader.u64();
            if (reader.ok()) p.kind = re::lobby::Kind::Unregister;
            return p;
        case LobbyMsg::List:
            p.page = reader.u16();
            if (reader.ok() && size >= kListRequestBytes) p.kind = re::lobby::Kind::List;
            return p;
        case LobbyMsg::Join:
            p.id = reader.u32();
            if (reader.ok()) p.kind = re::lobby::Kind::Join;
            return p;
        default:
            return p;  // Antworten und Unbekanntes kommen nicht von Clients
    }
}

std::vector<uint8_t> LobbyProtocol::registered(uint32_t nonce, uint32_t id, uint16_t refresh, const Address& seen) {
    RegisteredMsg msg;
    msg.id = id;
    msg.refresh_seconds = refresh;
    msg.seen_ip = seen.ip;
    msg.seen_port = seen.port;
    return encode_registered(nonce, msg);
}

std::vector<uint8_t> LobbyProtocol::refused(uint32_t nonce, re::lobby::Refuse why) {
    switch (why) {
        case re::lobby::Refuse::Full:
            return encode_refused(nonce, LobbyRefuse::Full);
        case re::lobby::Refuse::PerAddress:
            return encode_refused(nonce, LobbyRefuse::PerAddress);
        case re::lobby::Refuse::Version:
            return encode_refused(nonce, LobbyRefuse::Version);
        case re::lobby::Refuse::BadRequest:
            break;
    }
    return encode_refused(nonce, LobbyRefuse::BadRequest);
}

// Fünf Parameter: die Signatur schreibt der Lobby-Kern vor (re/lobby.h). NOLINTNEXTLINE(readability-function-size)
std::vector<uint8_t> LobbyProtocol::listing(uint32_t nonce, uint16_t page, uint16_t pages, uint16_t total,
                                            const std::vector<re::lobby::Listed<LobbyProtocol>>& entries) {
    ListingMsg msg;
    msg.total = total;
    msg.pages = pages;
    msg.page = page;
    for (const re::lobby::Listed<LobbyProtocol>& l : entries) {
        const LobbySession& s = *l.session;
        ListingEntry e;
        e.id = s.id;
        e.ip = s.host.ip;
        e.port = s.host.port;
        e.players = s.info.players;
        e.max_players = s.info.max_players;
        e.mode = s.info.mode;
        e.game_version = s.info.game_version;
        e.age_seconds = l.age_seconds;
        e.name = s.info.name;
        msg.entries.push_back(std::move(e));
    }
    return encode_listing(nonce, msg);
}

std::vector<uint8_t> LobbyProtocol::join_info(uint32_t nonce, uint32_t id, const Address* host) {
    AddressMsg msg;
    msg.id = id;
    msg.ip = host ? host->ip : 0;
    msg.port = host ? host->port : 0;
    return encode_address_msg(LobbyMsg::JoinInfo, nonce, msg);
}

std::vector<uint8_t> LobbyProtocol::introduce(uint32_t id, const Address& player) {
    AddressMsg msg;
    msg.id = id;
    msg.ip = player.ip;
    msg.port = player.port;
    return encode_address_msg(LobbyMsg::Introduce, 0, msg);
}

void LobbyProtocol::describe(const Info& info, std::vector<re::lobby::HostField>* out) {
    out->push_back(re::lobby::HostField::Text("name", info.name));
    out->push_back(re::lobby::HostField::Number("mode", info.mode));
    out->push_back(re::lobby::HostField::Number("players", info.players));
    out->push_back(re::lobby::HostField::Number("max_players", info.max_players));
}

bool LobbyProtocol::health_reply(const uint8_t* data, size_t size, uint32_t nonce) {
    ByteReader reader(data, size);
    LobbyHeader header;
    return read_lobby_header(reader, &header) && header.type == LobbyMsg::Listing && header.nonce == nonce;
}

}  // namespace gruntz::net
