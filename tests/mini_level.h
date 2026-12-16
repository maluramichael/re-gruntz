#pragma once
// Kleine künstliche Level für Funktionstests (tests/test_features.cpp, test_toys.cpp ...): w x h Kacheln DEF im
// Gebiet 1, Objekte nach Bedarf, Hilfen zum Laufen und Warten in festen 10-ms-Schritten.
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "assets/world.h"
#include "check.h"
#include "game/game.h"
#include "game/items.h"
#include "game/tile_rules.h"

namespace gruntz::test {

inline std::string num(long long v) {
    return std::to_string(v);
}

inline int32_t tool_index(const std::string& tool) {
    if (tool.empty()) return 0;
    for (int32_t i = 1; i < 40; ++i)
        if (tool_from_index(i) == tool) return i;
    return 0;
}

// Künstliches Level im Gebiet 1: w x h Kacheln DEF (begehbar), Objekte nach Bedarf.
struct Mini {
    GameData data;
    WwdLevel level;
    Game game;
    TileRules rules{1};
    int w, h;

    explicit Mini(const std::string& dir, int width = 14, int height = 10) : data(dir), w(width), h(height) {
        level.tile_directory = "\\AREA1\\TILEZ";
        WwdPlane p;
        p.name = "Action";
        p.flags = WwdPlane::kMainPlane;
        p.tile_width = p.tile_height = 32;
        p.tiles_x = w;
        p.tiles_y = h;
        p.pixel_width = w * 32;
        p.pixel_height = h * 32;
        p.tiles.assign(size_t(w * h), 1);
        level.planes.push_back(p);
    }
    std::vector<WwdObject>& objects() { return level.planes[0].objects; }
    int32_t tile_id(const char* type) const { return rules.first_tile_of(type); }
    void set(int x, int y, const char* type) { level.planes[0].tiles[size_t(y * w + x)] = tile_id(type); }
    WwdObject& add(const char* logic, int x, int y) {
        WwdObject o;
        o.id = int32_t(objects().size()) + 1;
        o.logic = logic;
        o.x = tile_center(x);
        o.y = tile_center(y);
        objects().push_back(o);
        return objects().back();
    }
    void grunt(int x, int y, const std::string& tool = "", int team = 0) {
        WwdObject& o = add("GruntStartingPoint", x, y);
        o.powerup = tool_index(tool);
        o.smarts = team;
    }
    void icon(int x, int y, const std::string& image_ref) { add("InGameIcon", x, y).image_set = image_ref; }
    static int32_t link(int x, int y) { return x * 256 + y; }
    // TileTrigger auf (x, y), ausgelöst von den Schaltern an den Links.
    WwdObject& trigger(int x, int y, std::vector<int32_t> switch_links, int delay = 0, int duration = 0) {
        WwdObject& o = add("TileTrigger", x, y);
        o.points = delay;
        o.damage = duration;
        int32_t* slots[] = {&o.move_rect.left, &o.move_rect.top, &o.move_rect.right, &o.move_rect.bottom};
        for (size_t i = 0; i < switch_links.size() && i < 4; ++i) *slots[i] = switch_links[i];
        return o;
    }
    // lead: Vorlauf der Uhr zeitgesteuerter Objekte wie beim Start vom Ladebildschirm (Game::load).
    void start(uint32_t lead = 0) { game.load(data, level, 0, lead); }
    int32_t tile(int x, int y) const { return game.tile(TilePos{x, y}); }
    const std::string& type(int x, int y) const { return rules.type_name(tile(x, y)); }

    template <class F>
    long long run_until(uint32_t max_ms, F cond) {
        for (uint32_t t = 0; t <= max_ms; t += Game::kStepMs) {
            if (cond()) return t;
            game.tick(Game::kStepMs);
        }
        return cond() ? static_cast<long long>(max_ms) : -1;  // ohne Cast wird -1 zu 4294967295
    }
    void run(uint32_t ms) { game.tick(ms); }
    bool idle(int32_t id) const {
        GruntInfo i;
        return game.grunt(id, i) && !i.busy;
    }
    // Eigener Grunt auf (x, y), nach dem Eintritt bereit.
    int32_t ready(int x, int y) {
        const int32_t id = game.grunt_at(TilePos{x, y});
        run_until(10000, [&] { return idle(id); });
        return id;
    }
    bool order(int32_t id, int x, int y, bool use = false) {
        game.select(id);
        return use ? game.command_use(tile_center(x), tile_center(y))
                   : game.command_move(tile_center(x), tile_center(y));
    }
    bool walk(int32_t id, int x, int y, uint32_t max_ms = 20000, bool use = false) {
        if (!order(id, x, y, use)) return false;
        return run_until(max_ms, [&] {
                   GruntInfo i;
                   return !game.grunt(id, i) || !i.busy;
               }) >= 0;
    }
    GruntInfo info(int32_t id) const {
        GruntInfo i;
        game.grunt(id, i);
        return i;
    }
    bool event(GameEventKind kind, const std::string& part = std::string()) {
        for (const GameEvent& e : game.take_events())
            if (e.kind == kind &&
                (part.empty() || e.sound.find(part) != std::string::npos || e.detail.find(part) != std::string::npos))
                return true;
        return false;
    }
};

}  // namespace gruntz::test
