#include "flow/net_game.h"

#include <exception>
#include <vector>

#include "assets/custom_levels.h"
#include "assets/rez_archive.h"
#include "core/file.h"

namespace gruntz {

namespace {

constexpr int kLookAgainMs = 2000;

static_assert(sizeof(kCustomMapPrefix) - 1 + kMaxCustomMapName <= net::kMaxMapPath);

}  // namespace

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

std::optional<OwnMap> own_net_map(const GameData& data, const std::string& custom_dir, const std::string& map) {
    if (net_map_allowed(data, map)) {
        const ByteView bytes = data.load(map);
        return OwnMap{map, uint32_t(bytes.size), net::hash_bytes(bytes.data, bytes.size)};
    }
    const std::string name = find_custom_map(custom_dir, map);
    if (name.empty()) return std::nullopt;
    const std::string file = path_join(custom_dir, name);
    try {
        const std::vector<uint8_t> bytes = read_file(file);
        if (!fits_network_game(WwdLevel::decode(ByteView{bytes.data(), bytes.size()}))) return std::nullopt;
        return OwnMap{file, uint32_t(bytes.size()), net::hash_bytes(bytes.data(), bytes.size())};
    } catch (const std::exception&) {  // no log: MapWatch asks again and again
        return std::nullopt;
    }
}

std::string net_map_problem(const std::optional<OwnMap>& own, const net::LobbyInfo& lobby) {
    if (own && own->size == lobby.map_size && own->hash == lobby.map_hash) return {};
    if (!is_custom_map(lobby.map)) return "Your copy of the map differs.";
    const std::string name = file_name_of(lobby.map);
    if (!own) return "Put " + name + " into your Custom folder.";
    return "Your " + name + " differs. Put " + name + " of the host into your Custom folder.";
}

bool MapWatch::update(int ms, const GameData& data, const std::string& custom_dir, const net::LobbyInfo& lobby) {
    if (lobby.map.empty()) return false;
    since_ms_ += ms;
    const bool changed = lobby.map != map_ || lobby.map_size != size_ || lobby.map_hash != hash_;
    if (!changed && (problem_.empty() || since_ms_ < kLookAgainMs)) return false;
    since_ms_ = 0;
    map_ = lobby.map;
    size_ = lobby.map_size;
    hash_ = lobby.map_hash;
    const std::string before = problem_;
    problem_ = net_map_problem(own_net_map(data, custom_dir, map_), lobby);
    return changed || problem_ != before;
}

std::string map_title(const std::string& path) {
    std::string name = path.substr(path.find_last_of('/') + 1);
    if (name.size() > 4) name.resize(name.size() - 4);
    return name;
}

}  // namespace gruntz
