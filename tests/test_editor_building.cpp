// Building in the level editor: painting, placing, connecting (editor/level_building.h) and the same with mouse and
// keys, up to a mod that the game plays.
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "editor/field_names.h"
#include "editor/level_building.h"
#include "editor/level_editor.h"
#include "editor/object_places.h"
#include "editor/object_templates.h"
#include "editor_hand.h"
#include "game/items.h"
#include "game/object_links.h"
#include "gfx/surface.h"
#include "made_up_level.h"
#include "mini_level.h"
#include "mods/level_files.h"
#include "mods/mod_set.h"
#include "mods/object_fields.h"
#include "mods_fixture.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

constexpr char kLevel[] = "AREA1/WORLDZ/LEVEL1.WWD";

LevelDocument plain_level(uint32_t width = 10, uint32_t height = 8) {
    const std::vector<uint8_t> bytes = made_up_level("Made up", width, height, {{"GruntStartingPoint", 2, 2}});
    LevelDiff diff;
    diff.level = kLevel;
    return LevelDocument(WwdLevel::decode(ByteView{bytes.data(), bytes.size()}), diff);
}

int32_t tile_of_kind(const char* kind) {
    return TileRules(1).first_tile_of(kind);
}

const WwdObject* there(const LevelDocument& d, const std::string& logic, TilePos tile) {
    const auto key = object_on_tile(d, logic, tile);
    return key ? d.object(*key) : nullptr;
}

WwdObject thing(const std::string& logic) {
    WwdObject o;
    o.logic = logic;
    o.x = o.y = 16;
    return o;
}

// The upper left corner of w x h tiles of plain ground without an object.
std::optional<TilePos> free_ground(const LevelDocument& d, int w, int h) {
    const TileRules rules(level_area_number(d.level()));
    const TilePos size = level_size(d);
    const auto is_free = [&](TilePos from) {
        for (int y = from.y; y < from.y + h; ++y)
            for (int x = from.x; x < from.x + w; ++x)
                if (rules.traits(*d.tile(x, y))) return false;
        return std::none_of(d.objects().begin(), d.objects().end(), [&](const WwdObject& o) {
            const TilePos p = tile_at(o.x, o.y);
            return p.x >= from.x - 1 && p.x <= from.x + w && p.y >= from.y - 1 && p.y <= from.y + h;
        });
    };
    for (int y = 0; y + h <= size.y; ++y)
        for (int x = 0; x + w <= size.x; ++x)
            if (is_free({x, y})) return TilePos{x, y};
    return std::nullopt;
}

// One row of tiles in the picture: a switch in column 2, three tiles of a bridge in column 4, a coin in column 6, an
// own grunt in column 0 and an enemy below him.
struct BuiltRow {
    LevelEditor& editor;
    TilePos at;
    Hand hand{editor};

    int x(int column) const { return tile_center(at.x + column) - editor.cam_x(); }
    int y() const { return tile_center(at.y) - editor.cam_y(); }

    void paint() const {
        hand.keys({'2'});
        check(editor.tab() == EditorTab::Tiles, "the key 2 opens the tiles");
        hand.choose("Tile 225");
        hand.click(x(2), y());
        hand.choose("Tile 258");
        hand.drag({x(4), y() - 32}, {x(4), y() + 32});
        check(editor.document().diff().tiles.size() == 4, "a switch and three tiles of a bridge");
        hand.ctrl('Z');
        check(editor.document().diff().tiles.size() == 1, "the stroke is one step: " + editor.status());
        hand.ctrl('Y');
        hand.right_click(x(2), y());
        check(editor.palette()->label(*editor.palette()->selected()).compare(0, 8, "Tile 225") == 0,
              "taken from the map");
    }
    void connect() const {
        hand.keys({'1'});
        hand.right_click(x(2), y());
        for (const int row : {-32, 0, 32}) hand.shift_click(x(4), y() + row);
        check(links_of_tile(editor.document(), {at.x + 2, at.y}).size() == 3, "connected: " + editor.status());
    }
    void place_coin() const {
        hand.keys({'3'});
        hand.choose("COIN");
        hand.click(x(5), y());
        hand.keys({'1'});
        hand.drag({x(5), y()}, {x(6), y()});
        check(object_on_tile(editor.document(), "InGameIcon", {at.x + 6, at.y}).has_value(), "dragged on");
    }
    void place_gruntz() const {
        hand.keys({'4'});
        hand.choose("Your grunt");
        hand.click(x(0), y());
        hand.escape();
        check(editor.tab() == EditorTab::Edit && !editor.quit(), "Esc goes back to Edit");
        hand.click_row("powerup");
        hand.keys({'C', 'L', 'U', 'B', key::Enter});
        const WwdObject* own = there(editor.document(), "GruntStartingPoint", at);
        check(own && own->powerup == 4, "a tool by its name: " + editor.status());
        hand.keys({'4'});
        hand.choose("Defender");
        hand.click(x(0), y() + 32);
    }
};

// Builds the row with mouse and keys, saves the mod and says where it is.
TilePos build_row(const GameData& data, const std::string& mods_dir) {
    LevelEditor editor(data, kLevel, {mods_dir, "built"}, {kEditorWidth, kEditorHeight});
    const auto ground = free_ground(editor.document(), 7, 3);
    check(ground.has_value(), "level 1 has room");
    const TilePos corner = ground.value_or(TilePos{});
    const BuiltRow row{editor, {corner.x, corner.y + 1}};
    editor.set_camera(row.at.x * 32 - 64, row.at.y * 32 - 96);
    row.paint();
    row.connect();
    row.place_coin();
    row.place_gruntz();
    Surface picture(kEditorWidth, kEditorHeight);
    editor.draw(picture);
    row.hand.ctrl('S');
    check(!editor.document().modified(), "saved: " + editor.status());
    return row.at;
}

}  // namespace

GRUNTZ_TEST(editor_paints_with_what_a_tile_needs) {
    LevelDocument d = plain_level();
    const int32_t blue = tile_of_kind("SWITCH_BSTEP");
    check(paint_tiles(d, {{4, 4}, {5, 4}, {5, 4}, {99, 4}}, blue), "painted, a tile outside is left out");
    check(d.tile(4, 4) == blue && d.tile(5, 4) == blue && d.diff().tiles.size() == 2, "two tiles");
    check(
        there(d, "TileTriggerSwitch", {4, 4}) && there(d, "TileTriggerSwitch", {5, 4}) && d.diff().objects.size() == 2,
        "each switch has its object, once");
    check(there(d, "TileTriggerSwitch", {4, 4})->i == -1, "it looks like one of the original");
    check(d.undo() && d.diff().empty() && !d.undo(), "one step");
    paint_tiles(d, {{1, 1}}, tile_of_kind("BRIDGE_HIP"));
    check(there(d, "TileTrigger", {1, 1}) && there(d, "TileTrigger", {1, 1})->damage > 0, "a self running bridge runs");
    paint_tiles(d, {{1, 1}}, tile_of_kind("BRICKZ_N"));
    check(there(d, "Brickz", {1, 1}), "bricks have theirs");
    check(!paint_tiles(d, {{1, 1}}, tile_of_kind("BRICKZ_N")), "nothing to paint");
}

GRUNTZ_TEST(editor_connects_switches) {
    LevelDocument d = plain_level(20, 8);
    const TilePos sw{4, 4}, bridge{6, 4}, plain{7, 7};
    paint_tiles(d, {sw}, tile_of_kind("SWITCH_BSTEP"));
    paint_tiles(d, {bridge}, tile_of_kind("BRIDGE_LO"));
    const size_t before = d.steps_done();
    check(connect_tiles(d, sw, bridge).changed && d.steps_done() == before + 1, "one step");
    check(read_links(*there(d, "TileTrigger", bridge)) == std::vector<TilePos>{sw}, "the bridge knows its switch");
    check(links_of_tile(d, sw).size() == 1 && links_of_tile(d, bridge).size() == 1 && links_of_tile(d, plain).empty(),
          "seen from both sides");
    check(connect_tiles(d, bridge, sw).changed && !there(d, "TileTrigger", bridge), "again from the other side: off");
    check(!connect_tiles(d, sw, plain).changed && !connect_tiles(d, plain, bridge).changed &&
              !connect_tiles(d, sw, sw).changed && !connect_tiles(d, sw, {99, 1}).changed,
          "ground, no switch, itself, outside");

    paint_tiles(d, {{1, 1}, {1, 3}}, tile_of_kind("SWITCH_ORANGE"));
    connect_tiles(d, {1, 1}, {1, 3});
    check(read_links(*there(d, "TileTriggerSwitch", {1, 1})).size() == 1 &&
              read_links(*there(d, "TileTriggerSwitch", {1, 3})).size() == 1,
          "two orange switches name each other");
    paint_tiles(d, {{3, 6}}, tile_of_kind("SWITCH_RSTEP"));
    check(!connect_tiles(d, {3, 6}, bridge).changed, "a red switch needs no connection");
    paint_tiles(d, {{2, 6}}, tile_of_kind("SWITCH_SECRET"));
    check(connect_tiles(d, {2, 6}, plain).changed && there(d, "TileSecretTrigger", plain)->smarts > 0 &&
              there(d, "TileSecretTrigger", plain)->damage > 0,
          "a secret switch changes any tile for a while");
    paint_tiles(d, {{2, 0}}, tile_of_kind("SWITCH_TIME"));
    connect_tiles(d, {2, 0}, bridge);
    check(there(d, "TileTrigger", bridge)->damage > 0, "a time switch needs a time");
    place_object(d, thing("CheckpointTrigger"), 16, 16);
    paint_tiles(d, {{3, 0}}, tile_of_kind("SWITCH_CHECK"));
    check(connect_tiles(d, {3, 0}, {0, 0}).changed && read_links(*there(d, "CheckpointTrigger", {0, 0})).size() == 1,
          "a flag");

    std::vector<TilePos> many;
    many.reserve(kMaxLinks + 1);
    for (int x = 0; x < int(kMaxLinks) + 1; ++x) many.push_back({x + 5, 0});
    paint_tiles(d, many, tile_of_kind("SWITCH_MANY"));
    paint_tiles(d, {{9, 5}}, tile_of_kind("PYRAMID_MANY"));
    for (const TilePos& p : many) connect_tiles(d, p, {9, 5});
    check(read_links(*there(d, "TileTrigger", {9, 5})).size() == kMaxLinks, "not more than there is room for");
}

GRUNTZ_TEST(editor_places_moves_and_removes) {
    LevelDocument d = plain_level();
    const auto coin = place_object(d, thing("InGameIcon"), 4 * 32 + 3, 3 * 32 + 30);
    check(coin && d.object(*coin)->x == tile_center(4) && d.object(*coin)->y == tile_center(3), "middle of the tile");
    check(!place_object(d, thing("InGameIcon"), tile_center(4), tile_center(3)), "one of a kind on a tile");
    check(!place_object(d, thing("InGameIcon"), -5, 5) && !place_object(d, thing("InGameIcon"), 5, 5000), "outside");
    check(!place_object(d, thing("GruntStartingPoint"), tile_center(2), tile_center(2)), "a grunt stands there");
    const auto tree = place_object(d, thing("EyeCandy"), 133, 101);
    check(tree && d.object(*tree)->x == 133, "decoration stands anywhere");
    check(move_object(d, *coin, tile_center(5), 40) && d.object(*coin)->y == tile_center(1), "moved");
    check(!move_object(d, *coin, -40, 40), "not out of the level");

    WwdObject hole = thing("Teleporter");
    hole.speed_x = 2;
    const auto placed = place_object(d, hole, tile_center(3), tile_center(5));
    check(object_places(*d.object(*placed)).front().tile == TilePos{5, 5}, "what it names moves along");
    const auto edge = place_object(d, hole, tile_center(9), tile_center(5));
    check(object_places(*d.object(*edge)).front().tile == TilePos{9, 5}, "and stays inside of the level");

    WwdObject cloud = thing("RainCloud");
    for (int x = 1; x <= 6; ++x) check(!set_place(cloud, 0, {x, 0}).empty(), "six points of a way");
    check(set_place(cloud, 0, {7, 0}).empty() && object_places(cloud).size() == 6, "not seven");
    check(!set_place(cloud, 0, {6, 0}).empty() && object_places(cloud).size() == 5, "the last one again: removed");
}

GRUNTZ_TEST(editor_giant_rock_brings_its_tiles) {
    LevelDocument d = plain_level();
    const int32_t middle = tile_of_kind("GROCK");
    d.set_tile(3, 3, 9);
    const size_t before = d.steps_done();
    const auto rock = place_object(d, thing("GiantRock"), tile_center(4), tile_center(4));
    check(rock && d.tile(4, 4) == middle && d.tile(3, 3) == tile_of_kind("GROCK_TL") && d.steps_done() == before + 1,
          "nine tiles in one step");
    check(d.object(*rock)->move_rect.left == 9 && d.object(*rock)->attack_rect.right == 1, "it knows what was there");
    check(!place_object(d, thing("GiantRock"), tile_center(0), tile_center(4)), "no room at the edge");
    check(move_object(d, *rock, tile_center(5), tile_center(4)) && d.tile(3, 3) == 9 && d.tile(5, 4) == middle &&
              d.tile(4, 3) == tile_of_kind("GROCK_TL") && d.object(*rock)->move_rect.left == 1,
          "moved with its tiles");
    check(remove_object(d, *rock) && d.tile(5, 4) == 1 && d.diff().tiles.size() == 1, "gone with its tiles");
}

GRUNTZ_TEST(editor_names_of_values) {
    const TileRules rules(1);
    check(value_name("GruntStartingPoint", "powerup", 4, rules) == "CLUB", "tool");
    check(value_of_name("GruntStartingPoint", "powerup", "club", rules) == 4, "typed in lower case");
    check(
        !value_of_name("GruntStartingPoint", "powerup", "spoon", rules) && !value_of_name("EyeCandy", "x", "1", rules),
        "no such name");
    check(step_value("GruntStartingPoint", "damage", {0, 1}, rules) == pickup_index("BABYWALKER"), "over the gap");
    check(step_value("GruntStartingPoint", "damage", {0, -1}, rules) == 0, "no further");
    check(value_name("CoveredPowerup", "powerup", 99, rules) == "TIMEBOMB", "the number of the original levels");
    for (const TemplateGroup& g : grunt_templates())
        for (const ObjectTemplate& t : g.templates)
            for (const NamedField& f : named_fields(t.object.logic))
                check(find_object_field(f.field) != nullptr, std::string("the mod format has ") + f.field);
}

GRUNTZ_TEST_DATA(editor_offers_things_that_can_be_seen) {
    const GameData data(game_dir);
    for (const char* path : {"AREA1/WORLDZ/LEVEL1.WWD", "AREA3/WORLDZ/LEVEL9.WWD", "AREA7/WORLDZ/LEVEL25.WWD"}) {
        const WwdLevel level = load_level(data, path);
        SpriteCache sprites(data);
        for (const auto& groups : {thing_templates(data, level), grunt_templates()}) {
            const ObjectPalette made = make_object_palette(sprites, level, groups, Inspector::kWidth);
            size_t with_picture = 0, items = 0;
            for (const TemplateGroup& g : groups) items += g.templates.size();
            for (size_t i = 0; i < made.palette.size(); ++i) with_picture += made.palette.has_picture(i);
            check(made.objects.size() == items && made.palette.size() == items && items > 40,
                  std::string(path) + ": " + num(items) + " things");
            check(with_picture == items, std::string(path) + ": without a picture " + num(items - with_picture));
        }
        check(make_tile_palette(sprites, level, Inspector::kWidth).numbers.size() > 200, "tiles of the area");
    }
}

GRUNTZ_TEST_DATA(editor_builds_a_level_the_game_plays) {
    const GameData data(game_dir);
    const std::string dir = fresh_mods("mods-building");
    const TilePos at = build_row(data, dir);
    const LevelDiff diff = ModSet::load(dir).level_diff(kLevel);
    check(diff.tiles.size() == 4 && diff.objects.size() == 7, "the mod holds only what was built");

    Mini m(game_dir);
    m.level = apply_diff(load_level(data, kLevel), diff).level;
    m.start();
    const GruntInfo enemy = m.info(m.game.grunt_at({at.x, at.y + 1}));
    check(enemy.ai == "Defender" && enemy.team == 1, "the enemy does what was chosen: " + enemy.ai);
    const int32_t id = m.ready(at.x, at.y);
    check(m.info(id).tool == "CLUB" && m.info(id).team == 0, "the own grunt has his tool");
    check(m.type(at.x + 4, at.y) == "BRIDGE_LO" && m.type(at.x + 2, at.y) == "SWITCH_BSTEP", "the bridge is down");
    m.order(id, at.x + 2, at.y);
    const auto raised = [&](int row) { return m.type(at.x + 4, at.y + row) == "BRIDGE"; };
    check(m.run_until(8000, [&] { return raised(-1) && raised(0) && raised(1); }) >= 0, "the switch raises it");
    const auto coin_lies = [&] {
        const auto items = m.game.items();
        return std::any_of(items.begin(), items.end(),
                           [&](const auto& i) { return i.item == "COIN" && i.tile == TilePos{at.x + 6, at.y}; });
    };
    check(coin_lies(), "the coin lies there");
    m.order(id, at.x + 6, at.y);
    check(m.run_until(20000, [&] { return !coin_lies(); }) >= 0 && m.info(id).alive,
          "and is picked up over the bridge");
}

GRUNTZ_TEST_DATA(editor_connected_pyramid_in_the_game) {
    LevelDocument d = plain_level();
    const TilePos sw{5, 2}, pyramid{7, 4};
    paint_tiles(d, {sw}, tile_of_kind("SWITCH_GHOLD"));
    paint_tiles(d, {pyramid}, tile_of_kind("PYRAMID_GREEN"));
    check(connect_tiles(d, sw, pyramid).changed, "connected");
    Mini m(game_dir);
    m.level = d.level();
    m.start();
    const int32_t id = m.ready(2, 2);
    check(m.type(pyramid.x, pyramid.y) == "PYRAMID_GREEN", "up");
    m.order(id, sw.x, sw.y);
    check(m.run_until(8000, [&] { return m.type(pyramid.x, pyramid.y) == "PYRAMID_GREEN_LO"; }) >= 0,
          "down while the grunt stands on the switch: " + m.type(pyramid.x, pyramid.y));
}

GRUNTZ_TEST_DATA(editor_copies_deletes_and_fills) {
    const GameData data(game_dir);
    LevelEditor editor(data, kLevel, {fresh_mods("mods-copies"), "copies"}, {kEditorWidth, kEditorHeight});
    const Hand hand{editor};
    const LevelDocument& d = editor.document();
    const TilePos at = free_ground(d, 5, 3).value_or(TilePos{});
    editor.set_camera(at.x * 32 - 64, at.y * 32 - 64);
    const auto x = [&](int column) { return tile_center(at.x + column) - editor.cam_x(); };
    const auto y = [&](int row) { return tile_center(at.y + row) - editor.cam_y(); };

    hand.keys({'4'});
    hand.choose("Your grunt, BEACHBALL");
    hand.click(x(0), y(0));
    const WwdObject* first = there(d, "GruntStartingPoint", at);
    check(first && toy_from_index(first->damage) == "BEACHBALL" && !first->smarts, "a grunt with a toy");
    hand.ctrl('C');
    hand.ctrl('V');
    check(d.diff().objects.size() == 1, "nowhere to put it: " + editor.status());
    hand.ctrl('V', x(2), y(1));
    const WwdObject* second = there(d, "GruntStartingPoint", {at.x + 2, at.y + 1});
    check(second && toy_from_index(second->damage) == "BEACHBALL" && d.diff().objects.size() == 2, "copied");
    hand.keys({key::kDelete});
    check(!there(d, "GruntStartingPoint", {at.x + 2, at.y + 1}) && d.diff().objects.size() == 1, "the copy is gone");
    Mini m(game_dir);
    m.level = d.level();
    m.start();
    check(m.info(m.ready(at.x, at.y)).toy == "BEACHBALL", "he has it in the game");

    hand.keys({'2'});
    hand.choose("Tile 225");
    hand.shift_drag({x(1), y(2)}, {x(3), y(1)});
    check(d.diff().tiles.size() == 6, "filled, whatever the direction: " + num(int(d.diff().tiles.size())));
    hand.ctrl('Z');
    check(d.diff().tiles.empty() && d.diff().objects.size() == 1, "one step");
}
