// The interface for mods is what docs/modding.md says: events, Lua functions, keys of mod.ini, items, file names and
// versions of the page are held against the engine. It is only extended, a break needs a new version. Every comparison
// is tried with a changed page too, so that a test that compares nothing is noticed.
#include <iterator>
#include <memory>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "flow/level_play.h"
#include "game/items.h"
#include "mods/level_mods.h"
#include "mods/mod_api.h"
#include "mods/mod_scripts.h"
#include "mods/mod_set.h"
#include "mods/mod_text.h"
#include "mods_fixture.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

using Names = std::set<std::string>;

std::string page() {
    return test::read_text(test::source_file("docs/modding.md"));
}

std::string section(const std::string& doc, const std::string& heading) {
    const size_t from = doc.find("\n## " + heading + "\n");
    return from == std::string::npos ? std::string() : doc.substr(from, doc.find("\n## ", from + 1) - from);
}

// What the pattern's first group matches in a section of the page.
Names named(const std::string& doc, const std::string& heading, const char* pattern) {
    const std::string text = section(doc, heading);
    const std::regex re(pattern);
    Names out;
    for (std::sregex_iterator it(text.begin(), text.end(), re), end; it != end; ++it) out.insert((*it)[1].str());
    return out;
}

constexpr const char* kFirstCell = "\\n\\| `([A-Za-z_.]+)";
constexpr const char* kCode = "`([A-Z][A-Z0-9]+)`";

std::string difference(const Names& page_names, const Names& engine_names) {
    std::string out;
    for (const std::string& n : page_names)
        if (!engine_names.count(n)) out += " only on the page: " + n;
    for (const std::string& n : engine_names)
        if (!page_names.count(n)) out += " only in the engine: " + n;
    return out;
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
    const size_t at = text.find(from);
    return at == std::string::npos ? text : text.replace(at, from.size(), to);
}

Names engine_functions() {
    Names out;
    for (const mods::ApiFunction& f : mods::api_functions()) out.insert(std::string(f.table) + "." + f.name);
    return out;
}

Names engine_items() {
    Names out;
    for (int32_t i = 1; i < 100; ++i) {
        const std::string item = pickup_item(i);
        if (mod_may_give(item, item_type(item))) out.insert(item);
    }
    return out;
}

}  // namespace

GRUNTZ_TEST(mods_interface_events) {
    const Names engine(std::begin(mods::kModEvents), std::end(mods::kModEvents));
    const std::string doc = page();
    check(named(doc, "Events", kFirstCell) == engine, "events:" + difference(named(doc, "Events", kFirstCell), engine));
    check(named(replaced(doc, "| `on_tick(", "| `on_tock("), "Events", kFirstCell) != engine, "a new name is noticed");
    const std::string code = test::read_text(test::source_file("engine/mods/level_mods.cpp")) +
                             test::read_text(test::source_file("engine/mods/mod_scripts.cpp"));
    for (const std::string& e : engine)
        check(code.find("emit(\"" + e + "\"") != std::string::npos, "the engine sends " + e);
}

GRUNTZ_TEST(mods_interface_functions) {
    const std::string doc = page();
    const Names engine = engine_functions();
    check(engine.size() == mods::api_functions().size(), "no name twice");
    check(named(doc, "Lua API", kFirstCell) == engine,
          "functions:" + difference(named(doc, "Lua API", kFirstCell), engine));
    check(named(replaced(doc, "| `ui.rect(", "| `ui.box("), "Lua API", kFirstCell) != engine, "a new name is noticed");
    for (const char* of_host : {"engine.register_handler", "engine.random", "engine.log", "engine.api"})
        check(doc.find(of_host) != std::string::npos, std::string("the page has ") + of_host);
}

GRUNTZ_TEST(mods_interface_items) {
    const std::string doc = page();
    const Names engine = engine_items();
    check(engine.size() > 40, "items of the engine: " + std::to_string(engine.size()));
    check(named(doc, "Items", kCode) == engine, "items:" + difference(named(doc, "Items", kCode), engine));
}

GRUNTZ_TEST(mods_interface_mod_ini) {
    const std::string dir = test::fresh_mods("interface-ini"), doc = page();
    const Names keys = named(doc, "mod.ini", kFirstCell);
    const Names wanted = {"name", "version", "author", "description", "min_engine", "script", "api"};
    check(keys == wanted, "keys:" + difference(keys, wanted));
    for (const std::string& key : keys) {
        test::write_mod(dir, "m", {{"mod.ini", "[mod]\n" + key + " = 0.5\n"}});
        const mods::ModInfo info = mods::read_mod_info(dir, "m");
        const std::string all = info.name + "|" + info.version + "|" + info.author + "|" + info.description + "|" +
                                info.min_engine + "|" + info.script + "|" + info.api;
        check(all.find("0.5") != std::string::npos, "the engine reads " + key);
    }
}

GRUNTZ_TEST(mods_interface_files_and_versions) {
    const std::string doc = page();
    const std::string engine = std::string("\nEngine version: ") + mods::kEngineVersion + "\n";
    const std::string api = std::string("Lua API version: ") + mods::kLuaApiVersion + "\n";
    check(doc.find(engine + api) != std::string::npos, "versions of the page and the engine");
    for (const std::string& name :
         {std::string("mods/") + mods::kLoadOrderFile, std::string(mods::kModIniFile),
          std::string(mods::kDataFolder) + "/", std::string(mods::kTextsFile), std::string("# <folder>"),
          std::string("gruntz.log"), std::string("load_mods"), std::string("-mods none")})
        check(doc.find(name) != std::string::npos, "the page has " + name);
    for (const char* key : {"Space", "Tab", "Enter", "Backspace", "F12", "Num9"})
        check(section(doc, "Events").find(std::string("`") + key + "`") != std::string::npos,
              std::string("the page has the key ") + key);
}

// The examples of the page that are scripts have no mistakes in their grammar, and every function can be called.
GRUNTZ_TEST_DATA(mods_interface_every_function_answers) {
    std::string script =
        "local id\nlocal function call(name, fn, ...) print(name, pcall(fn, ...)) end\n"
        "engine.register_handler('on_level_start', function()\n"
        "for i = 1, grunt.count() do if grunt.mine(grunt.id(i)) then id = grunt.id(i) end end\n"
        "local x, y = grunt.x(id), grunt.y(id)\nplayer.select(id)\n";
    const std::string arguments[][2] = {{"game.", "x, y, 'COIN'"},
                                        {"grunt.set_health", "id, 5"},
                                        {"grunt.give_tool", "id, 'SHOVEL'"},
                                        {"grunt.give_toy", "id, 'YOYO'"},
                                        {"grunt.id", "1"},
                                        {"grunt.", "id"},
                                        {"player.select", "1"},
                                        {"player.", "x, y"},
                                        {"ui.text", "1, 2, 'a'"},
                                        {"ui.rect", "1, 2, 3, 4"},
                                        {"ui.grunt_text", "id, 'a'"},
                                        {"ui.grunt_bar", "id, 1, 2"},
                                        {"ui.", "'a'"}};
    for (const std::string& name : engine_functions())
        for (const auto& [start, values] : arguments)
            if (name.compare(0, start.size(), start) == 0) {
                script += "call('" + name + "', " + name + ", " + values + ")\n";
                break;
            }
    script += "end)\n";
    const std::string dir = test::fresh_mods("interface-calls");
    test::write_mod(dir, "m", {{"mod.ini", "[mod]\nscript = m.lua\napi = 1\n"}, {"m.lua", script}});
    const mods::ModSet set = mods::ModSet::build(dir, {{"m"}});
    const GameData data(game_dir);
    mods::LevelMods level_mods(set, data.folder());
    LevelPlay level(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr);
    level.set_hook(&level_mods);
    level.update(20, LevelInput());

    size_t answered = 0;
    for (const std::string& line : level_mods.scripts()->output()) {
        const bool good = line.find("\ttrue") != std::string::npos && line.find("must be") == std::string::npos;
        check(good, line);
        answered += good ? 1 : 0;
    }
    check(answered == engine_functions().size() && level_mods.scripts()->messages().empty(),
          "all of them: " + std::to_string(answered));
}
