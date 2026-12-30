#include "editor/object_templates.h"

#include <algorithm>
#include <exception>
#include <initializer_list>
#include <set>
#include <tuple>
#include <utility>

#include "anim/object_anim.h"
#include "assets/rez_archive.h"
#include "core/log.h"
#include "editor/level_building.h"
#include "game/items.h"

namespace gruntz {
namespace {

constexpr int32_t kTileMiddle = 16;
constexpr char kTriggerImage[] = "GAME_WAPWORLDONLY_TRIGGER";

using Number = std::pair<int32_t WwdObject::*, int32_t>;

WwdObject object(const std::string& logic, const std::string& image_set, std::initializer_list<Number> numbers = {}) {
    WwdObject o;
    o.logic = logic;
    o.image_set = image_set;
    o.i = -1;  // like every object of the original levels
    o.x = o.y = kTileMiddle;
    for (const Number& n : numbers) o.*n.first = n.second;
    return o;
}

// ---- Items ----

// "GAME_INGAMEICONZ_TOOLZ_CLUBZ" for every folder of pictures below that belongs to an item.
std::set<std::string> item_images(const GameData& data) {
    const std::string images = "GAME/IMAGEZ/", icons = images + "INGAMEICONZ/";
    std::set<std::string> found;
    for (const RezEntry& e : data.rez().entries()) {
        if (e.path.compare(0, icons.size(), icons) != 0) continue;
        std::string ref = "GAME_" + e.path.substr(images.size(), e.path.rfind('/') - images.size());
        std::replace(ref.begin(), ref.end(), '/', '_');
        const std::string item = pickup_item_from_image(ref);
        if (pickup_index(item) || is_warpstone(item)) found.insert(ref);
    }
    return found;
}

ObjectTemplate item_template(const std::string& image, const std::string& item) {
    ObjectTemplate t{item, object("InGameIcon", image)};
    if (item == "WAND" || item == "SCROLL") t.object.face_dir = 1;  // the spell
    if (item == "MEGAPHONEZ") t.object.points = pickup_index("GAUNTLETZ");
    return t;
}

std::vector<TemplateGroup> item_groups(const GameData& data) {
    TemplateGroup tools{"Toolz", {}}, toys{"Toyz", {}}, rest{"Other itemz", {}};
    for (const std::string& image : item_images(data)) {
        const std::string item = pickup_item_from_image(image);
        const ItemType type = item_type(item);
        TemplateGroup& group = type == ItemType::Tool ? tools : type == ItemType::Toy ? toys : rest;
        group.templates.push_back(item_template(image, item));
    }
    rest.templates.push_back({"Hidden item, below a rock or mound",
                              object("CoveredPowerup", kTriggerImage, {{&WwdObject::powerup, pickup_index("COIN")}})});
    rest.templates.push_back({"Help book", object("InGameText", "GAME_HELPBOX", {{&WwdObject::smarts, 33033}})});
    return {tools, toys, rest};
}

// ---- Things that do something ----

TemplateGroup goal_group() {
    WwdObject secret =
        object("SecretTeleporterTrigger", kTriggerImage,
               {{&WwdObject::score, 1}, {&WwdObject::speed_x, 3}, {&WwdObject::powerup, 4}, {&WwdObject::speed, 5000}});
    return {"Goalz and wayz",
            {{"Fort, the exit", object("ExitTrigger", "LEVEL_FORT")},
             {"Checkpoint flag", object("CheckpointTrigger", "GAME_CHECKPOINTFLAG")},
             {"Wormhole, stays open", object("Teleporter", "GAME_WORMHOLE", {{&WwdObject::speed_x, 2}})},
             {"Wormhole, only once",
              object("Teleporter", "GAME_WORMHOLE", {{&WwdObject::speed_x, 2}, {&WwdObject::smarts, 1}})},
             {"Secret place, opens a red wormhole", secret},
             {"Way to the secret level", object("SecretLevelTrigger", "GAME_WAPWORLDONLY_GUARDPOINT")},
             {"Giant rock", object("GiantRock", "GAME_WAPWORLDONLY_ROCK")},
             {"Puddle of goo", object("GruntPuddle", kTriggerImage)},
             {"Voice when a grunt comes by",
              object("VoiceTrigger", "GAME_WAPWORLDONLY_VOICE", {{&WwdObject::smarts, 811}})}}};
}

TemplateGroup danger_group(const GameData& data, const WwdLevel& level) {
    std::vector<ObjectTemplate> all;
    for (const char* direction : {"NORTH", "EAST", "SOUTH", "WEST"})
        all.push_back(
            {std::string("Rolling ball, ") + direction,
             object("RollingBall", std::string("LEVEL_ROLLINGBALL_") + direction, {{&WwdObject::speed, 500}})});
    for (const char* direction : {"NORTH", "EAST", "SOUTH", "WEST"})
        all.push_back({std::string("Flyer that drops thingz, ") + direction,
                       object("ObjectDropper", std::string("LEVEL_OBJECTDROPPER_") + direction)});
    all.push_back({"Trap", object("StaticHazard", "LEVEL_STATICHAZARD", {{&WwdObject::damage, 2000}})});
    all.push_back(
        {"Kitchen slime", object("KitchenSlime", "LEVEL_KITCHENSLIME_EAST",
                                 {{&WwdObject::speed_x, 3}, {&WwdObject::speed_y, 3}, {&WwdObject::speed, 500}})});
    all.push_back(
        {"Spot light", object("SpotLight", "LEVEL_SPOTLIGHT", {{&WwdObject::smarts, 3}, {&WwdObject::damage, 4000}})});
    WwdObject cloud = object("RainCloud", "LEVEL_RAINCLOUD", {{&WwdObject::speed, 500}});
    cloud.move_rect.left = 3;
    WwdObject ufo = cloud;
    ufo.logic = "UFO";
    ufo.image_set = "LEVEL_UFO";
    all.push_back({"Rain cloud", cloud});
    all.push_back({"UFO", ufo});
    all.push_back({"Toob spikez, upright", object("ToobSpikez", "GAME_TOOBSPIKEZVERT")});
    all.push_back({"Toob spikez, level", object("ToobSpikez", "GAME_TOOBSPIKEZHORIZ")});

    // An area has only some of them.
    std::set<std::string> folders;
    for (const RezEntry& e : data.rez().entries()) folders.insert(e.path.substr(0, e.path.rfind('/')));
    TemplateGroup group{"Dangerz", {}};
    for (const ObjectTemplate& t : all)
        if (folders.count(level.resolve_image_set(t.object.image_set))) group.templates.push_back(t);
    return group;
}

TemplateGroup battle_group() {
    TemplateGroup group{"Battlez", {}};
    for (int32_t team = 0; team < 4; ++team) {
        const std::string color = std::string(", ") + team_color_name(team);
        const auto add = [&](const char* label, const char* logic, const char* image) {
            group.templates.push_back({label + color, object(logic, image, {{&WwdObject::smarts, team}})});
        };
        add("Fort", "ExitTrigger", "LEVEL_FORT");
        add("Place for new gruntz", "GruntCreationPoint", "GAME_GRUNTCREATIONPOINT");
        add("Way point", "WayPoint", "GAME_WAPWORLDONLY_WAYPOINT");
        add("Guard point", "GuardPoint", "GAME_WAPWORLDONLY_GUARDPOINT");
    }
    return group;
}

// ---- Decoration ----

std::string decoration_label(const WwdObject& o) {
    const bool sound = o.logic == "GlobalAmbientSound";
    const std::string& ref = sound ? o.sound : o.image_set;
    return (sound ? "Sound " : "") + ref.substr(ref.find('_') + 1) + (o.logic.rfind("Behind", 0) == 0 ? ", below" : "");
}

TemplateGroup decoration_group(const GameData& data, const WwdLevel& level) {
    const std::string folder = level_area(level) + "/WORLDZ/";
    std::set<std::tuple<std::string, std::string, std::string>> seen;
    TemplateGroup group{"Decoration", {}};
    const auto collect = [&](const WwdLevel& from) {
        for (const WwdObject& o : from.main_plane().objects) {
            if (!stands_free(o.logic) || !seen.emplace(o.logic, o.image_set, o.sound).second) continue;
            ObjectTemplate t{decoration_label(o), object(o.logic, o.image_set)};
            t.object.sound = o.sound;
            t.object.z = o.z;
            if (o.logic == "GlobalAmbientSound") t.object.damage = o.damage;  // its volume
            group.templates.push_back(t);
        }
    };
    collect(level);
    for (const RezEntry& e : data.rez().entries()) {
        const bool is_level = e.path.size() > 4 && e.path.compare(e.path.size() - 4, 4, ".WWD") == 0;
        if (!is_level || e.path.compare(0, folder.size(), folder) != 0) continue;
        try {
            collect(load_level(data, e.path));
        } catch (const std::exception& ex) {
            log_line("Editor: no decoration from %s: %s", e.path.c_str(), ex.what());
        }
    }
    std::stable_sort(group.templates.begin(), group.templates.end(),
                     [](const ObjectTemplate& a, const ObjectTemplate& b) { return a.label < b.label; });
    return group;
}

// ---- Gruntz ----

ObjectTemplate grunt(const std::string& label, std::initializer_list<Number> numbers) {
    return {label, object("GruntStartingPoint", kTriggerImage, numbers)};
}

TemplateGroup own_with_tools() {
    TemplateGroup group{"Yourz, with a tool", {grunt("Your grunt", {})}};
    for (int32_t i = 1; !tool_from_index(i).empty(); ++i)
        group.templates.push_back(grunt("Your grunt, " + tool_from_index(i), {{&WwdObject::powerup, i}}));
    return group;
}

TemplateGroup own_with_toys() {
    TemplateGroup group{"Yourz, with a toy", {}};
    for (int32_t i = pickup_index("BABYWALKER"); !toy_from_index(i).empty(); ++i)
        group.templates.push_back(grunt("Your grunt, " + toy_from_index(i), {{&WwdObject::damage, i}}));
    return group;
}

TemplateGroup enemies() {
    TemplateGroup group{"Enemiez, by what they do", {}};
    for (int32_t i = 1; *ai_name(i); ++i) {
        const std::string name = ai_name(i);
        ObjectTemplate t = grunt(name, {{&WwdObject::points, i}, {&WwdObject::smarts, 1}, {&WwdObject::direction, 3}});
        if (name == "ObjectGuard") t.object.min_x = 2;  // the tile it walks around
        if (name == "Toyer") t.object.damage = pickup_index("SQUEAKTOY");
        if (name == "Scroll") t.object.damage = pickup_index("SCROLL");
        group.templates.push_back(t);
    }
    return group;
}

}  // namespace

bool is_battle_level(const WwdLevel& level) {
    return level.name.find("Battlez") != std::string::npos;
}

std::vector<TemplateGroup> thing_templates(const GameData& data, const WwdLevel& level) {
    std::vector<TemplateGroup> groups = item_groups(data);
    groups.push_back(goal_group());
    groups.push_back(danger_group(data, level));
    if (is_battle_level(level)) groups.push_back(battle_group());
    groups.push_back(decoration_group(data, level));
    return groups;
}

std::vector<TemplateGroup> grunt_templates() {
    return {own_with_tools(), own_with_toys(), enemies()};
}

}  // namespace gruntz
