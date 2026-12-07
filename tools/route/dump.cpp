// route_dump <spielverzeichnis> <levelpfad|nummer|T1..T4> [-text]: Karte, Gegenstände, Schalter und Hilfetexte eines
// Levels aus den Spieldaten lesen. Hilfe beim Schreiben der Routen (tests/playthrough), ändert nichts.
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

using namespace gruntz;

namespace {

std::string level_path(const std::string& s) {
    if (s.size() == 2 && s[0] == 'T') return "AREA1/WORLDZ/TRAINING" + s.substr(1) + ".WWD";
    if (s.find('/') != std::string::npos) return s;
    const int n = std::atoi(s.c_str());
    return "AREA" + std::to_string((n - 1) / 4 + 1) + "/WORLDZ/LEVEL" + std::to_string(n) + ".WWD";
}

char symbol(const Game& g, TilePos p) {
    const uint64_t t = g.traits(p);
    const std::string& type = g.rules().type_name(g.tile(p));
    Facing f;
    if (t & kTraitSwitch) {
        if (t & kTraitCheckpointSwitch) return 'C';
        if (t & kTraitSecretSwitch) return '$';
        if (t & kTraitOrangeSwitch) return 'N';
        if (t & kTraitTimeSwitch) return 'T';
        if (t & kTraitRedSwitch) return 'Q';
        if (t & kTraitPurpleSwitch) return 'U';
        if (t & kTraitManySwitch) return 'M';
        if (t & kTraitOneSwitch) return '1';
        if (t & kTraitHoldSwitch) return 'H';
        return 'S';
    }
    if (t & kTraitGiantRock) return 'G';
    if (t & kTraitBreak) return (t & kTraitBrickz) ? 'K' : 'R';
    if (t & kTraitHole) return 'O';
    if (t & kTraitMound) return 'm';
    if (t & kTraitWater) return '~';
    if (t & kTraitDeath) return 'D';
    if (TileRules::arrow_direction(g.tile(p), f)) {
        const char* a = "^/>\\v/<\\";
        return a[int(f)];
    }
    if (TileRules::is_intersection(g.tile(p))) return '+';
    if (t & (kTraitPyramid | kTraitManyPyramid | kTraitRedPyramid | kTraitTimePyramid | kTraitOrangePyramid))
        return (t & (kTraitSolid | kTraitNogo)) ? 'A' : '_';
    if (t & kTraitPain) return '*';
    if (t & kTraitCrumble) return '%';
    if (type.find("BRIDGE") != std::string::npos) return '=';
    if (t & kTraitSolid) return '#';
    if (t & kTraitNogo) return 'x';
    if (t & kTraitDig) return 'd';
    if (t & kTraitBrickz) return 'b';
    return '.';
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

    std::printf("\nGruntz:\n");
    for (const GruntInfo& gi : g.grunts())
        std::printf("  %d team %d (%d,%d) tool '%s' toy '%s' ai '%s'\n", gi.id, gi.team, gi.tile.x, gi.tile.y,
                    gi.tool.c_str(), gi.toy.c_str(), gi.ai.c_str());
    std::printf("Gegenstände:\n");
    for (const auto& i : g.items())
        if (i.item != "COIN") std::printf("  %s (%d,%d)\n", i.item.c_str(), i.tile.x, i.tile.y);

    const std::vector<uint8_t> exe = read_game_exe(argv[1]);
    std::printf("Objekte:\n");
    for (const WwdObject& o : lv.main_plane().objects) {
        const TilePos p = tile_at(o.x, o.y);
        const auto links = [&] {
            std::string s;
            for (const WwdRect* rc : {&o.move_rect, &o.hit_rect, &o.attack_rect})
                for (int32_t v : {rc->left, rc->top, rc->right, rc->bottom})
                    if (v) s += " (" + std::to_string(v / 256) + "," + std::to_string(v % 256) + ")";
            return s;
        };
        if (o.logic == "CoveredPowerup")
            std::printf("  verdeckt (%d,%d) %s danach %s\n", p.x, p.y, pickup_item(o.powerup).c_str(),
                        o.smarts ? g.rules().type_name(o.smarts).c_str() : "-");
        else if (o.logic == "TileTrigger" || o.logic == "TileSecretTrigger")
            std::printf("  %s (%d,%d) %s delay %d dauer %d rück %d%s <- Schalter%s\n", o.logic.c_str(), p.x, p.y,
                        g.rules().type_name(g.tile(p)).c_str(), o.points, o.damage, o.health,
                        o.logic == "TileSecretTrigger" ? (" setzt " + g.rules().type_name(o.smarts)).c_str() : "",
                        links().c_str());
        else if (o.logic == "TileTriggerSwitch") {
            if (o.smarts || !links().empty())
                std::printf("  Schalter (%d,%d) %s verlangt '%s' links%s\n", p.x, p.y,
                            g.rules().type_name(g.tile(p)).c_str(), o.smarts ? pickup_item(o.smarts).c_str() : "",
                            links().c_str());
        } else if (o.logic == "GiantRock")
            std::printf("  Riesenfels (%d,%d) darunter '%s'\n", p.x, p.y, pickup_item(o.powerup).c_str());
        else if (o.logic == "InGameText")
            std::printf("  Hilfebuch (%d,%d): %s\n", p.x, p.y,
                        argc > 3 ? exe_string(exe, uint32_t(o.smarts)).c_str() : "");
        else if (o.logic == "GruntStartingPoint" || o.logic == "InGameIcon" || o.logic == "GlobalAmbientSound" ||
                 o.logic == "EyeCandy" || o.logic == "AmbientSound" || o.logic == "EyeCandyAni" ||
                 o.logic == "SingleAnimation" || o.logic == "BehindCandy" || o.logic == "BehindCandyAni" ||
                 o.logic == "FrontCandy" || o.logic == "FrontCandyAni" || o.logic == "DoNothing")
            continue;
        else
            std::printf("  %s (%d,%d) powerup %d points %d damage %d smarts %d speed %d,%d,%d\n", o.logic.c_str(), p.x,
                        p.y, o.powerup, o.points, o.damage, o.smarts, o.speed_x, o.speed_y, o.speed);
    }
    return 0;
}
