// Paket anim (Meilenstein 3): Bildwahl nach Zeit, Grunt-Animationen in allen Richtungen, Teamfarben, animierte
// Levelobjekte, Vorschau-Grunts. Gegen die echten Spieldaten (Gruntz 1.01).
#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "anim/frame_timing.h"
#include "anim/grunt_anim.h"
#include "anim/object_anim.h"
#include "anim/team_color.h"
#include "assets/animation.h"
#include "assets/rez_archive.h"
#include "assets/world.h"
#include "check.h"
#include "gfx/surface.h"
#include "scene/grunt_view.h"
#include "scene/level_view.h"
#include "scene/sprite_cache.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

std::string n(size_t v) {
    return std::to_string(v);
}

bool has_suffix(const std::string& s, const char* suffix) {
    const std::string x(suffix);
    return s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0;
}

const Facing kAllFacings[] = {Facing::North, Facing::NorthEast, Facing::East, Facing::SouthEast,
                              Facing::South, Facing::SouthWest, Facing::West, Facing::NorthWest};

WwdLevel load_level(const GameData& data, const std::string& path) {
    return WwdLevel::decode(data.load(path));
}

}  // namespace

GRUNTZ_TEST(anim_frame_timing_rules) {
    // Drei Bilder zu 100, 0 (übersprungen) und 200 ms, dann ein unsichtbares Endbild (wie SHOVELGRUNT/ITEM.ANI).
    const std::vector<FrameTiming> f = {{100, true}, {0, true}, {200, true}, {0, false}};
    check(frame_at_time(f, 0, PlayMode::Loop) == 0, "Zeit 0 -> Bild 0");
    check(frame_at_time(f, 99, PlayMode::Loop) == 0, "Zeit 99 -> Bild 0");
    check(frame_at_time(f, 100, PlayMode::Loop) == 2, "Zeit 100 -> Bild 2 (Bild 1 hat Dauer 0)");
    check(frame_at_time(f, 299, PlayMode::Loop) == 2, "Zeit 299 -> Bild 2");
    check(frame_at_time(f, 300, PlayMode::Loop) == 0, "Schleife: Zeit 300 -> wieder Bild 0");
    check(frame_at_time(f, 350, PlayMode::Once) == 2, "einmalig nach dem Ende: letztes Bild vor der Endmarke");
    // Wie EXITZ/DRAIN.ANI: endet mit 1000 ms Bild 0, danach bleibt der Grunt unsichtbar.
    const std::vector<FrameTiming> drain = {{100, true}, {1000, false}};
    check(frame_at_time(drain, 5000, PlayMode::Once) == 1,
          "einmalig: letztes Bild mit Dauer zählt, auch wenn unsichtbar");
    check(frame_at_time(f, -50, PlayMode::Loop) == 0, "negative Zeit zählt als 0");
    check(frame_at_time({}, 10, PlayMode::Loop) == -1, "leere Abfolge -> -1");
}

GRUNTZ_TEST_DATA(anim_frame_timing_real_ani) {
    const GameData data(game_dir);
    // NORMALGRUNT/IDLE1.ANI (belegt): Bilder 6, 7, 8, 7 zu je 200 ms.
    const Animation a = Animation::decode(data.load("GRUNTZ/ANIZ/NORMALGRUNT/IDLE1.ANI"));
    const std::vector<FrameTiming> t = frame_timings(a);
    check(a.frames.size() == 4 && total_duration_ms(t) == 800, "IDLE1: 4 Bilder, 800 ms");
    auto image_at = [&](int32_t ms, PlayMode m) { return int(a.frames[size_t(frame_at_time(t, ms, m))].image); };
    check(image_at(0, PlayMode::Loop) == 6 && image_at(199, PlayMode::Loop) == 6, "IDLE1: 0..199 ms Bild 6");
    check(
        image_at(200, PlayMode::Loop) == 7 && image_at(400, PlayMode::Loop) == 8 && image_at(600, PlayMode::Loop) == 7,
        "IDLE1: 200 ms Bild 7, 400 ms Bild 8, 600 ms Bild 7");
    check(image_at(800, PlayMode::Loop) == 6 && image_at(1000, PlayMode::Loop) == 7, "IDLE1: Schleife nach 800 ms");

    SpriteCache sprites(data);
    const SpriteClip* clip = sprites.clip("GRUNTZ/IMAGEZ/NORMALGRUNT/SOUTH/IDLE", "GRUNTZ/ANIZ/NORMALGRUNT/IDLE1.ANI");
    check(clip && clip->complete() && clip->sprites.size() == 4, "IDLE1 Süd: Bildfolge vollständig");
    if (clip) {
        check(clip->at(0, PlayMode::Loop) == sprites.image("GRUNTZ/IMAGEZ/NORMALGRUNT/SOUTH/IDLE/FRAME006.PID"),
              "Bildnummer 6 -> FRAME006.PID im Richtungsordner");
        check(clip->at(450, PlayMode::Loop) == sprites.image("GRUNTZ/IMAGEZ/NORMALGRUNT/SOUTH/IDLE/FRAME008.PID"),
              "450 ms -> FRAME008.PID");
    }
    // Bildersatz ohne ANI: alle Bilder des Ordners je 100 ms (AREA1/IMAGEZ/WATER1 hat 8).
    const SpriteClip* water = sprites.clip("AREA1/IMAGEZ/WATER1", "");
    check(water && water->sprites.size() == 8 && total_duration_ms(water->timing) == 800,
          "WATER1-Ordner: 8 Bilder zu 100 ms");
    if (water)
        check(water->at(0, PlayMode::Loop) != water->at(100, PlayMode::Loop), "Wasser: Bild wechselt nach 100 ms");
    check(sprites.clip("GRUNTZ/IMAGEZ/NORMALGRUNT/SOUTH/IDLE", "GRUNTZ/ANIZ/GIBTSNICHT.ANI") == nullptr,
          "fehlende ANI -> nullptr");
}

GRUNTZ_TEST_DATA(anim_grunt_animations_all_directions) {
    const GameData data(game_dir);
    // Alle Werkzeug-Grunts mit IDLE1.ANI; je ANI alle Bildnummern als FRAMEnnn im Ordner <RICHTUNG>/<GRUPPE>.
    struct Group {
        const char* ani;
        const char* group;
    };
    const Group groups[] = {{"IDLE1", "IDLE"},     {"WALK", "WALK"},          {"ATTACK1", "ATTACK"},
                            {"ATTACK2", "ATTACK"}, {"ATTACK-IDLE", "ATTACK"}, {"STRUCK1", "STRUCK"},
                            {"STRUCK2", "STRUCK"}};
    size_t tools = 0, checked = 0, bad = 0, death_bad = 0;
    std::string bad_list;
    for (const RezEntry& e : data.rez().entries()) {
        if (e.name != "IDLE1.ANI" || e.path.compare(0, 12, "GRUNTZ/ANIZ/") != 0) continue;
        const std::string folder = e.path.substr(12, e.path.size() - 12 - 10);  // "NORMALGRUNT"
        if (folder.size() < 6 || folder.compare(folder.size() - 5, 5, "GRUNT") != 0) continue;
        ++tools;
        for (const Group& g : groups) {
            const RezEntry* a = data.find("GRUNTZ/ANIZ/" + folder + "/" + g.ani + ".ANI");
            if (!a) continue;
            const Animation anim = Animation::decode(data.data(*a));
            for (Facing f : kAllFacings) {
                ++checked;
                for (const AnimationFrame& fr : anim.frames) {
                    if (fr.image == 0) continue;
                    char name[32];
                    std::snprintf(name, sizeof(name), "/FRAME%03d.PID", int(fr.image));
                    const std::string p = "GRUNTZ/IMAGEZ/" + folder + "/" + facing_name(f) + "/" + g.group + name;
                    if (!data.find(p)) {
                        ++bad;
                        if (bad_list.size() < 300) bad_list += " " + p;
                        break;
                    }
                }
            }
        }
        const RezEntry* death = data.find("GRUNTZ/ANIZ/" + folder + "/DEATH.ANI");
        if (death) {
            for (const AnimationFrame& fr : Animation::decode(data.data(*death)).frames) {
                char name[32];
                std::snprintf(name, sizeof(name), "/FRAME%03d.PID", int(fr.image));
                if (fr.image != 0 && !data.find("GRUNTZ/IMAGEZ/" + folder + "/DEATH" + name)) ++death_bad;
            }
        }
    }
    std::printf("     %zu Werkzeug-Grunts, %zu ANI-Richtungs-Paare geprüft%s\n", tools, checked, bad_list.c_str());
    check(tools == 26, "26 Werkzeug-Grunts mit IDLE1.ANI (" + n(tools) + ")");
    check(checked > 1400 && bad == 0,
          "IDLE1, WALK, ATTACK1/2, ATTACK-IDLE, STRUCK1/2 finden alle Bilder in allen 8 Richtungen (" + n(bad) +
              " Fehler)");
    check(death_bad == 0, "DEATH.ANI aller Werkzeuge findet seine Bilder in <WERKZEUG>GRUNT/DEATH");
}

GRUNTZ_TEST_DATA(anim_grunt_renderer_resolves_poses) {
    const GameData data(game_dir);
    SpriteCache sprites(data);
    GruntRenderer r(sprites);
    GruntPose p;
    size_t ok = 0;
    for (Facing f : kAllFacings) {
        p.facing = f;
        p.action = GruntAction::Idle;
        p.variant = 1;
        const GruntRenderer::Resolved& idle = r.resolve(p);
        p.action = GruntAction::Walk;
        const GruntRenderer::Resolved& walk = r.resolve(p);
        if (idle.clip && !idle.fallback && has_suffix(idle.ani, "NORMALGRUNT/IDLE1.ANI") && walk.clip && !walk.fallback)
            ++ok;
    }
    check(ok == 8, "NORMAL: Leerlauf und Laufen in allen 8 Richtungen ohne Rückfall");

    // IDLE3 gibt es in Schrägrichtungen nicht (belegt): Rückfall auf IDLE1.
    p.action = GruntAction::Idle;
    p.variant = 3;
    p.facing = Facing::SouthEast;
    const GruntRenderer::Resolved& diag = r.resolve(p);
    check(diag.clip && diag.fallback && has_suffix(diag.ani, "IDLE1.ANI"),
          "IDLE3 Südost -> Rückfall IDLE1 (" + diag.ani + ")");
    p.facing = Facing::South;
    const GruntRenderer::Resolved& south = r.resolve(p);
    check(south.clip && !south.fallback && has_suffix(south.ani, "IDLE3.ANI"), "IDLE3 Süd ohne Rückfall");

    struct Case {
        GruntAction action;
        const char* tool;
        const char* death;
        const char* entrance;
        const char* expect;
    };
    const Case cases[] = {
        {GruntAction::Death, "SHOVEL", "", "", "SHOVELGRUNT/DEATH.ANI"},
        {GruntAction::Death, "NORMAL", "SINK", "", "DEATHZ/SINK.ANI"},
        {GruntAction::Death, "NORMAL", "SHATTER", "", "DEATHZ/SHATTER.ANI"},
        {GruntAction::Death, "NORMAL", "QUICKFALL", "", "DEATHZ/QUICKFALL.ANI"},
        {GruntAction::Entrance, "NORMAL", "", "DROP", "ENTRANCEZ/DROP.ANI"},
        {GruntAction::Entrance, "NORMAL", "", "", "ENTRANCEZ/ONE.ANI"},
        {GruntAction::Exit, "NORMAL", "", "", "EXITZ/ONE.ANI"},
        {GruntAction::UseItem, "SHOVEL", "", "", "SHOVELGRUNT/ITEM.ANI"},
        {GruntAction::Item, "GAUNTLETZ", "", "", "PICKUPS/GAUNTLETZ.ANI"},
        {GruntAction::Attack, "CLUB", "", "", "CLUBGRUNT/ATTACK1.ANI"},
        {GruntAction::Struck, "CLUB", "", "", "CLUBGRUNT/STRUCK1.ANI"},
        {GruntAction::Walk, "BABYWALKER", "", "", "BABYWALKERGRUNT/WALK.ANI"},
        {GruntAction::Idle, "BEACHBALL", "", "", "BEACHBALLGRUNT/TOY1.ANI"},
        {GruntAction::Idle, "WARPSTONEZ2", "", "", "WARPSTONEGRUNT/IDLE1.ANI"},
    };
    for (const Case& c : cases) {
        GruntPose q;
        q.action = c.action;
        q.tool = c.tool;
        q.death_kind = c.death;
        q.entrance_kind = c.entrance;
        q.facing = Facing::SouthWest;
        const GruntRenderer::Resolved& res = r.resolve(q);
        check(res.clip && has_suffix(res.ani, c.expect),
              std::string(c.tool) + " Aktion " + n(size_t(c.action)) + " -> " + c.expect + " (" + res.ani + ")");
    }
    // Einmalige Animation hält das letzte Bild.
    GruntPose dead;
    dead.action = GruntAction::Death;
    dead.action_time_ms = 100000;
    check(r.sprite(dead) != nullptr, "Tod nach 100 s: letztes Bild bleibt sichtbar");
    check(sprites.failures() == 0, "keine unlesbaren Bilder");
}

GRUNTZ_TEST_DATA(anim_team_colors) {
    const GameData data(game_dir);
    SpriteCache sprites(data);
    const std::string pid = "GRUNTZ/IMAGEZ/NORMALGRUNT/SOUTH/IDLE/FRAME001.PID";
    const Sprite* base = sprites.image(pid);
    const Sprite* orange = sprites.image(pid, "ORANGE");
    const Sprite* red = sprites.image(pid, "RED");
    check(base && orange && red, "Grunt-Bild in Grundfarbe, ORANGE und RED geladen");
    if (!base || !orange || !red) return;
    check(sprites.image(pid, "ORANGE") == orange, "Farbbild wird je Farbe zwischengespeichert");
    size_t changed = 0, opaque = 0, red_diff = 0;
    for (size_t i = 0; i < base->pixels.size(); ++i) {
        if (!base->opaque[i]) continue;
        ++opaque;
        if (base->pixels[i] != orange->pixels[i]) ++changed;
        if (orange->pixels[i] != red->pixels[i]) ++red_diff;
    }
    std::printf("     NORMALGRUNT Süd: %zu von %zu sichtbaren Pixeln umgefärbt\n", changed, opaque);
    check(changed > 0 && changed < opaque, "ORANGE ändert einen Teil der Pixel, nicht alle");
    check(red_diff > 0, "RED unterscheidet sich von ORANGE");
    check(base->opaque == orange->opaque, "Deckmaske bleibt gleich");

    // Palettentausch direkt: GREENTOOL gegen ORANGETOOL an 46 Indizes (belegt).
    const TeamColorMap map(data, "ORANGE");
    Palette green = Palette::decode(data.load("GRUNTZ/PALETTEZ/GREENTOOL.PAL"));
    const Palette orange_pal = Palette::decode(data.load("GRUNTZ/PALETTEZ/ORANGETOOL.PAL"));
    const int swapped = map.apply(green);
    bool same = true;
    for (size_t i = 0; i < 256; ++i) same = same && green.colors[i] == orange_pal.colors[i];
    check(swapped == 46 && same, "GREENTOOL wird zu ORANGETOOL (" + std::to_string(swapped) + " Einträge)");
    Palette toy = Palette::decode(data.load("GRUNTZ/PALETTEZ/GREENTOY.PAL"));
    const Palette orange_toy = Palette::decode(data.load("GRUNTZ/PALETTEZ/ORANGETOY.PAL"));
    map.apply(toy);
    same = true;
    for (size_t i = 0; i < 256; ++i) same = same && toy.colors[i] == orange_toy.colors[i];
    check(same, "GREENTOY wird zu ORANGETOY");
    check(sprites.image(pid, "GIBTSNICHT") != nullptr, "unbekannte Farbe: Bild in Grundfarbe statt Abbruch");
}

GRUNTZ_TEST_DATA(anim_level_objects_all_levels) {
    const GameData data(game_dir);
    SpriteCache sprites(data);
    size_t candy = 0, candy_ani = 0, candy_missing = 0, animated = 0, fallbacks = 0, levels = 0;
    std::map<std::string, size_t> missing;
    std::vector<std::string> paths;
    for (const RezEntry& e : data.rez().entries())
        if (has_suffix(e.name, ".WWD")) paths.push_back(e.path);
    for (const std::string& path : paths) {
        const WwdLevel w = load_level(data, path);
        ++levels;
        for (const WwdObject& o : w.main_plane().objects) {
            if (o.logic != "EyeCandyAni" && o.logic != "BehindCandyAni") {
                for (const ObjectVisual& v : describe_object(w, o)) {
                    if (!v.animated) continue;
                    const SpriteClip* c = sprites.clip(v.images, v.ani, v.color);
                    if (!c || !c->first()) ++missing[o.logic + ": " + v.ani + " @ " + v.images];
                }
                continue;
            }
            ++candy;
            for (const ObjectVisual& v : describe_object(w, o)) {
                if (!v.ani.empty()) ++candy_ani;
                const SpriteClip* c = sprites.clip(v.images, v.ani, v.color);
                if (!c || !c->complete()) {
                    ++candy_missing;
                    ++missing[v.ani + " @ " + v.images];
                }
            }
        }
        const LevelView view(sprites, w);
        animated += view.animated_objects();
        fallbacks += view.animation_fallbacks();
    }
    std::string list;
    for (const auto& kv : missing) list += " " + kv.first + "(" + n(kv.second) + ")";
    std::printf(
        "     %zu Level, %zu EyeCandyAni/BehindCandyAni (%zu mit ANI), %zu animierte Objekte, %zu als Standbild%s\n",
        levels, candy, candy_ani, animated, fallbacks, list.c_str());
    check(candy == 3411 && candy_ani == 2945, "3.411 Candy-Animationen, 2.945 mit ANI-Verweis im 4. Feld");
    check(candy_missing == 0, "jede Candy-Animation findet ANI und alle Bilder (" + n(candy_missing) + " fehlen)");
    check(animated > 3411, "LevelView animiert mehr als die Candy-Objekte (" + n(animated) + ")");
    check(sprites.failures() == 0, "kein Bild und keine ANI unlesbar");
}

GRUNTZ_TEST_DATA(anim_level1_preview_and_motion) {
    const GameData data(game_dir);
    const WwdLevel w = load_level(data, "AREA1/WORLDZ/LEVEL1.WWD");
    const std::vector<GruntPose> grunts = starting_grunt_poses(w);
    check(grunts.size() == 3, "LEVEL1: 3 GruntStartingPoints");
    // Werte aus dem Level (points, powerup, smarts): (0, 0, 0), (0, 4, 0), (4 = Defender, 7, 1).
    std::map<std::string, size_t> kinds;
    bool centered = true;
    for (const GruntPose& g : grunts) {
        ++kinds[g.tool + "/" + g.color];
        centered = centered && g.x % 32 == 16 && g.y % 32 == 16;
    }
    check(kinds["NORMAL/ORANGE"] == 1 && kinds["CLUB/ORANGE"] == 1 && kinds["GOOBER/PURPLE"] == 1,
          "Startgrunts: NORMAL und CLUB in ORANGE, GOOBER in PURPLE (KI Defender)");
    check(centered, "Startgrunts stehen auf Kachelmitten");
    SpriteCache sprites(data);
    LevelView view(sprites, w);
    check(view.animated_objects() >= 16,
          "LEVEL1: mindestens 16 animierte Objekte (Wasser, Fort, Pickups): " + n(view.animated_objects()));
    check(view.animation_fallbacks() == 0, "LEVEL1: keine Animation fällt auf ein Standbild zurück");

    // Gleiche Kamera, andere Zeit: das Bild muss sich ändern (Wasser, Grunts).
    std::vector<GruntPose> shown = grunts;
    Surface a(640, 480), b(640, 480);
    const int cam_x = grunts.empty() ? 0 : (std::max)(0, grunts[0].x - 320);
    const int cam_y = grunts.empty() ? 0 : (std::max)(0, grunts[0].y - 240);
    a.clear(0);
    b.clear(0);
    view.draw(a, cam_x, cam_y, 0, shown);
    for (GruntPose& g : shown) g.action_time_ms = 300;
    view.draw(b, cam_x, cam_y, 300, shown);
    size_t diff = 0;
    for (size_t i = 0; i < size_t(640 * 480); ++i)
        if (a.pixels()[i] != b.pixels()[i]) ++diff;
    check(diff > 100, "LEVEL1 bei 0 ms und 300 ms unterscheiden sich in " + n(diff) + " Pixeln");
    check(view.grunts().fallbacks() == 0, "Vorschau-Grunts ohne Rückfall");
}

// Karte 3385: Ein Grunt mit Warpstone auf der linken mittleren Fortkachel steht vor dem Fortbild (Baum, Reifen), nicht
// darunter. Maß: geänderte Pixel um den Grunt gegenüber dem Bild ohne Grunt, verglichen mit demselben Grunt eine Kachel
// unterhalb des Forts (dort liegt er sicher obenauf).
GRUNTZ_TEST_DATA(anim_fort_grunt_in_front) {
    const GameData data(game_dir);
    const WwdLevel w = load_level(data, "AREA1/WORLDZ/LEVEL1.WWD");
    int fx = -1, fy = -1;
    for (const WwdObject& o : w.main_plane().objects)
        if (o.logic == "ExitTrigger") fx = o.x, fy = o.y;
    check(fx >= 0, "LEVEL1 hat ein Fort");
    if (fx < 0) return;
    SpriteCache sprites(data);
    LevelView view(sprites, w);
    const int cam_x = fx - 320, cam_y = fy - 240;
    auto changed = [&](int gx, int gy) {
        GruntPose g;
        g.x = gx;
        g.y = gy;
        g.tool = "WARPSTONE";
        Surface a(640, 480), b(640, 480);
        view.draw(a, cam_x, cam_y, 0);
        view.draw(b, cam_x, cam_y, 0, {g});
        size_t d = 0;
        for (int y = gy - cam_y - 24; y < gy - cam_y + 16; ++y)
            for (int x = gx - cam_x - 16; x < gx - cam_x + 16; ++x)
                d += a.pixels()[size_t(y * 640 + x)] != b.pixels()[size_t(y * 640 + x)];
        return d;
    };
    const size_t in_fort = changed(fx - 32, fy), below = changed(fx, fy + 96);
    check(below > 200 && in_fort * 10 >= below * 8,
          "Grunt in der mittleren Fortreihe sichtbar: " + n(in_fort) + " Pixel, unter dem Fort " + n(below));
}

// Display | Light images (Karte 3266): Wurmloch, Scheinwerfer, Regenwolke und die UFO-Scheinwerfer sind Lichtbilder
// ohne Palette, gezeichnet in der Farbe aus Dizgruntled (WormholeView, SpotLightView, RainCloudView, UFOView) mit
// Deckkraft aus dem Farbindex; das UFO selbst ist zu 50 % deckend. Geprüft in allen Leveln: jedes Bild löst auf und
// trägt eine Deckkraft je Pixel, die Wurmlochfarbe folgt smarts.
GRUNTZ_TEST_DATA(anim_light_objects_all_levels) {
    const GameData data(game_dir);
    SpriteCache sprites(data);
    std::map<std::string, size_t> found;
    size_t bad = 0;
    std::string bad_list;
    for (const RezEntry& e : data.rez().entries()) {
        if (!has_suffix(e.name, ".WWD")) continue;
        const WwdLevel w = load_level(data, e.path);
        for (const WwdObject& o : w.main_plane().objects) {
            if (o.logic != "Teleporter" && o.logic != "SpotLight" && o.logic != "RainCloud" && o.logic != "UFO")
                continue;
            for (const ObjectVisual& v : describe_object(w, o)) {
                const Sprite* s = v.animated ? nullptr : sprites.frame(v.images, v.still_frame, v.color);
                if (v.animated)
                    if (const SpriteClip* c = sprites.clip(v.images, v.ani, v.color)) s = c->first();
                const bool wormhole_color =
                    o.logic != "Teleporter" || v.color == (o.smarts == 1 ? "#0088FF" : "#00FF00");
                if (!s || s->alpha.empty() || !wormhole_color) {
                    if (++bad <= 3) bad_list += " " + e.path + ":" + o.logic;
                } else {
                    ++found[o.logic];
                }
            }
        }
    }
    std::printf("     Wurmlöcher %zu, Scheinwerfer %zu, Regenwolken %zu, UFO-Bilder %zu\n", found["Teleporter"],
                found["SpotLight"], found["RainCloud"], found["UFO"]);
    check(found["Teleporter"] > 0 && found["SpotLight"] > 0 && found["RainCloud"] > 0 && found["UFO"] > 0,
          "alle vier Arten kommen in den Leveln vor");
    check(bad == 0, "Lichtbilder lösen auf, mit Deckkraft je Pixel (" + n(bad) + " falsch:" + bad_list + ")");
}

// Card 3554: glitter over pickups as in Gruntz.exe: powerups red, curses green, the WARP letters none. The UFO is half
// transparent.
GRUNTZ_TEST_DATA(anim_pickup_glitter_like_original) {
    const GameData data(game_dir);
    size_t letters = 0, glittering = 0, powerups = 0, red = 0, ufos = 0, half = 0;
    for (const RezEntry& e : data.rez().entries()) {
        if (!has_suffix(e.name, ".WWD")) continue;
        const WwdLevel w = load_level(data, e.path);
        for (const WwdObject& o : w.main_plane().objects) {
            const std::vector<ObjectVisual> v = describe_object(w, o);
            if (o.logic == "UFO") {
                ++ufos;
                half += !v.empty() && v.front().color == "@50";
            }
            if (o.logic != "InGameIcon") continue;
            if (o.image_set.find("INGAMEICONZ_SECRET") != std::string::npos) {
                ++letters;
                glittering += v.size() != 1;
            } else if (o.image_set.find("POWERUPZ_DEATHTOUCH") != std::string::npos) {
                ++powerups;
                red += v.size() == 2 && v[1].images == "GAME/IMAGEZ/GLITTERRED";
            }
        }
    }
    check(letters > 0 && glittering == 0, "WARP letters without glitter (" + n(glittering) + " of " + n(letters) + ")");
    check(powerups > 0 && red == powerups, "Death Touch glitters red (" + n(red) + " of " + n(powerups) + ")");
    check(ufos > 0 && half == ufos, "UFOs half transparent (" + n(half) + " of " + n(ufos) + ")");
}

// Druckplatten mit Gegenstand zeigen dessen Symbol (Level 2: oben Schaufel = 13, unten Warpstein = 20).
GRUNTZ_TEST_DATA(anim_plate_item_icons) {
    const GameData data(game_dir);
    const WwdLevel w = WwdLevel::decode(data.load("AREA1/WORLDZ/LEVEL2.WWD"));
    SpriteCache sprites(data);
    std::map<std::pair<int, int>, int> icons;
    for (const WwdObject& o : w.main_plane().objects)
        if (o.logic == "TileTriggerSwitch")
            for (const ObjectVisual& v : describe_object(w, o))
                if (sprites.frame(v.images, v.still_frame)) icons[{o.x / 32, o.y / 32}] = v.still_frame;
    const std::map<std::pair<int, int>, int> want{{{8, 28}, 13}, {{20, 3}, 13}, {{20, 4}, 20}};
    check(icons == want, "genau die drei Platten mit Gegenstand tragen ein Symbol: " + std::to_string(icons.size()));
}
