// Levelobjekte (progress/features.txt, Bereich Objects, Karte 3260). Regeln nach den Dizgruntled-Controllern, die
// je Fall genannt sind.
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "flow/session.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

// Zählt Töne mit diesem Namensteil an Kachel p seit dem letzten Aufruf.
int sounds_at(Mini& m, const std::string& part, TilePos p) {
    int n = 0;
    for (const GameEvent& e : m.game.take_events())
        if (e.kind == GameEventKind::Sound && e.sound.find(part) != std::string::npos && e.x == tile_center(p.x) &&
            e.y == tile_center(p.y))
            ++n;
    return n;
}

}  // namespace

// Objects | Teleporters (WormholeController, GruntController.teleport): Betreten bringt den Grunt ans Ziel, er
// landet nach 4600 ms und ist nach 6370 ms bereit; ein grünes Wurmloch öffnet sich 5370 ms nach der Benutzung neu.
GRUNTZ_TEST_DATA(feature_teleporter) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    WwdObject& t = m.add("Teleporter", 5, 4);
    t.speed_x = 11;
    t.speed_y = 6;
    m.start();
    const int32_t g = m.ready(2, 4);
    m.order(g, 5, 4);
    const long long gone = m.run_until(10000, [&] { return m.info(g).tile == (TilePos{11, 6}); });
    check(gone >= 0 && m.info(g).action == GruntAction::Entrance, "auf das Wurmloch: Grunt erscheint bei (11,6)");
    m.game.take_events();
    const long long ready = m.run_until(10000, [&] { return !m.info(g).busy; });
    check(ready >= 6360 && ready <= 6380, "nach 6370 ms bereit (" + num(ready) + ")");
    check(m.game.grunt_at(TilePos{11, 6}) == g, "belegt die Zielkachel");
    // Benutzt bei gone, neu offen bei gone + 5370: in den nächsten Millisekunden der Ton am Start.
    const long long reopen = m.run_until(2000, [&] { return sounds_at(m, "TELEPORTEROPEN", TilePos{5, 4}) > 0; });
    check(reopen >= 0, "grünes Wurmloch öffnet sich neu (" + num(reopen) + " ms nach der Bereitschaft)");
}

// Objects | Secret teleporters and secret levels (WormholeTriggerController): der geheime Auslöser öffnet ein rotes
// Wurmloch am Eingang, das zum Ziel führt. Geheimlevel-Dateien gibt es in den Daten nicht (docs/module-game.md).
GRUNTZ_TEST_DATA(feature_secret_teleporter) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 6);
    WwdObject& t = m.add("SecretTeleporterTrigger", 3, 6);
    t.score = 6;
    t.points = 6;
    t.speed_x = 12;
    t.speed_y = 3;
    m.start();
    const int32_t g = m.ready(2, 6);
    m.game.take_events();
    m.walk(g, 3, 6);
    bool voice = false;
    for (const GameEvent& e : m.game.take_events()) voice |= e.sound.find("SECRETSPOT") != std::string::npos;
    m.run(1000);
    m.walk(g, 6, 6, 20000);
    check(voice, "Auslöser: Stimme SECRETSPOT");
    const long long t2 = m.run_until(8000, [&] { return m.info(g).tile == (TilePos{12, 3}) && !m.info(g).busy; });
    check(t2 >= 0, "rotes Wurmloch bei (6,6) führt nach (12,3)");
}

// Objects | Secret teleporters: Liegt der Auslöser unter einem Loch, öffnet ihn auch der Grunt, der hineinfällt
// (Tipps, Teleporterz; Level 17 und 32).
GRUNTZ_TEST_DATA(feature_secret_teleporter_under_hole) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 6);
    m.set(3, 6, "HOLE");
    WwdObject& t = m.add("SecretTeleporterTrigger", 3, 6);
    t.score = 6;
    t.points = 6;
    t.speed_x = 12;
    t.speed_y = 3;
    m.start();
    const int32_t g = m.ready(2, 6);
    m.game.take_events();
    const bool arrive = true;  // die Kachel prüfen, als wäre er hingelaufen
    m.game.place_grunt(g, TilePos{3, 6}, arrive);
    bool voice = false;
    for (const GameEvent& e : m.game.take_events()) voice |= e.sound.find("SECRETSPOT") != std::string::npos;
    check(voice, "ein Grunt im Loch löst den Auslöser aus (Stimme SECRETSPOT)");
}

// Objects | Static hazards (StaticHazardController): bricht nach points ms aus, tötet von 250 bis 650 ms auf der
// eigenen Kachel (Gebiet ohne eigene Werte: SINK), ruht damage + 500 ms; ein Grunt eine Kachel daneben überlebt.
GRUNTZ_TEST_DATA(feature_static_hazard) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 2);
    m.grunt(2, 6);
    WwdObject& h = m.add("StaticHazard", 6, 4);
    h.points = 8000;  // erst ausbrechen, wenn beide stehen
    h.damage = 2000;
    m.start();
    const int32_t a = m.ready(2, 2), b = m.ready(2, 6);
    m.game.place_grunt(a, TilePos{6, 4});
    m.game.place_grunt(b, TilePos{7, 4});
    std::string kind;
    const long long t = m.run_until(10000, [&] {
        for (const GameEvent& e : m.game.take_events())
            if (e.kind == GameEventKind::Death && e.grunt_id == a) kind = e.detail;
        return !kind.empty();
    });
    check(t >= 0 && kind == "SINK", "Grunt auf der Falle stirbt (" + kind + ", " + num(t) + " ms)");
    GruntInfo other;
    check(m.game.grunt(b, other) && other.alive, "Nachbar eine Kachel daneben lebt");
}

// Objects | Spotlights (SpotLightController): kreist mit Radius smarts Kacheln, Umlauf 2 * damage ms; wer im Licht
// steht, stirbt mit KAROKE, danach steht das Licht 13650 ms auf ihm.
GRUNTZ_TEST_DATA(feature_spotlight) {
    Mini m(game_dir, 16, 12);
    m.grunt(2, 2);
    WwdObject& s = m.add("SpotLight", 7, 5);
    s.smarts = 2;
    s.damage = 2000;  // Umlauf 4000 ms
    s.direction = 1;  // im Uhrzeigersinn: Start links (5,5), nach 1000 ms oben (7,3), nach 3000 ms unten (7,7)
    m.start();
    int32_t light = 0, x = 0, y = 0;
    const auto follow = [&] {
        for (const ObjectChange& c : m.game.take_object_changes()) {
            if (c.kind == ObjectChange::Kind::Added && c.image_set == "AREA5/IMAGEZ/SPOTLIGHT") light = c.item_id;
            if (c.item_id == light && light && c.kind != ObjectChange::Kind::Removed) {
                x = c.x;
                y = c.y;
            }
        }
    };
    follow();
    check(x == tile_center(5) && y == tile_center(5), "Licht beginnt links der Mitte (" + num(x) + "," + num(y) + ")");
    m.run(1000);
    follow();
    check(std::abs(x - tile_center(7)) <= 12 && std::abs(y - tile_center(3)) <= 12,
          "nach einem Viertel oben (" + num(x) + "," + num(y) + ")");
    const int32_t g = m.ready(2, 2);
    m.game.place_grunt(g, TilePos{7, 7});
    std::string kind;
    const long long t = m.run_until(5000, [&] {
        for (const GameEvent& e : m.game.take_events())
            if (e.kind == GameEventKind::Death && e.grunt_id == g) kind = e.detail;
        return !kind.empty();
    });
    check(t >= 0 && kind == "KAROKE", "Grunt im Lichtkreis muss singen (" + kind + ", " + num(t) + " ms)");
}

namespace {
std::string death_of(Mini& m, int32_t g, uint32_t max_ms, long long& at) {
    std::string kind;
    at = m.run_until(max_ms, [&] {
        for (const GameEvent& e : m.game.take_events())
            if (e.kind == GameEventKind::Death && e.grunt_id == g) kind = e.detail;
        return !kind.empty();
    });
    return kind;
}
}  // namespace

// Objects | Rain clouds (RainCloudController): fährt mit speed ms je Kachel von Punkt zu Punkt, wer bis 42 Pixel je
// Achse unter ihr steht, stirbt mit ELECTROCUTE.
GRUNTZ_TEST_DATA(feature_rain_cloud) {
    Mini m(game_dir, 18, 10);
    m.grunt(2, 2);
    WwdObject& c = m.add("RainCloud", 4, 6);
    c.move_rect.left = 14;
    c.move_rect.top = 6;
    c.speed = 500;
    m.start();
    const int32_t g = m.ready(2, 2);
    m.game.place_grunt(g, TilePos{14, 4});  // zwei Kacheln über dem Weg: sicher
    long long at = 0;
    check(death_of(m, g, 6000, at).empty(), "zwei Kacheln neben dem Weg: kein Blitz");
    m.game.place_grunt(g, TilePos{9, 6});
    const std::string kind = death_of(m, g, 12000, at);
    check(kind == "ELECTROCUTE", "auf dem Weg: Blitz (" + kind + ", " + num(at) + " ms)");

    // Karte 3916: getroffen wird im Kasten (42 je Achse), auch schräg neben dem Wendepunkt (Abstand 45).
    Mini d(game_dir, 18, 10);
    d.grunt(15, 5);
    WwdObject& v = d.add("RainCloud", 4, 6);
    v.move_rect.left = 14;
    v.move_rect.top = 6;
    v.speed = 500;
    d.start();
    const int32_t corner = d.game.grunt_at(TilePos{15, 5});
    check(death_of(d, corner, 20000, at) == "ELECTROCUTE", "schräg am Wendepunkt: Blitz");

    // Computer-Gruntz überleben die Wolke im Einzelspieler (Gruntz.exe FUN_004b4010: nur Team 0, Level 26 braucht den
    // Gauntletz-Gegner 18 lebend).
    Mini n(game_dir, 18, 10);
    n.grunt(2, 2);
    n.grunt(9, 6, "", 1);
    WwdObject& w = n.add("RainCloud", 4, 6);
    w.move_rect.left = 14;
    w.move_rect.top = 6;
    w.speed = 500;
    n.start();
    int32_t foe = 0;
    for (const GruntInfo& i : n.game.grunts())
        if (i.team == 1) foe = i.id;
    check(foe != 0 && death_of(n, foe, 12000, at).empty(), "Computer-Grunt auf dem Weg der Wolke: kein Blitz");
}

// Objects | UFOs (UFOController): zwei Lichter 64 Pixel links und rechts, wer im Licht steht, schmilzt
// (MELT) und hinterlässt eine Pfütze.
GRUNTZ_TEST_DATA(feature_ufo) {
    Mini m(game_dir, 16, 12);
    m.grunt(2, 2);
    m.add("UFO", 7, 6).image_set = "LEVEL_UFO";
    m.start();
    const int32_t g = m.ready(2, 2);
    m.game.place_grunt(g, TilePos{9, 6});
    long long at = 0;
    const std::string kind = death_of(m, g, 8000, at);
    check(kind == "MELT", "im Licht des UFOs: geschmolzen (" + kind + ", " + num(at) + " ms)");
    bool puddle = false;
    for (const TilePos& p : m.game.puddles()) puddle |= p == (TilePos{9, 6});
    check(puddle, "Pfütze bleibt");
}

// Card 5731: spot lights and UFO lights share the hit rule of the original (Gruntz.exe SpotLight::Update 0x004b1ae0,
// FindHitGrunt 0x00475b30): 14 pixels per axis, single player only team 0, nobody invulnerable.
namespace {
// Follows the pictures of the lights: every place they were put, newest last.
struct LightTrace {
    std::map<int32_t, std::vector<std::pair<int32_t, int32_t>>> at;
    void read(Game& game) {
        for (const ObjectChange& c : game.take_object_changes()) {
            const bool light =
                c.kind == ObjectChange::Kind::Added && c.image_set.find("SPOTLIGHT") != std::string::npos;
            if (light || (c.kind == ObjectChange::Kind::Moved && at.count(c.item_id)))
                at[c.item_id].push_back({c.x, c.y});
        }
    }
    // Is any light right now at the centre of the tile?
    bool on(TilePos p) const {
        for (const auto& l : at)
            if (l.second.back() == std::make_pair(tile_center(p.x), tile_center(p.y))) return true;
        return false;
    }
};
// Spot light: centre (7,6), radius 2 tiles, 4 s per turn. UFO: stands at (7,6), its lights turn on the same circle.
enum class Light { Spot, Ufo };
void add_light(Mini& m, Light kind) {
    const bool ufo = kind == Light::Ufo;
    WwdObject& o = m.add(ufo ? "UFO" : "SpotLight", 7, 6);
    if (ufo) {
        o.image_set = "LEVEL_UFO";
        o.face_dir = 2000;
    } else {
        o.smarts = 2;
        o.damage = 2000;
    }
}
}  // namespace

// Objects | Spotlights: the area is a square, not a circle. (8,7) lies 13 pixels per axis (19 in a straight line)
// inside the circle of the light, (9,8) lies 19 per axis outside.
GRUNTZ_TEST_DATA(feature_spotlight_square_hit) {
    for (const bool inside : {true, false}) {
        Mini m(game_dir, 16, 12);
        m.grunt(2, 2);
        add_light(m, Light::Spot);
        m.start();
        const int32_t g = m.ready(2, 2);
        m.game.place_grunt(g, inside ? TilePos{8, 7} : TilePos{9, 8});
        long long at = 0;
        const std::string kind = death_of(m, g, 9000, at);
        check(kind == (inside ? "KAROKE" : ""), std::string(inside ? "13" : "19") + " pixels per axis: '" + kind + "'");
    }
}

// Objects | UFOs: the same square. The UFO flies one row down over 16 columns without turning its lights, so a light
// passes (12,6) 12 pixels below its centre and (14,6) 16 pixels below, which the old circle of 20 still hit.
GRUNTZ_TEST_DATA(feature_ufo_square_hit) {
    for (const bool inside : {true, false}) {
        Mini m(game_dir, 26, 12);
        m.grunt(2, 2);
        WwdObject& o = m.add("UFO", 4, 6);
        o.image_set = "LEVEL_UFO";
        o.move_rect.left = 20;
        o.move_rect.top = 7;
        o.speed = 500;
        o.face_dir = 100000000;
        m.start();
        const int32_t g = m.ready(2, 2);
        m.game.place_grunt(g, TilePos{inside ? 12 : 14, 6});
        long long at = 0;
        const std::string kind = death_of(m, g, 17000, at);  // a whole way there and back
        check(kind == (inside ? "MELT" : ""), std::string(inside ? "12" : "16") + " pixels: '" + kind + "'");
    }
}

// Objects | Spotlights, UFOs: in single player the lights pass over computer gruntz, and nobody invulnerable is hit.
GRUNTZ_TEST_DATA(feature_lights_spare_foes_and_invulnerable) {
    for (const Light light : {Light::Spot, Light::Ufo}) {
        const std::string what = light == Light::Ufo ? "UFO" : "spot light";
        long long at = 0;
        Mini m(game_dir, 16, 12);
        m.grunt(2, 2);
        m.grunt(7, 8, "", 1);
        add_light(m, light);
        m.start();
        const int32_t foe = m.game.grunt_at(TilePos{7, 8});
        check(foe != 0 && death_of(m, foe, 9000, at).empty() && m.info(foe).tile == (TilePos{7, 8}),
              what + ": computer grunt under the light lives");

        Mini n(game_dir, 16, 12);
        n.grunt(2, 2);
        n.icon(3, 2, "GAME_INGAMEICONZ_POWERUPZ_INVULNERABILITY");
        add_light(n, light);
        n.start();
        const int32_t g = n.ready(2, 2);
        n.walk(g, 3, 2);
        check(n.info(g).powerup == "INVULNERABILITY", "invulnerable");
        n.game.place_grunt(g, TilePos{7, 8});
        check(death_of(n, g, 9000, at).empty(), what + ": invulnerable grunt lives");
        check(!death_of(n, g, 20000, at).empty(), what + ": and dies once it has worn off");
    }
}

// Objects | Spotlights: after a hit the light jumps onto the grunt, stays until it has sung to the end and goes on from
// where it left its circle.
GRUNTZ_TEST_DATA(feature_spotlight_stays_on_grunt) {
    Mini m(game_dir, 16, 12);
    m.grunt(2, 2);
    add_light(m, Light::Spot);
    m.start();
    const int32_t g = m.ready(2, 2);
    LightTrace lights;
    const TilePos p{8, 7};  // next to the circle, the light only gets here by jumping
    m.game.place_grunt(g, p);
    long long at = 0;
    check(death_of(m, g, 9000, at) == "KAROKE", "hit");
    lights.read(m.game);
    check(lights.on(p), "the light is on the grunt");
    m.run(13500);
    lights.read(m.game);
    check(lights.on(p), "still there after 13500 ms");
    m.run(300);
    lights.read(m.game);
    const auto& t = lights.at.begin()->second.back();
    const int dx = t.first - tile_center(7), dy = t.second - tile_center(6);
    check(!lights.on(p) && std::abs(std::hypot(dx, dy) - 64) < 2 && std::abs(dx - 45) < 24 && std::abs(dy - 45) < 24,
          "then on its circle again near the place it left (" + num(dx) + "," + num(dy) + ")");
}

// Objects | UFOs: the light jumps onto the grunt as well, but a melting grunt is gone at once, so it is back on its way
// with the next tick and has not lost any time.
GRUNTZ_TEST_DATA(feature_ufo_light_moves_on) {
    Mini m(game_dir, 16, 12), free(game_dir, 16, 12);
    LightTrace lights, undisturbed;
    const TilePos p{8, 8};
    for (Mini* k : {&m, &free}) {
        k->grunt(2, 2);
        add_light(*k, Light::Ufo);
        k->start();
    }
    const int32_t g = m.ready(2, 2);
    free.ready(2, 2);
    m.game.place_grunt(g, p);
    long long at = 0;
    check(death_of(m, g, 9000, at) == "MELT", "hit");
    lights.read(m.game);
    check(lights.on(p), "the light is on the grunt");
    free.run(uint32_t(at));
    m.run(100);
    free.run(100);
    lights.read(m.game);
    undisturbed.read(free.game);
    bool same = lights.at.size() == 2 && undisturbed.at.size() == 2;
    for (const auto& l : lights.at) same = same && undisturbed.at[l.first].back() == l.second.back();
    check(same && !lights.on(p), "100 ms later both lights are where they would be without the hit");
}

// Card 5740: rain cloud and kitchen slime use the same search as the lights (Gruntz.exe RainCloud::Strike 0x004b43e0,
// PathHazard::Update 0x004b4010, KitchenSlime::Update 0x004b2c90).
namespace {
// Cloud: stands at (7,6). Slime: walks around (4,3) to (8,6), clockwise, starting at (4,3).
enum class Foul { Cloud, Slime };
void add_foul(Mini& m, Foul kind, int slime_rate = 300) {
    WwdObject& o = kind == Foul::Cloud ? m.add("RainCloud", 7, 6) : m.add("KitchenSlime", 4, 3);
    if (kind == Foul::Cloud) return;
    o.speed_x = 8;
    o.speed_y = 6;
    o.speed = slime_rate;
}
// Runs until every grunt of the list has died, answers with the times (-1: alive).
std::vector<long long> deaths(Mini& m, const std::vector<int32_t>& ids, uint32_t max_ms) {
    std::vector<long long> at(ids.size(), -1);
    m.game.take_events();
    for (uint32_t t = 0; t <= max_ms; t += Game::kStepMs) {
        for (const GameEvent& e : m.game.take_events())
            for (size_t i = 0; i < ids.size(); ++i)
                if (e.kind == GameEventKind::Death && e.grunt_id == ids[i]) at[i] = t;
        m.run(Game::kStepMs);
    }
    return at;
}
}  // namespace

// Objects | Rain clouds, Kitchen slime: nobody invulnerable is hit.
GRUNTZ_TEST_DATA(feature_cloud_and_slime_spare_invulnerable) {
    for (const Foul foul : {Foul::Cloud, Foul::Slime}) {
        const std::string what = foul == Foul::Cloud ? "cloud" : "slime";
        Mini m(game_dir, 16, 12);
        m.grunt(2, 2);
        m.icon(3, 2, "GAME_INGAMEICONZ_POWERUPZ_INVULNERABILITY");
        add_foul(m, foul);
        m.start();
        const int32_t g = m.ready(2, 2);
        m.walk(g, 3, 2);
        check(m.info(g).powerup == "INVULNERABILITY", "invulnerable");
        m.game.place_grunt(g, TilePos{7, 6});
        long long at = 0;
        check(death_of(m, g, 9000, at).empty(), what + ": invulnerable grunt lives");
        const std::string kind = death_of(m, g, 25000, at);
        check(kind == (foul == Foul::Cloud ? "ELECTROCUTE" : "MELT"),
              what + ": and dies once it has worn off: " + kind);
    }
}

// Objects | Rain clouds: only the first grunt of the search counts, column by column. Two under the cloud die one after
// the other, and one that is spared (invulnerable, computer grunt) also covers the one behind it.
GRUNTZ_TEST_DATA(feature_cloud_hits_first_grunt_only) {
    Mini m(game_dir, 16, 12);
    m.grunt(2, 2);
    m.grunt(2, 4);
    add_foul(m, Foul::Cloud);
    m.start();
    const int32_t right = m.ready(2, 2), left = m.ready(2, 4);
    m.game.place_grunt(right, TilePos{8, 5});
    m.game.place_grunt(left, TilePos{7, 7});
    const std::vector<long long> at = deaths(m, {left, right}, 2000);
    check(at[0] >= 0 && at[1] == at[0] + 100, "left column first (" + num(at[0]) + ", " + num(at[1]) + " ms)");

    Mini n(game_dir, 16, 12);
    n.grunt(2, 2);
    n.grunt(7, 6, "", 1);
    add_foul(n, Foul::Cloud);
    n.start();
    const int32_t foe = n.game.grunt_at(TilePos{7, 6}), own = n.ready(2, 2);
    n.game.place_grunt(own, TilePos{8, 6});
    const std::vector<long long> covered = deaths(n, {foe, own}, 1000);
    check(foe != 0 && covered[0] < 0 && covered[1] < 0, "computer grunt in front: both live");
    n.game.place_grunt(own, TilePos{6, 6});
    const std::vector<long long> open = deaths(n, {foe, own}, 1000);
    check(open[0] < 0 && open[1] >= 0, "own grunt in front: only it dies");
}

// Objects | Kitchen slime: 14 pixels per axis like every search without an area of its own, and all teams, in single
// player too. At 100 ms per pixel the grunt four tiles ahead is reached after 114 pixels, long after its arrival.
GRUNTZ_TEST_DATA(feature_kitchen_slime_reach_and_teams) {
    for (const int team : {0, 1}) {
        Mini m(game_dir, 16, 12);
        m.grunt(2, 9);
        m.grunt(8, 3, "", team);
        add_foul(m, Foul::Slime, 3200);
        m.start();
        const int32_t g = m.game.grunt_at(TilePos{8, 3});
        long long at = 0;
        const std::string kind = death_of(m, g, 14000, at);
        check(g != 0 && kind == "MELT" && at >= 11350 && at <= 11460,
              "team " + num(team) + ": '" + kind + "' after " + num(at) + " ms");
    }
}

// Objects | UFOs, Rain clouds: the hit has its sound, UFOHAZARDLASER1 or 2 and CLOUDHAZARDKILL.
GRUNTZ_TEST_DATA(feature_ufo_and_cloud_hit_sound) {
    for (const bool ufo : {true, false}) {
        Mini m(game_dir, 16, 12);
        m.level.tile_directory = ufo ? "\\AREA8\\TILEZ" : "\\AREA7\\TILEZ";
        m.grunt(2, 2);
        if (ufo)
            add_light(m, Light::Ufo);
        else
            add_foul(m, Foul::Cloud);
        m.start();
        const int32_t g = m.ready(2, 2);
        m.game.take_events();
        m.game.place_grunt(g, ufo ? TilePos{9, 6} : TilePos{7, 6});
        int sounds = 0, died = 0;
        for (int t = 0; t < 9000 && !died; t += int(Game::kStepMs)) {
            m.run(Game::kStepMs);
            for (const GameEvent& e : m.game.take_events()) {
                died += e.kind == GameEventKind::Death && e.grunt_id == g;
                sounds += e.kind == GameEventKind::Sound && (ufo ? e.sound == "AREA8/SOUNDZ/UFOHAZARDLASER1.WAV" ||
                                                                       e.sound == "AREA8/SOUNDZ/UFOHAZARDLASER2.WAV"
                                                                 : e.sound == "AREA7/SOUNDZ/CLOUDHAZARDKILL.WAV");
            }
        }
        check(died == 1 && sounds == 1,
              std::string(ufo ? "UFO" : "cloud") + ": one sound with the hit (" + num(sounds) + ")");
    }
}

namespace {
// Runs for ms and lists every change between the two pictures of the cloud: time since the call, bright or dark.
std::vector<std::pair<long long, bool>> flashes(Mini& m, uint32_t ms) {
    std::vector<std::pair<long long, bool>> out;
    m.game.take_object_changes();
    for (uint32_t t = 0; t <= ms; t += Game::kStepMs) {
        m.run(Game::kStepMs);
        for (const ObjectChange& c : m.game.take_object_changes())
            if (c.kind == ObjectChange::Kind::Recolor && c.wwd_index < 0) out.emplace_back(t, c.color == "brighten");
    }
    return out;
}
}  // namespace

// Objects | Rain clouds: after a hit the cloud flashes for 2000 ms, 100 ms brightening, 100 ms darkening (card 5871,
// Gruntz.exe RainCloud::Kill 0x004b4630, FUN_004b4340).
GRUNTZ_TEST_DATA(feature_cloud_flash) {
    Mini m(game_dir, 16, 12);
    m.grunt(2, 2);
    add_foul(m, Foul::Cloud);
    m.start();
    const int32_t g = m.ready(2, 2);
    check(flashes(m, 3000).empty(), "no hit, no flash");
    m.game.place_grunt(g, TilePos{7, 6});
    const auto f = flashes(m, 4000);
    bool even = !f.empty() && f.front().second && !f.back().second;
    for (size_t i = 1; i < f.size(); ++i)
        even = even && f[i].second != f[i - 1].second && f[i].first - f[i - 1].first == 100;
    check(even && f.size() == 20,
          "bright and dark in turn every 100 ms, dark at the end: " + num(f.size()) + " changes");
    check(!f.empty() && f.back().first <= 2200, "over after 2000 ms");
}

// Objects | Rain clouds: a cloud that waits at a point stops flashing when it moves on (RainCloud::Strike 0x004b43e0).
GRUNTZ_TEST_DATA(feature_cloud_flash_ends_with_wait) {
    Mini m(game_dir, 18, 12);
    m.grunt(2, 2);
    WwdObject& c = m.add("RainCloud", 7, 8);
    c.move_rect.left = 12;
    c.move_rect.top = 8;
    c.speed = 300;
    c.damage = 1000;
    m.start();
    const int32_t g = m.ready(2, 2);
    // One leg: 1500 ms on the way, 1000 ms of waiting. 200 ms into the wait at (12,8) the grunt appears below.
    check(m.run_until(10000, [&] { return m.game.time_ms() % 5000 == 1700; }) >= 0, "cloud waits at the second point");
    m.game.place_grunt(g, TilePos{12, 8});
    const auto f = flashes(m, 3000);
    check(!f.empty() && f.front().second && !f.back().second && f.back().first <= 800,
          "flash over with the wait after " + num(f.empty() ? -1 : f.back().first) + " ms");
}

// Objects | Voice triggers (VoiceController): betritt ein eigener Grunt eine Kachel im Rechteck um den Auslöser,
// sagt er einmal VOICES/AREATRIGGER/<Gruppe><Variante> (smarts 811 CONFUSED, health 0 = A).
GRUNTZ_TEST_DATA(feature_voice_trigger) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    WwdObject& v = m.add("VoiceTrigger", 7, 4);
    v.move_rect.left = v.move_rect.top = v.move_rect.right = v.move_rect.bottom = 1;
    v.smarts = 811;
    v.health = 0;
    m.start();
    const int32_t g = m.ready(2, 4);
    auto count = [&] {
        int n = 0;
        for (const GameEvent& e : m.game.take_events())
            n += e.kind == GameEventKind::Voice && e.sound == "VOICES/AREATRIGGER/CONFUSEDA.WAV";
        return n;
    };
    m.game.take_events();
    m.walk(g, 5, 4);
    const int outside = count();
    m.walk(g, 6, 4);
    const int first = count();
    m.walk(g, 4, 4);
    m.walk(g, 6, 4);
    const int again = count();
    check(outside == 0 && first == 1 && again == 0,
          "außerhalb still, im Rechteck einmal CONFUSEDA, danach nie wieder (" + num(outside) + "/" + num(first) + "/" +
              num(again) + ")");
}

// Objects | Kitchen slime (SlimeController): läuft am Rand des Rechtecks Start/Ende entlang (speed ms je Kachel),
// wer bis 14 Pixel je Achse nah ist, schmilzt; ein Grunt im Inneren bleibt verschont.
GRUNTZ_TEST_DATA(feature_kitchen_slime) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 2);
    m.grunt(2, 8);
    WwdObject& s = m.add("KitchenSlime", 4, 3);
    s.speed_x = 8;
    s.speed_y = 6;
    s.speed = 300;
    m.start();
    const int32_t a = m.ready(2, 2), b = m.ready(2, 8);
    m.game.place_grunt(a, TilePos{8, 5});  // am Rand
    m.game.place_grunt(b, TilePos{6, 5});  // innen
    long long at = 0;
    const std::string kind = death_of(m, a, 8000, at);
    check(kind == "MELT", "am Rand: geschmolzen (" + kind + ", " + num(at) + " ms)");
    m.run(6000);
    GruntInfo inner;
    check(m.game.grunt(b, inner) && inner.alive, "innen: lebt nach einer Runde");
}

namespace {
bool valid_dir_suffix(const std::string& image_set) {
    const size_t us = image_set.rfind('_');
    const std::string d = us == std::string::npos ? std::string() : image_set.substr(us + 1);
    return d == "NORTH" || d == "SOUTH" || d == "EAST" || d == "WEST";
}
}  // namespace

// Objects | Rolling balls (RollingBallController): rollt in der Richtung aus dem Bildverweis, speed ms je Kachel, und
// zerquetscht einen Grunt bis 14 Pixel je Achse. In allen Leveln tragen die Kugeln eine Richtung im Bildverweis.
GRUNTZ_TEST_DATA(feature_rolling_ball) {
    size_t balls = 0, bad = 0;
    const GameData data(game_dir);
    for (const RezEntry& e : data.rez().entries()) {
        if (e.name.size() < 4 || e.name.compare(e.name.size() - 4, 4, ".WWD") != 0) continue;
        const WwdLevel lv = WwdLevel::decode(data.load(e.path));
        for (const WwdObject& o : lv.main_plane().objects)
            if (o.logic == "RollingBall") ++balls, bad += !valid_dir_suffix(o.image_set);
    }
    check(balls > 0 && bad == 0, "Kugeln mit Richtung im Bildverweis: " + num(balls) + ", ohne " + num(bad));
    Mini m(game_dir, 16, 10);
    m.grunt(12, 6);  // steht beim Laden auf der Bahn, die Kugel braucht 9 Kacheln zu 300 ms
    WwdObject& b = m.add("RollingBall", 3, 6);
    b.image_set = "LEVEL_ROLLINGBALL_EAST";
    b.speed = 300;
    m.start();
    const int32_t g = m.game.grunt_at(TilePos{12, 6});
    long long at = 0;
    const std::string kind = death_of(m, g, 6000, at);
    check(kind == "SQUASH" && at >= 2500 && at <= 2800,
          "Kugel rollt nach Osten und zerquetscht (" + kind + ", " + num(at) + " ms)");
}

// Card 3554: points > 0 is the ball's lifetime since loading (Gruntz.exe FUN_004b0130), not a start delay: it rolls at
// once and blows up between two tiles. A grunt further down the track survives.
GRUNTZ_TEST_DATA(feature_rolling_ball_lifetime) {
    Mini m(game_dir, 16, 10);
    m.grunt(12, 6);
    WwdObject& b = m.add("RollingBall", 3, 6);
    b.image_set = "LEVEL_ROLLINGBALL_EAST";
    b.speed = 300;
    b.points = 1050;  // three and a half tiles
    m.start();
    const int32_t g = m.game.grunt_at(TilePos{12, 6});
    m.run(1000);
    const auto rolling = m.game.rolling_balls();
    check(rolling.size() == 1 && rolling[0].tile == (TilePos{6, 6}),
          "rolls from the start (" + (rolling.empty() ? "gone" : num(rolling[0].tile.x)) + ")");
    m.game.take_events();
    m.run(100);
    int32_t x = 0;
    for (const GameEvent& e : m.game.take_events())
        if (e.sound.find("ROLLINGBALLEXPLOSION") != std::string::npos) x = e.x;
    check(m.game.rolling_balls().empty() && std::abs(x - (tile_center(6) + 16)) <= 1,
          "blows up after 1050 ms between two tiles (x " + num(x) + ")");
    m.run(4000);
    check(m.info(g).alive, "the grunt down the track survives");
    // The clock already runs on the loading screen.
    Mini late(game_dir, 16, 10);
    late.grunt(12, 6);
    WwdObject& c = late.add("RollingBall", 3, 6);
    c.image_set = "LEVEL_ROLLINGBALL_EAST";
    c.points = 1050;
    late.start(800);
    late.run(200);
    const bool before = !late.game.rolling_balls().empty();
    late.run(100);
    check(before && late.game.rolling_balls().empty(), "800 ms of loading screen count towards it");
}

// Objects | Object droppers (ObjectDropperController, PoopController): der Flieger zieht über die Karte; kommt er
// einem eigenen Grunt auf 50 Pixel nahe, fällt 2000 ms später etwas auf dessen Stelle und zerquetscht ihn.
GRUNTZ_TEST_DATA(feature_object_dropper) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 2);
    WwdObject& d = m.add("ObjectDropper", 1, 6);
    d.image_set = "LEVEL_OBJECTDROPPER_EAST";
    d.speed = 200;
    m.start();
    const int32_t g = m.ready(2, 2);
    m.game.place_grunt(g, TilePos{9, 6});
    long long at = 0;
    const std::string kind = death_of(m, g, 10000, at);
    check(kind == "SQUASH", "Fracht trifft (" + kind + ", " + num(at) + " ms)");
}

// Flow | Secret levels: ein eigener Grunt mit dem Spielzeug des SecretLevelTrigger (Gebiet 1: Jo-Jo) auf dessen Kachel
// führt in AREA1/WORLDZ/LEVEL101.WWD; ohne das Spielzeug passiert nichts.
GRUNTZ_TEST_DATA(flow_secret_level) {
    const GameData data(game_dir);
    // Level 1: Auslöser auf der Pfeilreihe (13,2); der Grunt wird gleich weitergeschoben, deshalb je Fall ein frischer
    // Lauf, in dem er einmal direkt auf die Kachel gesetzt wird.
    auto run = [&](bool yoyo) {
        Session s(data, 640, 480, nullptr);
        s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
        const SessionInput idle;
        for (int t = 0; t < 4000; t += 20) s.update(20, idle);
        Game& g = s.level()->game();
        int32_t id = 0;
        for (const GruntInfo& i : g.grunts())
            if (i.team == 0 && !id) id = i.id;
        TilePos trig{-1, -1};
        for (const WwdObject& o : s.level()->level().main_plane().objects)
            if (o.logic == "SecretLevelTrigger") trig = tile_at(o.x, o.y);
        const bool placed = trig.x >= 0 && (!yoyo || g.give_toy(id, "YOYO")) && g.place_grunt(id, trig, kArrive);
        for (int t = 0; t < 400 && s.level() && s.level()->path() == "AREA1/WORLDZ/LEVEL1.WWD"; t += 20)
            s.update(20, idle);
        return placed ? (s.level() ? s.level()->path() : std::string("kein Level")) : std::string("nicht gesetzt");
    };
    const std::string without = run(false), with = run(true);
    check(without == "AREA1/WORLDZ/LEVEL1.WWD", "ohne Jo-Jo auf dem Auslöser: bleibt in Level 1 (" + without + ")");
    check(with == "AREA1/WORLDZ/LEVEL101.WWD", "mit Jo-Jo: Geheimlevel LEVEL101 geladen (" + with + ")");
}

// Objects | Spotlights: LEVEL17 beim Start wie in den Aufnahmen des Originals (Karte 3530): beide Lichter links ihrer
// Mitte, (48,144) und (208,464).
GRUNTZ_TEST_DATA(feature_spotlight_start_level17) {
    const GameData data(game_dir);
    const WwdLevel level = WwdLevel::decode(data.load("AREA5/WORLDZ/LEVEL17.WWD"));
    Game game;
    game.load(data, level);
    std::string at;
    for (const ObjectChange& c : game.take_object_changes())
        if (c.kind == ObjectChange::Kind::Added && c.image_set == "AREA5/IMAGEZ/SPOTLIGHT")
            at += std::to_string(c.x) + "," + std::to_string(c.y) + " ";
    check(at == "48,144 208,464 ", "LEVEL17: Lichter beim Start, " + at);
}

// Karte 3610: wer über einen Pfeil auf einen Grunt geschoben wird, zerquetscht ihn, wie Gruntz.exe (FUN_0044c040: der
// erzwungene Schritt trifft die belegte Kachel mit Todesart 2).
GRUNTZ_TEST_DATA(feature_arrow_push_squashes) {
    Mini m(game_dir);
    m.set(6, 4, "ARROW_L");
    m.grunt(5, 4);
    m.grunt(7, 4);
    m.start();
    const int32_t under = m.ready(5, 4), pushed = m.ready(7, 4);
    m.order(pushed, 6, 4);
    const long long dead = m.run_until(10000, [&] { return !m.info(under).alive; });
    check(dead >= 0 && m.info(pushed).alive && m.game.grunt_at(TilePos{5, 4}) == pushed,
          "der Geschobene steht auf der Kachel, der andere ist zerquetscht (" + num(dead) + " ms)");
}

// Karte 3974: ist die Zielkachel des erzwungenen Schritts selbst ein Pfeil, teilen sich beide die Kachel
// (Gruntz.exe FUN_0044c040, Merkmal 0x80). Der Pfeil am Kartenrand schiebt nicht, dort bleibt der erste stehen.
GRUNTZ_TEST_DATA(feature_arrow_onto_arrow_shares) {
    Mini m(game_dir);
    m.set(0, 4, "ARROW_L");
    m.set(1, 4, "ARROW_L");
    m.grunt(0, 4);
    m.grunt(2, 4);
    m.start();
    const int32_t under = m.ready(0, 4), pushed = m.ready(2, 4);
    m.order(pushed, 1, 4);
    m.run(5000);
    check(m.info(under).alive && m.info(pushed).alive && m.info(pushed).tile == (TilePos{0, 4}) &&
              m.info(under).tile == (TilePos{0, 4}),
          "beide leben auf der Pfeilkachel");
}

// Karte 3907: die Kugel trifft je Achse bis 14 Pixel (Gruntz.exe FUN_00475b30), nicht im Kreis. Der Grunt schneidet
// die Bahn schräg so, dass nur das Quadrat ihn erreicht.
GRUNTZ_TEST_DATA(feature_rolling_ball_square_hit) {
    Mini m(game_dir, 30, 10);
    m.grunt(20, 8);
    WwdObject& b = m.add("RollingBall", 3, 6);
    b.image_set = "LEVEL_ROLLINGBALL_EAST";
    b.speed = 600;
    m.start();
    const int32_t g = m.ready(20, 8);
    m.run(1100);
    m.order(g, 18, 4);
    long long at = 0;
    check(death_of(m, g, 6000, at) == "SQUASH", "schräg an der Bahnkante zerquetscht");
}
