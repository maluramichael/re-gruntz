#pragma once
// The Lua scripts of the active mods (docs/modding.md). Every mod has a Lua machine of its own (re::LuaHost of anvil):
// closed off, with limits for instructions and memory, and engine.random in the place of math.random. A mod that throws
// an error or breaks a limit is stopped and named in the log, the other mods and the game go on.
//
// At every event the mods run from the bottom of the load order to the top: who wins with files has the last word.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "re/lua_host.h"
#include "scripting/mod_drawing.h"

namespace gruntz {

class LevelPlay;
class ModSet;

namespace scripting {

// The events a script can register for with engine.register_handler.
constexpr const char* kModEvents[] = {"on_level_start", "on_level_end", "on_tick",       "on_key",
                                      "on_pickup",      "on_tool_used", "on_grunt_died", "on_checkpoint"};

class ModScripts {
public:
    // Loads the scripts of all mods in `set` that may run. level may be nullptr: the functions then return nil.
    ModScripts(const ModSet& set, LevelPlay* level, uint32_t seed);
    ~ModScripts();
    ModScripts(const ModScripts&) = delete;
    ModScripts& operator=(const ModScripts&) = delete;
    ModScripts(ModScripts&&) = delete;
    ModScripts& operator=(ModScripts&&) = delete;

    void emit(const char* event, const std::vector<re::LuaValue>& args);
    // Every 100 ms of the level: what the mods drew before is gone.
    void tick(uint32_t level_ms);

    void draw(const LevelPlay& level, const BitmapFont* font, Surface& target) const;
    size_t drawing_count() const;
    size_t running() const;
    // Errors, broken limits and scripts that could not be loaded, also in the log.
    const std::vector<std::string>& messages() const { return messages_; }
    // What the mods wrote with print and engine.log, also in the log.
    const std::vector<std::string>& output() const { return output_; }

private:
    struct Script;
    void load(const std::string& name, const std::string& file, uint32_t seed);
    re::LuaHostOptions options_for(Script& script);
    void note(const std::string& text);

    LevelPlay* level_;
    std::vector<std::unique_ptr<Script>> scripts_;
    std::vector<std::string> messages_, output_;
};

}  // namespace scripting
}  // namespace gruntz
