#include "anim/grunt_anim.h"

#include <cctype>
#include <cstdio>

#include "assets/world.h"

namespace gruntz {
namespace {

// Dizgruntled client/src/logic/Pickup.ts (TOOLS) und data/data.ts (AI, COLORS), buildLogic.ts (AI_TOOLS, TEAM_COLORS).
const char* const kTools[] = {"BOMB",   "BOOMERANG",    "BRICK",  "CLUB",    "GAUNTLETZ", "GLOVEZ",
                              "GOOBER", "GRAVITYBOOTZ", "GUNHAT", "NERFGUN", "ROCK",      "SHIELD",
                              "SHOVEL", "SPRING",       "SPY",    "SWORD",   "TIMEBOMB",  "TOOB",
                              "WAND",   "WARPSTONE",    "WELDER", "WINGZ"};
const char* const kAi[] = {"",       "DumbChaser", "SmartChaser", "HitAndRun", "Defender", "PostGuard", "ObjectGuard",
                           "Bomber", "Brick",      "Gauntletz",   "Goober",    "Shovel",   "TimeBomb",  "ToolThief",
                           "Toyer",  "Wand",       "Scroll"};
const char* const kColors[] = {"ORANGE", "GREEN", "DKGREEN", "YELLOW", "PURPLE", "PINK",  "HOTPINK", "RED",
                               "DKBLUE", "BLUE",  "CYAN",    "TURQ",   "DKRED",  "BLACK", "WHITE"};
const char* const kTeamColors[] = {"ORANGE", "GREEN", "BLUE", "RED"};

template <size_t N>
const char* pick(const char* const (&table)[N], int index) {
    return index >= 0 && size_t(index) < N ? table[index] : nullptr;
}

const char* ai_tool(const std::string& ai) {
    static const char* const pairs[][2] = {{"Bomber", "BOMB"},   {"Brick", "BRICK"},   {"Gauntletz", "GAUNTLETZ"},
                                           {"Goober", "GOOBER"}, {"Shovel", "SHOVEL"}, {"TimeBomb", "TIMEBOMB"},
                                           {"Wand", "WAND"}};
    for (const auto& p : pairs)
        if (ai == p[0]) return p[1];
    return nullptr;
}

std::string upper(std::string s) {
    for (char& c : s) c = char(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

}  // namespace

std::string grunt_tool_name(const std::string& tool) {
    std::string t = upper(tool);
    if (t.empty()) return "NORMAL";
    if (t.compare(0, 10, "WARPSTONEZ") == 0) return "WARPSTONE";
    return t;
}

std::string grunt_health_image(int health) {
    if (health < 0) health = 0;
    if (health > kGruntMaxHealth) health = kGruntMaxHealth;
    char name[64];
    std::snprintf(name, sizeof(name), "GAME/IMAGEZ/GRUNTHEALTHSPRITE/FRAME%03d.PID", 21 - health);
    return name;
}

std::string grunt_stamina_image(int stamina) {
    if (stamina < 0) stamina = 0;
    if (stamina > 20) stamina = 20;
    char name[64];
    std::snprintf(name, sizeof(name), "GAME/IMAGEZ/GRUNTSTAMINASPRITE/FRAME%03d.PID", 21 - stamina);
    return name;
}

namespace {
std::string bar_image(const char* set, int left) {
    char name[64];
    std::snprintf(name, sizeof(name), "GAME/IMAGEZ/%s/FRAME%03d.PID", set, 21 - (left < 0 ? 0 : left > 20 ? 20 : left));
    return name;
}
}  // namespace

std::string grunt_toy_time_image(int left) {
    return bar_image("GRUNTTOYTIMESPRITE", left);
}

std::string grunt_flight_image(int left) {
    return bar_image("GRUNTWINGZTIMESPRITE", left);
}

std::vector<GruntAnimRef> grunt_animation_candidates(const GruntPose& pose) {
    const std::string tool = grunt_tool_name(pose.tool);
    const std::string ani = "GRUNTZ/ANIZ/" + tool + "GRUNT/";
    const std::string root = "GRUNTZ/IMAGEZ/" + tool + "GRUNT";
    const std::string dir = root + "/" + facing_name(pose.facing);
    const std::string variant = std::to_string(pose.variant < 1 ? 1 : pose.variant);
    std::vector<GruntAnimRef> c;
    auto add = [&](const std::string& a, const std::string& images, PlayMode mode) {
        c.push_back({a + ".ANI", images, mode});
    };

    switch (pose.action) {
        case GruntAction::Idle:
            break;  // Leerlauf folgt unten für alle
        case GruntAction::Play:
            // Dizgruntled GruntView "Play": TOY-BREAK am Ende, WALK beim Fahren, sonst TOY1.
            if (pose.variant == 2) {
                add(ani + "TOY-BREAK", root + "/TOYBREAK", PlayMode::Once);
                add(ani + "TOY-BREAK", root, PlayMode::Once);
            } else if (pose.variant == 3) {
                add(ani + "WALK", dir, PlayMode::Loop);
            } else {
                add(ani + "TOY1", root, PlayMode::Loop);
            }
            break;
        case GruntAction::Walk:
            add(ani + "WALK", dir + "/WALK", PlayMode::Loop);
            add(ani + "WALK", dir, PlayMode::Loop);  // Spielzeug-Grunts
            break;
        case GruntAction::UseItem:
            // Dizgruntled "Tool": ITEM bzw. ITEM2 mit Bildern aus <RICHTUNG>/ITEM. USE-ITEM gibt es nur bei
            // SHOVELGRUNT.
            if (pose.variant >= 2) add(ani + "ITEM2", dir + "/ITEM", PlayMode::Loop);
            add(ani + "ITEM", dir + "/ITEM", PlayMode::Loop);
            add(ani + "USE-ITEM", dir + "/ITEM", PlayMode::Loop);
            break;
        case GruntAction::Item:
            // Dizgruntled "Pickup": GRUNTZ/ANIZ/PICKUPS/<GEGENSTAND> mit Bildern aus GRUNTZ/IMAGEZ/PICKUPS.
            add("GRUNTZ/ANIZ/PICKUPS/" + tool, "GRUNTZ/IMAGEZ/PICKUPS", PlayMode::Once);
            add(ani + "ITEM", dir + "/ITEM", PlayMode::Once);
            break;
        case GruntAction::AttackIdle:
            add(ani + "ATTACK-IDLE", dir + "/ATTACK", PlayMode::Loop);
            break;
        case GruntAction::Attack:
            add(ani + "ATTACK" + variant, dir + "/ATTACK", PlayMode::Loop);
            add(ani + "ATTACK1", dir + "/ATTACK", PlayMode::Loop);
            add(ani + "ATTACK", dir + "/ITEM",
                PlayMode::Loop);  // BOMBGRUNT hat nur ATTACK.ANI und keinen ATTACK-Ordner (vermutet)
            break;
        case GruntAction::Struck:
            add(ani + "STRUCK" + variant, dir + "/STRUCK", PlayMode::Once);
            add(ani + "STRUCK1", dir + "/STRUCK", PlayMode::Once);
            break;
        case GruntAction::Death:
            if (pose.death_kind.empty()) {
                add(ani + "DEATH", root + "/DEATH", PlayMode::Once);
            } else {
                const std::string kind = upper(pose.death_kind);
                std::string images = kind;
                if (kind == "SHATTER" || kind == "UNFREEZE") images = "FREEZE";
                if (kind == "FALL2" || kind == "QUICKFALL" || kind == "QUICKFALL2") images = "FALL";
                add("GRUNTZ/ANIZ/DEATHZ/" + kind, "GRUNTZ/IMAGEZ/DEATHZ/" + images, PlayMode::Once);
            }
            add("GRUNTZ/ANIZ/NORMALGRUNT/DEATH", "GRUNTZ/IMAGEZ/NORMALGRUNT/DEATH", PlayMode::Once);
            break;
        case GruntAction::Entrance: {
            const std::string kind = pose.entrance_kind.empty() ? std::string("ONE") : upper(pose.entrance_kind);
            add("GRUNTZ/ANIZ/ENTRANCEZ/" + kind,
                kind == "DROP" ? "GRUNTZ/IMAGEZ/ENTRANCEZ/DROP" : "GRUNTZ/IMAGEZ/ENTRANCEZ", PlayMode::Once);
            break;
        }
        case GruntAction::Exit:
            add("GRUNTZ/ANIZ/EXITZ/ONE", "GRUNTZ/IMAGEZ/EXITZ", PlayMode::Once);
            break;
    }
    // Leerlauf (Dizgruntled: IDLE1), IDLE2..4 nur in Hauptrichtungen vorhanden; TIMEBOMBGRUNT hat zusätzlich IDLE.ANI.
    if (pose.action == GruntAction::Idle && pose.variant > 1)
        add(ani + "IDLE" + variant, dir + "/IDLE", PlayMode::Loop);
    add(ani + "IDLE1", dir + "/IDLE", PlayMode::Loop);
    add(ani + "IDLE", dir + "/IDLE", PlayMode::Loop);
    add(ani + "TOY1", root, PlayMode::Loop);  // Spielzeug-Grunts ohne Leerlauf: spielen (Dizgruntled "Play")
    add(ani + "WALK", dir, PlayMode::Loop);   // Spielzeug-Grunts mit Fahrzeug
    add("GRUNTZ/ANIZ/NORMALGRUNT/IDLE1", "GRUNTZ/IMAGEZ/NORMALGRUNT/" + std::string(facing_name(pose.facing)) + "/IDLE",
        PlayMode::Loop);
    return c;
}

GruntPose starting_grunt_pose(const WwdObject& start) {
    GruntPose p;
    p.x = start.x;
    p.y = start.y;
    p.facing = Facing::South;
    p.action = GruntAction::Idle;
    const char* ai = pick(kAi, start.points);
    const std::string ai_name = ai ? ai : "";
    const char* tool = ai_tool(ai_name);
    if (!tool) tool = pick(kTools, start.powerup - 1);
    p.tool = tool ? tool : "NORMAL";
    const char* color =
        (ai_name.empty() && start.smarts > 0) ? pick(kTeamColors, start.smarts) : pick(kColors, start.points);
    p.color = color ? color : "";
    return p;
}

std::vector<GruntPose> starting_grunt_poses(const WwdLevel& level) {
    std::vector<GruntPose> out;
    const WwdPlane& plane = level.main_plane();
    constexpr int kTile = 32;  // Rückfall; sonst Kachelmaß der Hauptebene (Dizgruntled TILE_SIZE = 32)
    for (const WwdObject& o : plane.objects) {
        if (o.logic != "GruntStartingPoint") continue;
        GruntPose p = starting_grunt_pose(o);
        p.id = int32_t(out.size()) + 1;
        const int tw = plane.tile_width > 0 ? plane.tile_width : kTile;
        const int th = plane.tile_height > 0 ? plane.tile_height : kTile;
        p.x = (o.x / tw) * tw + tw / 2;
        p.y = (o.y / th) * th + th / 2;
        out.push_back(p);
    }
    return out;
}

std::vector<GruntPose> gallery_grunt_poses(int x, int y) {
    struct Row {
        const char* tool;
        const char* color;
        GruntAction action;
    };
    const Row rows[] = {{"NORMAL", "", GruntAction::Walk},          {"NORMAL", "ORANGE", GruntAction::Idle},
                        {"SHOVEL", "RED", GruntAction::Walk},       {"CLUB", "BLUE", GruntAction::Idle},
                        {"GAUNTLETZ", "PURPLE", GruntAction::Walk}, {"BABYWALKER", "YELLOW", GruntAction::Walk}};
    std::vector<GruntPose> out;
    int row = 0;
    for (const Row& r : rows) {
        for (int f = 0; f < 8; ++f) {
            GruntPose p;
            p.id = int32_t(out.size()) + 1;
            p.x = x + 24 + f * 48;
            p.y = y + 32 + row * 56;
            p.facing = Facing(f);
            p.action = r.action;
            p.tool = r.tool;
            p.color = r.color;
            if (row == 0) {
                p.selected = true;
                p.health = kGruntMaxHealth / 2;
                p.stamina = 10;  // Ausdauerbalken halb (Karte 3381)
            }
            out.push_back(p);
        }
        ++row;
    }
    return out;
}

}  // namespace gruntz
