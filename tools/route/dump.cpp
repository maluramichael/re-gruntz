// route_dump <spielverzeichnis> <levelpfad|nummer|T1..T4> [-text]: Karte, Gegenstände, Schalter und Hilfetexte eines
// Levels aus den Spieldaten lesen. Hilfe beim Schreiben der Routen (routes/), ändert nichts.
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "assets/exe_strings.h"
#include "assets/rez_archive.h"
#include "assets/world.h"
#include "game/game.h"
#include "game/items.h"
#include "symbol.h"

using namespace gruntz;
using gruntz::route::symbol;

namespace {

std::string level_path(const std::string& s) {
    if (s.size() == 2 && s[0] == 'T') return "AREA1/WORLDZ/TRAINING" + s.substr(1) + ".WWD";
    if (s.find('/') != std::string::npos) return s;
    const int n = std::atoi(s.c_str());
    return "AREA" + std::to_string((n - 1) / 4 + 1) + "/WORLDZ/LEVEL" + std::to_string(n) + ".WWD";
}

// The map with numbered columns and rows: items ?, forts F, own Gruntz @, enemies E, else the tile symbol.
void print_map(const Game& g, const WwdLevel& lv) {
    std::map<std::pair<int, int>, char> mark;
    for (const auto& i : g.items()) mark[{i.tile.x, i.tile.y}] = '?';
    for (const WwdObject& o : lv.main_plane().objects)
        if (o.logic == "ExitTrigger") {
            const TilePos p = tile_at(o.x, o.y);
            mark[{p.x, p.y}] = 'F';
        }
    for (const GruntInfo& gi : g.grunts()) mark[{gi.tile.x, gi.tile.y}] = gi.team == 0 && gi.ai.empty() ? '@' : 'E';

    std::printf("    ");
    for (int x = 0; x < g.tiles_x(); ++x) std::printf("%c", x % 10 == 0 ? char('0' + (x / 10) % 10) : ' ');
    std::printf("\n    ");
    for (int x = 0; x < g.tiles_x(); ++x) std::printf("%d", x % 10);
    std::printf("\n");
    for (int y = 0; y < g.tiles_y(); ++y) {
        std::printf("%3d ", y);
        for (int x = 0; x < g.tiles_x(); ++x) {
            const auto m = mark.find({x, y});
            std::printf("%c", m != mark.end() ? m->second : symbol(g, TilePos{x, y}));
        }
        std::printf("\n");
    }
}

void print_gruntz_and_items(const Game& g) {
    std::printf("\nGruntz:\n");
    for (const GruntInfo& gi : g.grunts())
        std::printf("  %d team %d (%d,%d) tool '%s' toy '%s' ai '%s'\n", gi.id, gi.team, gi.tile.x, gi.tile.y,
                    gi.tool.c_str(), gi.toy.c_str(), gi.ai.c_str());
    std::printf("Gegenstände:\n");
    for (const auto& i : g.items())
        if (i.item != "COIN") std::printf("  %s (%d,%d)\n", i.item.c_str(), i.tile.x, i.tile.y);
}

// Objects that only decorate or that the lists above show already.
bool quiet_object(const std::string& logic) {
    static const char* const kQuiet[] = {"GruntStartingPoint", "InGameIcon",  "GlobalAmbientSound", "EyeCandy",
                                         "AmbientSound",       "EyeCandyAni", "SingleAnimation",    "BehindCandy",
                                         "BehindCandyAni",     "FrontCandy",  "FrontCandyAni",      "DoNothing"};
    for (const char* q : kQuiet)
        if (logic == q) return true;
    return false;
}

// The tiles a trigger or switch links to (move, hit and attack rectangle, x * 256 + y each).
std::string links_of(const WwdObject& o) {
    std::string s;
    for (const WwdRect* rc : {&o.move_rect, &o.hit_rect, &o.attack_rect})
        for (int32_t v : {rc->left, rc->top, rc->right, rc->bottom})
            if (v) s += " (" + std::to_string(v / 256) + "," + std::to_string(v % 256) + ")";
    return s;
}

using FiredBy = std::map<std::pair<int, int>, std::vector<std::string>>;  // switch -> the triggers it fires

void print_trigger(const Game& g, const WwdObject& o, TilePos p, FiredBy& fired_by) {
    for (const WwdRect* rc : {&o.move_rect, &o.hit_rect, &o.attack_rect})
        for (int32_t v : {rc->left, rc->top, rc->right, rc->bottom})
            if (v)
                fired_by[{v / 256, v % 256}].push_back("(" + std::to_string(p.x) + "," + std::to_string(p.y) + ") " +
                                                       g.rules().type_name(g.tile(p)));
    std::printf("  %s (%d,%d) %s delay %d dauer %d rück %d%s <- Schalter%s\n", o.logic.c_str(), p.x, p.y,
                g.rules().type_name(g.tile(p)).c_str(), o.points, o.damage, o.health,
                o.logic == "TileSecretTrigger" ? (" setzt " + g.rules().type_name(o.smarts)).c_str() : "",
                links_of(o).c_str());
}

void print_object(const Game& g, const WwdObject& o, const std::vector<uint8_t>& exe, bool text, FiredBy& fired_by) {
    const TilePos p = tile_at(o.x, o.y);
    if (o.logic == "CoveredPowerup")
        std::printf("  verdeckt (%d,%d) %s danach %s\n", p.x, p.y, pickup_item(o.powerup).c_str(),
                    o.smarts ? g.rules().type_name(o.smarts).c_str() : "-");
    else if (o.logic == "TileTrigger" || o.logic == "TileSecretTrigger")
        print_trigger(g, o, p, fired_by);
    else if (o.logic == "TileTriggerSwitch") {
        if (o.smarts || !links_of(o).empty())
            std::printf("  Schalter (%d,%d) %s verlangt '%s' links%s\n", p.x, p.y,
                        g.rules().type_name(g.tile(p)).c_str(), o.smarts ? pickup_item(o.smarts).c_str() : "",
                        links_of(o).c_str());
    } else if (o.logic == "GiantRock")
        std::printf("  Riesenfels (%d,%d) darunter '%s'\n", p.x, p.y, pickup_item(o.powerup).c_str());
    else if (o.logic == "InGameText")
        std::printf("  Hilfebuch (%d,%d): %s\n", p.x, p.y, text ? exe_string(exe, uint32_t(o.smarts)).c_str() : "");
    else if (!quiet_object(o.logic))
        std::printf("  %s (%d,%d) powerup %d points %d damage %d smarts %d speed %d,%d,%d\n", o.logic.c_str(), p.x, p.y,
                    o.powerup, o.points, o.damage, o.smarts, o.speed_x, o.speed_y, o.speed);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const GameData data(argv[1]);
    const std::string path = level_path(argv[2]);
    const WwdLevel lv = WwdLevel::decode(data.load(path));
    Game g;
    const size_t at = path.rfind("LEVEL");
    g.load(data, lv, at != std::string::npos ? std::atoi(path.c_str() + at + 5) : 0, Game::kLoadingLeadMs);
    std::printf("%s \"%s\" %dx%d\n", path.c_str(), lv.name.c_str(), g.tiles_x(), g.tiles_y());
    print_map(g, lv);
    print_gruntz_and_items(g);

    const std::vector<uint8_t> exe = read_game_exe(argv[1]);
    std::printf("Objekte:\n");
    FiredBy fired_by;
    for (const WwdObject& o : lv.main_plane().objects) print_object(g, o, exe, argc > 3, fired_by);
    // Read the other way round: what does which switch fire? (Also those without a wanted tool, missing above.)
    std::printf("Schalter schalten:\n");
    for (const auto& [sw, triggers] : fired_by) {
        std::printf("  Schalter (%d,%d):", sw.first, sw.second);
        for (const std::string& t : triggers) std::printf(" %s;", t.c_str());
        std::printf("\n");
    }
    return 0;
}
