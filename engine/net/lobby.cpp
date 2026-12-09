#include "net/lobby.h"

#include <algorithm>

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

Datagram make_datagram(const NetAddress& to, std::vector<uint8_t> data) {
    Datagram d;
    d.addr = to;
    d.data = std::move(data);
    return d;
}

}  // namespace

bool RateLimiter::allow(uint32_t ip, double now) {
    auto it = buckets_.find(ip);
    if (it == buckets_.end()) {
        if (buckets_.size() >= max_) {
            prune(now);
            if (buckets_.size() >= max_) return false;  // Tabelle voll: neue Adressen warten
        }
        Bucket fresh;
        fresh.tokens = burst_;
        fresh.last = now;
        it = buckets_.emplace(ip, fresh).first;
    }
    Bucket& b = it->second;
    b.tokens = (std::min)(burst_, b.tokens + (now - b.last) * rate_);
    b.last = now;
    if (b.tokens < 1.0) return false;
    b.tokens -= 1.0;
    return true;
}

void RateLimiter::prune(double now) {
    for (auto it = buckets_.begin(); it != buckets_.end();) {
        if (it->second.tokens + (now - it->second.last) * rate_ >= burst_)
            it = buckets_.erase(it);
        else
            ++it;
    }
}

LobbyRegistry::LobbyRegistry(const LobbyConfig& cfg)
    : cfg_(cfg), limiter_(cfg.rate_per_second, cfg.rate_burst, cfg.max_tracked_addresses) {}

LobbySession* LobbyRegistry::find_key(uint64_t key) {
    for (LobbySession& s : sessions_)
        if (s.info.key == key) return &s;
    return nullptr;
}

void LobbyRegistry::refuse(const NetAddress& to, uint32_t nonce, LobbyRefuse reason, std::vector<Datagram>* out) {
    ++stats_.refused;
    out->push_back(make_datagram(to, encode_refused(nonce, reason)));
}

bool LobbyRegistry::admit(const NetAddress& from, const std::vector<uint8_t>& packet, double now) {
    ++stats_.requests;
    if (!from.valid() || packet.size() > kMaxDatagram || !is_lobby_packet(packet.data(), packet.size())) {
        ++stats_.malformed;
        return false;
    }
    if (!limiter_.allow(from.ip, now)) {
        ++stats_.rate_limited;
        return false;
    }
    return true;
}

void LobbyRegistry::handle(const NetAddress& from, const std::vector<uint8_t>& packet, double now,
                           std::vector<Datagram>* out) {
    if (!admit(from, packet, now)) return;
    Request r{from, 0, ByteReader(packet.data(), packet.size()), packet.size(), now, out};
    LobbyHeader header;
    uint16_t version = 0;
    if (!read_lobby_header(r.reader, &header, &version)) {
        ++stats_.malformed;
        if (version != kLobbyVersion) refuse(from, 0, LobbyRefuse::Version, out);  // kürzer als jede Anfrage
        return;
    }
    r.nonce = header.nonce;
    switch (header.type) {
        case LobbyMsg::Register:
            on_register(r);
            return;
        case LobbyMsg::Unregister:
            on_unregister(r);
            return;
        case LobbyMsg::List:
            on_list(r);
            return;
        case LobbyMsg::Join:
            on_join(r);
            return;
        default:
            ++stats_.malformed;
            return;  // Antworten und Unbekanntes kommen nicht von Clients
    }
}

// Die Sitzung zu info.key, neu angelegt, wenn es sie nicht gibt; nullptr, wenn abgelehnt (die Ablehnung ist raus).
LobbySession* LobbyRegistry::session_for_register(const Request& r, const SessionInfo& info) {
    LobbySession* s = find_key(info.key);
    if (s) {
        if (s->host.ip != r.from.ip) {
            refuse(r.from, r.nonce, LobbyRefuse::BadRequest, r.out);
            return nullptr;
        }
        ++stats_.refreshed;
        return s;
    }
    const auto same = size_t(std::count_if(sessions_.begin(), sessions_.end(),
                                           [&](const LobbySession& o) { return o.host.ip == r.from.ip; }));
    if (same >= cfg_.max_per_address || sessions_.size() >= cfg_.max_sessions) {
        refuse(r.from, r.nonce, same >= cfg_.max_per_address ? LobbyRefuse::PerAddress : LobbyRefuse::Full, r.out);
        return nullptr;
    }
    LobbySession fresh;
    fresh.id = next_id_++;
    if (next_id_ == 0) next_id_ = 1;
    fresh.created = r.now;
    sessions_.push_back(fresh);
    ++stats_.registered;
    return &sessions_.back();
}

void LobbyRegistry::on_register(Request& r) {
    SessionInfo info;
    if (!decode_register(r.reader, &info)) {
        ++stats_.malformed;
        return;
    }
    LobbySession* s = session_for_register(r, info);
    if (!s) return;
    info.name = clean_name(info.name);
    if (info.name.empty()) info.name = "Gruntz";
    s->info = info;
    s->host = r.from;  // Adresse, wie der Server sie sieht (hinter NAT die öffentliche)
    s->last_seen = r.now;
    RegisteredMsg reply;
    reply.id = s->id;
    reply.refresh_seconds = cfg_.refresh_seconds;
    reply.seen_ip = r.from.ip;
    reply.seen_port = r.from.port;
    r.out->push_back(make_datagram(r.from, encode_registered(r.nonce, reply)));
}

void LobbyRegistry::on_unregister(Request& r) {
    const uint64_t key = r.reader.u64();
    if (!r.reader.ok()) {
        ++stats_.malformed;
        return;
    }
    const auto it = std::find_if(sessions_.begin(), sessions_.end(),
                                 [&](const LobbySession& s) { return s.info.key == key && s.host.ip == r.from.ip; });
    if (it == sessions_.end()) return;
    sessions_.erase(it);
    ++stats_.unregistered;
}

namespace {
ListingEntry listing_entry(const LobbySession& s, double now) {
    ListingEntry e;
    e.id = s.id;
    e.ip = s.host.ip;
    e.port = s.host.port;
    e.players = s.info.players;
    e.max_players = s.info.max_players;
    e.mode = s.info.mode;
    e.game_version = s.info.game_version;
    const double age = now - s.created;
    e.age_seconds = uint16_t(age < 0 ? 0 : (age > 65535 ? 65535 : age));
    e.name = s.info.name;
    return e;
}
}  // namespace

void LobbyRegistry::on_list(Request& r) {
    const uint16_t page = r.reader.u16();
    if (!r.reader.ok() || r.size < kListRequestBytes) {
        ++stats_.malformed;
        return;
    }
    ++stats_.lists;
    ListingMsg msg;
    const size_t total = sessions_.size();
    msg.total = uint16_t((std::min)(total, size_t(65535)));
    msg.pages = uint16_t((std::max)(size_t(1), (total + kListPageSize - 1) / kListPageSize));
    msg.page = page;
    const size_t first = size_t(page) * kListPageSize;
    for (size_t i = first; i < total && i < first + kListPageSize; ++i)
        msg.entries.push_back(listing_entry(sessions_[i], r.now));
    r.out->push_back(make_datagram(r.from, encode_listing(r.nonce, msg)));
}

void LobbyRegistry::on_join(Request& r) {
    AddressMsg want;
    want.id = r.reader.u32();
    if (!r.reader.ok()) {
        ++stats_.malformed;
        return;
    }
    ++stats_.joins;
    const auto it =
        std::find_if(sessions_.begin(), sessions_.end(), [&](const LobbySession& s) { return s.id == want.id; });
    AddressMsg host_address = want;
    if (it != sessions_.end()) {
        host_address.ip = it->host.ip;
        host_address.port = it->host.port;
    }
    r.out->push_back(make_datagram(r.from, encode_address_msg(LobbyMsg::JoinInfo, r.nonce, host_address)));
    if (it == sessions_.end()) return;
    // Der Host schickt dem Spieler daraufhin ein Paket und öffnet so seine NAT-Zuordnung (Lochstanzen).
    AddressMsg player = want;
    player.ip = r.from.ip;
    player.port = r.from.port;
    r.out->push_back(make_datagram(it->host, encode_address_msg(LobbyMsg::Introduce, 0, player)));
}

void LobbyRegistry::expire(double now) {
    const size_t before = sessions_.size();
    sessions_.erase(std::remove_if(sessions_.begin(), sessions_.end(),
                                   [&](const LobbySession& s) { return now - s.last_seen > cfg_.expiry; }),
                    sessions_.end());
    stats_.expired += before - sessions_.size();
    limiter_.prune(now);
}

}  // namespace gruntz::net
