#include "net/protocol.h"

#include <algorithm>

namespace gruntz::net {

namespace {

struct Writer {
    Bytes out;
    void u8(uint32_t v) { out.push_back(uint8_t(v & 255)); }
    void u16(uint32_t v) {
        u8(v);
        u8(v >> 8);
    }
    void u32(uint32_t v) {
        u16(v);
        u16(v >> 16);
    }
    void str(const std::string& s, size_t max) {
        const size_t n = (std::min)(s.size(), max);
        u8(uint32_t(n));
        out.insert(out.end(), s.begin(), s.begin() + std::ptrdiff_t(n));
    }
};

// Liest mit Grenzen: nach dem ersten Fehler ist ok false und alles Weitere 0.
struct Reader {
    const Bytes& in;
    size_t pos = 0;
    bool ok = true;

    explicit Reader(const Bytes& bytes) : in(bytes) {}
    uint32_t u8() {
        if (!ok || pos >= in.size()) {
            ok = false;
            return 0;
        }
        return in[pos++];
    }
    uint32_t u16() {
        const uint32_t lo = u8();
        return lo | u8() << 8;
    }
    uint32_t u32() {
        const uint32_t lo = u16();
        return lo | u16() << 16;
    }
    // Wert unter limit, sonst Fehler.
    uint32_t below(uint32_t v, uint32_t limit) {
        if (v >= limit) ok = false;
        return ok ? v : 0;
    }
    std::string str(size_t max) {
        const size_t n = u8();
        std::string s;
        if (n > max) ok = false;
        for (size_t i = 0; ok && i < n; ++i) {
            const uint32_t c = u8();
            if (c < 32 || c > 126) ok = false;
            s += char(c);
        }
        return ok ? s : std::string();
    }
};

void write_lobby(Writer& w, const LobbyInfo& l) {
    w.str(l.map, kMaxMapPath);
    w.u8(l.max_gruntz);
    for (const Seat& s : l.seats) {
        w.u8(uint32_t(s.kind));
        w.str(s.name, kMaxName);
    }
    w.u32(l.map_size);
    w.u32(l.map_hash);
}

void read_lobby(Reader& r, LobbyInfo& l) {
    l.map = r.str(kMaxMapPath);
    l.max_gruntz = uint8_t(r.below(r.u8(), 16));
    if (l.max_gruntz < 1) r.ok = false;
    for (Seat& s : l.seats) {
        s.kind = SeatKind(r.below(r.u8(), uint32_t(SeatKind::Hard) + 1));
        s.name = r.str(kMaxName);
    }
    l.map_size = r.u32();
    l.map_hash = r.u32();
}

void write_commands(Writer& w, const std::vector<NetCommand>& commands) {
    const size_t n = (std::min)(commands.size(), kMaxCommandsPerMessage);
    w.u8(uint32_t(n));
    for (size_t i = 0; i < n; ++i) {
        const NetCommand& c = commands[i];
        w.u8(c.team);
        w.u8(c.kind);
        w.u8(c.add ? 1 : 0);
        w.u32(uint32_t(c.a));
        w.u32(uint32_t(c.b));
        w.u32(uint32_t(c.c));
        w.u32(uint32_t(c.d));
    }
}

void read_commands(Reader& r, std::vector<NetCommand>& commands) {
    const size_t n = r.u8();
    if (n > kMaxCommandsPerMessage) r.ok = false;
    for (size_t i = 0; r.ok && i < n; ++i) {
        NetCommand c;
        c.team = uint8_t(r.below(r.u8(), kSeats));
        c.kind = uint8_t(r.u8());
        c.add = r.below(r.u8(), 2) != 0;
        c.a = int32_t(r.u32());
        c.b = int32_t(r.u32());
        c.c = int32_t(r.u32());
        c.d = int32_t(r.u32());
        if (r.ok) commands.push_back(c);
    }
}

// Printable ASCII only, at most max characters, no spaces at the ends.
std::string clean_text(const std::string& text, size_t max) {
    std::string out;
    for (const char c : text)
        if (c >= 32 && c <= 126 && out.size() < max) out += c;
    while (!out.empty() && out.back() == ' ') out.pop_back();
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    return out;
}

}  // namespace

Bytes encode(const Message& m) {
    Writer w;
    w.u8(uint32_t(m.type));
    switch (m.type) {
        case MessageType::Hello:
            w.u32(kMagic);
            w.u16(m.version);
            w.str(m.name, kMaxName);
            break;
        case MessageType::Welcome:
        case MessageType::Left:
            w.u8(m.seat);
            break;
        case MessageType::Lobby:
        case MessageType::Start:
            write_lobby(w, m.lobby);
            break;
        case MessageType::MapCheck:
            w.u32(m.lobby.map_size);
            w.u32(m.lobby.map_hash);
            w.u8(m.has_map ? 1 : 0);
            break;
        case MessageType::Ready:
            w.u32(m.sum);
            break;
        case MessageType::Input:
        case MessageType::Turn:
            if (m.type == MessageType::Turn) w.u32(m.turn);
            write_commands(w, m.commands);
            break;
        case MessageType::Ack:
            w.u32(m.turn);
            w.u32(m.sum);
            break;
        case MessageType::Desync:
            w.u32(m.turn);
            break;
        case MessageType::Bye:
            w.u8(uint32_t(m.reason));
            break;
        case MessageType::Ping:
        case MessageType::Pong:
            w.u32(m.stamp);
            break;
        case MessageType::Chat:
            w.u8(m.seat);
            w.str(m.text, kMaxChat);
            break;
        default:
            break;
    }
    return w.out;
}

bool decode(const Bytes& bytes, Message& m) {
    if (bytes.empty() || bytes.size() > kMaxMessage) return false;
    Reader r(bytes);
    m = Message();
    const uint32_t type = r.u8();
    if (type < uint32_t(MessageType::Hello) || type >= uint32_t(MessageType::Count)) return false;
    m.type = MessageType(type);
    switch (m.type) {
        case MessageType::Hello:
            if (r.u32() != kMagic) r.ok = false;
            m.version = uint16_t(r.u16());
            m.name = r.str(kMaxName);
            break;
        case MessageType::Welcome:
        case MessageType::Left:
            m.seat = uint8_t(r.below(r.u8(), kSeats));
            break;
        case MessageType::Lobby:
        case MessageType::Start:
            read_lobby(r, m.lobby);
            break;
        case MessageType::MapCheck:
            m.lobby.map_size = r.u32();
            m.lobby.map_hash = r.u32();
            m.has_map = r.below(r.u8(), 2) != 0;
            break;
        case MessageType::Ready:
            m.sum = r.u32();
            break;
        case MessageType::Input:
        case MessageType::Turn:
            if (m.type == MessageType::Turn) m.turn = r.u32();
            read_commands(r, m.commands);
            break;
        case MessageType::Ack:
            m.turn = r.u32();
            m.sum = r.u32();
            break;
        case MessageType::Desync:
            m.turn = r.u32();
            break;
        case MessageType::Bye:
            m.reason = Reason(r.below(r.u8(), uint32_t(Reason::Count)));
            break;
        case MessageType::Ping:
        case MessageType::Pong:
            m.stamp = r.u32();
            break;
        case MessageType::Chat:
            m.seat = uint8_t(r.below(r.u8(), kSeats));
            m.text = r.str(kMaxChat);
            if (m.text.empty()) r.ok = false;
            break;
        default:
            r.ok = false;
            break;
    }
    return r.ok && r.pos == bytes.size();  // auch Überhang ist kaputt
}

std::string clean_name(const std::string& name, const std::string& fallback) {
    const std::string out = clean_text(name, kMaxName);
    return out.empty() ? fallback : out;
}

std::string clean_chat(const std::string& text) {
    return clean_text(text, kMaxChat);
}

uint32_t hash_bytes(const uint8_t* data, size_t size) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < size; ++i) {
        h ^= data[i];
        h *= 16777619u;
    }
    return h;
}

}  // namespace gruntz::net
