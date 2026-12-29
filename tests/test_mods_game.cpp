// Mods in the game, with game data: files over the archives, scripts in a level, and that saved games and network games
// stay what they are.
#include <memory>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "flow/level_play.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "mini_level.h"
#include "mods/mod_set.h"
#include "mods_fixture.h"
#include "scene/sprite_cache.h"
#include "scripting/level_mods.h"
#include "scripting/mod_scripts.h"

using namespace gruntz;
using gruntz::scripting::LevelMods;
using gruntz::test::check;
using gruntz::test::num;

namespace {

constexpr int kWidth = 640, kHeight = 480;
constexpr int kStep = 20;
constexpr const char* kLevel = "AREA1/WORLDZ/LEVEL1.WWD";
constexpr const char* kCoin = "GAME/IMAGEZ/INGAMEICONZ/POWERUPZ/COIN/FRAME001.PID";

std::string text_of(const GameData& data, const std::string& path) {
    const ByteView bytes = data.load(path);
    return std::string(bytes.begin(), bytes.end());
}

ModSet one_script(const std::string& name, const std::string& source) {
    const std::string dir = test::fresh_mods(name);
    test::write_mod(dir, "m", {{"mod.ini", "[mod]\nname = M\nscript = m.lua\napi = 1\n"}, {"m.lua", source}});
    return ModSet::build(dir, {{"m"}});
}

void play(LevelPlay& level, int ms, std::vector<int> keys = {}) {
    LevelInput in;
    in.keys = std::move(keys);
    for (int t = 0; t < ms; t += kStep) {
        level.update(kStep, in);
        in.keys.clear();
    }
}

std::string output_of(const LevelMods& level_mods) {
    std::string out;
    if (!level_mods.scripts()) return "no scripts";
    for (const std::string& line : level_mods.scripts()->messages()) out += "FAULT " + line + "\n";
    for (const std::string& line : level_mods.scripts()->output()) out += line.substr(3) + "\n";
    return out;
}

// A level with one script mod.
struct Modded {
    GameData data;
    ModSet set;
    LevelMods level_mods;
    LevelPlay level;

    Modded(const std::string& game_dir, const std::string& name, const std::string& source)
        : data(game_dir),
          set(one_script(name, source)),
          level_mods(set, data.folder()),
          level(data, kLevel, kWidth, kHeight, nullptr) {
        level.set_hook(&level_mods);
    }
    std::string output() const { return output_of(level_mods); }
};

int32_t first_own_grunt(const Game& game) {
    for (const GruntInfo& g : game.grunts())
        if (g.team == game.local_team()) return g.id;
    return 0;
}

size_t count_pixels(const Surface& s, uint32_t color) {
    size_t n = 0;
    for (int i = 0; i < s.width() * s.height(); ++i) n += s.pixels()[i] == color ? 1 : 0;
    return n;
}

}  // namespace

GRUNTZ_TEST_DATA(mods_files_lie_over_the_archives) {
    const std::string dir = test::fresh_mods("game-files");
    test::write_mod(dir, "m",
                    {{std::string("data/") + kCoin, "mine"},
                     {"data/GAME/BATTLEZ/A NEW MAP.WWD", "map"},
                     {"data/VOICES/NEW/HELLO.WAV", "hello"},
                     {"texts.txt", "33068 = Break\n"}});
    const ModSet set = ModSet::build(dir, {{"m"}});
    const GameData plain(game_dir), modded(game_dir, set.overlay());
    check(text_of(modded, kCoin) == "mine" && text_of(modded, "voices/new/hello.wav") == "hello", "replaced and added");
    check(text_of(modded, kLevel) == text_of(plain, kLevel), "everything else comes from the archives");
    check(modded.has_directory("VOICES/NEW") && !plain.has_directory("VOICES/NEW"), "a new folder");
    check(modded.list("GAME/BATTLEZ").size() == plain.list("GAME/BATTLEZ").size() + 1, "a new map is in the list");
    check(modded.file_lists().size() == plain.file_lists().size() + 1, "the files of mods are a list of their own");
    check(modded.mod_text(33068) && *modded.mod_text(33068) == "Break" && !plain.mod_text(33068), "text");

    const GameData original = modded.without_mods();
    check(text_of(original, kCoin) == text_of(plain, kCoin) && !original.find("GAME/BATTLEZ/A NEW MAP.WWD") &&
              !original.mod_text(33068),
          "without_mods is the game as it was");
}

GRUNTZ_TEST_DATA(mods_png_takes_the_anchor_of_the_picture) {
    const GameData plain(game_dir);
    SpriteCache plain_sprites(plain);
    const Sprite* const before = plain_sprites.image(kCoin);
    check(before != nullptr, "the coin of the game");
    if (!before) return;
    const std::string png = test::source_file("launcher/art/icon.png");
    const GameData modded(game_dir, GameOverlay{{{kCoin, png}}, {}});
    SpriteCache sprites(modded);
    const Sprite* const coin = sprites.image(kCoin);
    const Sprite* const faded = sprites.image(kCoin, "@50");
    check(
        coin && coin->width > before->width && coin->offset_x == before->offset_x && coin->offset_y == before->offset_y,
        "the new picture at the old anchor");
    check(faded && !faded->alpha.empty() && sprites.failures() == 0, "with an opacity");
}

GRUNTZ_TEST_DATA(mods_script_reads_and_changes_a_level) {
    Modded m(game_dir, "level", R"(
engine.register_handler("on_level_start", function(level, resumed)
    print("start", level, resumed, game.state(), game.is_battle())
    print(grunt.count() > 0, grunt.id(0), grunt.id(100000), grunt.health(-1))
    for i = 1, grunt.count() do
        local id = grunt.id(i)
        if grunt.mine(id) then
            print("set", grunt.set_health(id, 7), grunt.health(id), grunt.give_tool(id, "SHOVEL"), grunt.tool(id))
            print("toy", grunt.give_toy(id, "YOYO"), grunt.toy(id))
            print("no", grunt.set_health(id, 0), grunt.set_health(id, 21), grunt.give_tool(id, "WARPSTONE"),
                  grunt.give_tool(id, "COIN"), grunt.give_toy(id, "SHOVEL"), game.put_item(-1, 0, "COIN"))
            print("item", game.put_item(grunt.x(id) + 1, grunt.y(id), "COIN"),
                  game.item_at(grunt.x(id) + 1, grunt.y(id)))
            print("here", game.grunt_at(grunt.x(id), grunt.y(id)) == id, player.select(id), player.selected(1) == id)
            break
        end
    end
end)
engine.register_handler("on_key", function(key) print("key", key) end)
)");
    play(m.level, 100, {'B', 0x1B});
    check(m.output() == std::string("start\t") + kLevel +
                            "\tfalse\trunning\tfalse\n"
                            "true\tnil\tnil\tnil\n"
                            "set\ttrue\t7\ttrue\tSHOVEL\n"
                            "toy\ttrue\tYOYO\n"
                            "no\tfalse\tfalse\tfalse\tfalse\tfalse\tfalse\n"
                            "item\ttrue\tCOIN\n"
                            "here\ttrue\ttrue\ttrue\n"
                            "key\tB\n",
          "what the script saw:\n" + m.output());
}

GRUNTZ_TEST_DATA(mods_wrong_arguments_name_the_function) {
    Modded m(game_dir, "arguments", "engine.register_handler('on_tick', function() grunt.health('x') end)");
    play(m.level, 200);
    check(m.output().find("grunt.health: argument 1 must be a number") != std::string::npos, m.output());
    check(m.level.game().time_ms() == 200, "the level goes on");
}

GRUNTZ_TEST_DATA(mods_draw_until_the_next_tick) {
    Modded m(game_dir, "drawing", R"(
engine.register_handler("on_tick", function(ms)
    if ms > 300 then return end
    ui.rect(10, 20, 30, 40, 0x123456)
    ui.rect(-1000000, -1000000, 1000000, 1000000, 0x123456)
    ui.text(100, 100, "Hello", 0xABCDEF)
    for i = 1, grunt.count() do ui.grunt_bar(grunt.id(i), 5, 0) ui.grunt_text(grunt.id(i), "x") end
end)
)");
    Surface picture(kWidth, kHeight);
    play(m.level, 200);
    m.level.draw(picture);
    check(count_pixels(picture, 0x123456) == 30 * 40, "a rectangle: " + num(count_pixels(picture, 0x123456)));
    check(count_pixels(picture, 0xABCDEF) > 20, "a text: " + num(count_pixels(picture, 0xABCDEF)));
    play(m.level, 400);
    m.level.draw(picture);
    check(count_pixels(picture, 0x123456) == 0 && m.output().empty(), "gone again " + m.output());
}

GRUNTZ_TEST_DATA(mods_changes_survive_saving) {
    const std::string source = R"(
engine.register_handler("on_level_start", function(level, resumed) print("start", resumed) end)
engine.register_handler("on_tick", function(ms)
    local id = player.selected(1)
    if ms ~= 500 or not id then return end
    grunt.set_health(id, 9)
    grunt.give_tool(id, "GAUNTLETZ")
    grunt.give_toy(id, "SCROLL", 2)
    game.put_item(grunt.x(id), grunt.y(id) + 1, "GHOST")
end)
)";
    Modded m(game_dir, "saving", source);
    play(m.level, 100);
    const int32_t id = first_own_grunt(m.level.game());
    m.level.game().select(id);
    play(m.level, 900);
    SaveGame save = m.level.save_state();
    save.mod_names = m.set.label();
    const std::string file = path_join(test::fresh_mods("saving-file"), "save.txt");
    SaveGame read;
    check(write_save_game(file, save) && read_save_game(file, read) && read.mod_names == "M",
          "the save names the mods");
    check(read.commands.size() == save.commands.size() && save.commands.size() == 5,
          "four changes and a selection: " + num(save.commands.size()));

    // Without the mod: the changes are in the save.
    LevelPlay plain(m.data, kLevel, kWidth, kHeight, nullptr);
    plain.restore_from(read);
    GruntInfo grunt;
    check(plain.game().grunt(id, grunt) && grunt.health == 9 && grunt.tool == "GAUNTLETZ" && grunt.toy == "SCROLL",
          "health, tool and toy are back");
    check(plain.game().checksum() == m.level.game().checksum(), "the same state to the last bit");

    // With it: nothing runs twice.
    LevelMods again(m.set, m.data.folder());
    LevelPlay modded(m.data, kLevel, kWidth, kHeight, nullptr);
    modded.set_hook(&again);
    modded.restore_from(read);
    play(modded, kStep);
    check(output_of(again) == "start\ttrue\n" && modded.game().commands().size() == save.commands.size(),
          "the mod starts after the load, resumed: " + output_of(again));

    // Nonsense in a save changes nothing.
    for (const GameCommand::Kind kind : {GameCommand::Kind::SetHealth, GameCommand::Kind::SetTool,
                                         GameCommand::Kind::SetToy, GameCommand::Kind::PutItem}) {
        GameCommand c;
        c.kind = kind;
        for (const int32_t value : {-1, 0, 1 << 30}) {
            c.a = value;
            c.b = c.c = -value;
            const uint32_t state = plain.game().checksum();
            plain.game().apply(c);
            check(plain.game().checksum() == state, "a command with wrong values does nothing");
        }
        check(!plain.game().valid_command(c), "and none of them comes from the network");
    }
}

GRUNTZ_TEST_DATA(mods_checkpoint_and_end_of_a_level) {
    const std::string source = R"(
local starts = 0
engine.register_handler("on_level_start", function(_, resumed) starts = starts + 1 print(starts, resumed) end)
engine.register_handler("on_level_end", function(result) print("end", result, game.level()) end)
)";
    const GameData data(game_dir);
    const ModSet set = one_script("checkpoint", source);
    LevelMods level_mods(set, data.folder());
    {
        LevelPlay level(data, kLevel, kWidth, kHeight, nullptr);
        level.set_hook(&level_mods);
        play(level, 200);
        level.save_checkpoint();
        play(level, 200);
        check(level.restore_checkpoint(), "back to the checkpoint");
        play(level, 200);
        check(output_of(level_mods) == "1\tfalse\n2\ttrue\n", "the level starts again: " + output_of(level_mods));
    }
    check(!level_mods.scripts(), "the scripts go with their level");
}

GRUNTZ_TEST_DATA(mods_session_and_network) {
    const std::string dir = test::fresh_mods("session");
    test::write_mod(dir, "m",
                    {{"mod.ini", "[mod]\nname = M\nversion = 2\nscript = m.lua\napi = 1\n"},
                     {"m.lua", "engine.register_handler('on_tick', function(ms) print(ms) end)"},
                     {"data/GAME/MULTI/A NEW MAP.WWD", "map"}});
    const ModSet set = ModSet::build(dir, {{"m"}});
    const GameData data(game_dir, set.overlay());
    LevelMods level_mods(set, data.folder());
    Session session(data, kWidth, kHeight, nullptr);
    session.set_mods(set, &level_mods);
    const std::string save = path_join(dir, "save.txt");
    session.set_save_file(save);
    session.start_level(kLevel);
    for (int t = 0; t < 400; t += kStep) session.update(kStep, SessionInput());
    check(output_of(level_mods).find("300\n") != std::string::npos, "the script runs in a level of the session");
    check(session.save_game() && test::read_text(save).find("\nmod_names M 2\n") != std::string::npos,
          "saved with its name");
    check(session.load_game() && session.level() && session.level()->game().time_ms() >= 380, "and loaded again");

    for (const std::string& map : session.frontend().net_maps())
        check(map.find("A NEW MAP") == std::string::npos, "maps of mods are not offered in the network");
    check(!session.host_game("GAME/MULTI/A NEW MAP.WWD"), "and cannot be hosted");
}

GRUNTZ_TEST_DATA(mods_none_change_nothing) {
    const GameData data(game_dir);
    const ModSet none;
    LevelMods level_mods(none, data.folder());
    LevelPlay plain(data, kLevel, kWidth, kHeight, nullptr), watched(data, kLevel, kWidth, kHeight, nullptr);
    watched.set_hook(&level_mods);
    play(plain, 3000);
    play(watched, 3000);
    Surface a(kWidth, kHeight), b(kWidth, kHeight);
    plain.draw(a);
    watched.draw(b);
    check(plain.game().checksum() == watched.game().checksum() &&
              std::vector<uint32_t>(a.pixels(), a.pixels() + kWidth * kHeight) ==
                  std::vector<uint32_t>(b.pixels(), b.pixels() + kWidth * kHeight),
          "the same state and the same picture");
}

GRUNTZ_TEST_DATA(mods_examples_run) {
    const std::string examples = test::source_file("docs/examples");
    const ModSet set = ModSet::build(examples, {{"health-bars"}, {"own-texts"}});
    check(set.mods().size() == 2 && set.skipped().empty() && set.mods()[0].script_ok, "both can be loaded");
    const GameData data(game_dir, set.overlay());
    LevelMods level_mods(set, data.folder());
    LevelPlay level(data, kLevel, kWidth, kHeight, nullptr);
    level.set_hook(&level_mods);
    play(level, 300);
    const size_t shown = level_mods.scripts()->drawing_count();
    check(shown > 0 && shown == 2 * level.game().grunts().size(), "a bar and a number per Grunt: " + num(shown));
    play(level, 300, {'B'});
    check(level_mods.scripts()->drawing_count() == 0 && output_of(level_mods).empty(),
          "B hides them " + output_of(level_mods));
    check(data.mod_text(33068) && *data.mod_text(33068) == "Time for a break", "the text of the other mod");
}
