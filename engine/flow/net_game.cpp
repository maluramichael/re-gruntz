#include "flow/net_game.h"

#include "assets/rez_archive.h"

namespace gruntz {

net::NetCommand to_net(const GameCommand& c) {
    net::NetCommand n;
    n.team = c.team;
    n.kind = uint8_t(c.kind);
    n.add = c.add;
    n.a = c.a;
    n.b = c.b;
    n.c = c.c;
    n.d = c.d;
    return n;
}

GameCommand from_net(const net::NetCommand& n) {
    GameCommand c;
    c.team = n.team;
    c.kind = GameCommand::Kind(char(n.kind));
    c.add = n.add;
    c.a = n.a;
    c.b = n.b;
    c.c = n.c;
    c.d = n.d;
    return c;
}

net::NetCommand NetSim::leave_command(int seat) const {
    GameCommand c;
    c.kind = GameCommand::Kind::Resign;
    c.team = uint8_t(seat);
    return to_net(c);
}

bool net_map_allowed(const GameData& data, const std::string& path) {
    const bool folder = path.compare(0, 11, "GAME/MULTI/") == 0 || path.compare(0, 13, "GAME/BATTLEZ/") == 0;
    return folder && path.size() <= net::kMaxMapPath && path.size() > 4 &&
           path.compare(path.size() - 4, 4, ".WWD") == 0 && normalize_rez_path(path) == path && data.find(path);
}

bool net_map_identity(const GameData& data, const std::string& path, uint32_t& size, uint32_t& hash) {
    if (!net_map_allowed(data, path)) return false;
    const ByteView bytes = data.load(path);
    size = uint32_t(bytes.size);
    hash = net::hash_bytes(bytes.data, bytes.size);
    return true;
}

std::string map_title(const std::string& path) {
    std::string name = path.substr(path.find_last_of('/') + 1);
    if (name.size() > 4) name.resize(name.size() - 4);
    return name;
}

}  // namespace gruntz
