// The Lua scripts of mods without game data (scripting/mod_scripts.h): sandbox, limits, events and their order. What
// the functions do in a level: test_mods_game.cpp.
#include <string>
#include <vector>

#include "check.h"
#include "mods/mod_set.h"
#include "mods_fixture.h"
#include "scripting/level_mods.h"
#include "scripting/mod_scripts.h"

using namespace gruntz;
using gruntz::scripting::ModScripts;
using gruntz::test::check;

namespace {

constexpr uint32_t kSeed = 7;

// One mod per script, the first is the top of the load order. They are called m1, m2 ...
ModSet scripts(const std::string& name, const std::vector<std::string>& sources) {
    const std::string dir = test::fresh_mods(name);
    std::vector<LoadLine> lines;
    for (size_t i = 0; i < sources.size(); ++i) {
        const std::string folder = "m" + std::to_string(i + 1);
        test::write_mod(dir, folder, {{"mod.ini", "[mod]\nscript = main.lua\napi = 1\n"}, {"main.lua", sources[i]}});
        lines.push_back({folder});
    }
    return ModSet::build(dir, lines);
}

std::string all(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& line : lines) out += line + "\n";
    return out;
}

}  // namespace

GRUNTZ_TEST(mods_lua_sandbox) {
    const ModSet set = scripts("sandbox", {R"(
for _, name in ipairs({"io", "os", "debug", "package", "require", "dofile", "loadfile"}) do
    if _G[name] ~= nil then print("open: " .. name) end
end
if string.dump or math.random or math.randomseed then print("open: string.dump or math.random") end
if load("\27Lua") then print("open: byte code") end
print("done", engine.api)
)"});
    const ModScripts run(set, nullptr, kSeed);
    check(all(run.output()) == "m1: done\t1\n", "nothing dangerous can be reached: " + all(run.output()));
}

GRUNTZ_TEST(mods_lua_faults_stop_only_their_mod) {
    const std::string counting = "engine.register_handler('on_tick', function(ms) print(ms) end)";
    const std::string greedy = R"(engine.register_handler('on_tick', function()
        local t = {}
        for i = 1, 1e9 do t[i] = ('x'):rep(100000) .. i end
    end))";
    const std::string endless = "engine.register_handler('on_tick', function() while true do end end)";
    const std::string failing = "engine.register_handler('on_tick', function() error('broken') end)";
    const std::string unknown_event = "engine.register_handler('on_tock', print)";
    const ModSet set = scripts("faults", {counting, endless, greedy, failing, "this is no Lua", unknown_event});
    ModScripts run(set, nullptr, kSeed);
    check(run.running() == 4,
          "a script that does not load and one with an unknown event are out: " + std::to_string(run.running()));
    run.tick(100);
    run.tick(200);
    check(run.running() == 1 && all(run.output()) == "m1: 100\nm1: 200\n",
          "the good mod goes on: " + all(run.output()));
    const std::string messages = all(run.messages());
    check(run.messages().size() == 5, "every fault once: " + messages);
    for (const char* part : {"m2 stopped (too many instructions", "m3 stopped (too much memory", "broken", "m5", "m6"})
        check(messages.find(part) != std::string::npos, std::string("named in the log: ") + part);
}

GRUNTZ_TEST(mods_lua_order_and_random) {
    const std::string script = "engine.register_handler('on_level_start', function() print(engine.random(1000)) end)";
    const ModSet set = scripts("random", {script, script});
    const auto played = [&set](uint32_t seed) {
        ModScripts run(set, nullptr, seed);
        run.emit("on_level_start", {});
        run.emit("on_level_start", {});
        return run.output();
    };
    const std::vector<std::string> first = played(kSeed);
    check(first.size() == 4 && first[0].compare(0, 2, "m2") == 0 && first[1].compare(0, 2, "m1") == 0,
          "the bottom mod runs first, the top one has the last word: " + all(first));
    check(first == played(kSeed) && first != played(kSeed + 1), "random numbers depend on the seed alone");
}

GRUNTZ_TEST(mods_lua_functions_without_a_level) {
    const ModSet set = scripts("nolevel", {"print(game.level(), grunt.count(), ui.text(1, 2, 'x'))"});
    const ModScripts run(set, nullptr, kSeed);
    check(all(run.output()) == "m1: nil\tnil\tnil\n" && run.drawing_count() == 0, "nil: " + all(run.output()));
}

GRUNTZ_TEST(mods_key_names) {
    check(scripting::key_name('K') == "K" && scripting::key_name(0x73) == "F4" &&
              scripting::key_name(0x20) == "Space" && scripting::key_name(0x65) == "Num5",
          "names of the keys");
    check(scripting::key_name(0x1B).empty() && scripting::key_name(0x6F).empty(),
          "Esc and other keys stay with the game");
}
