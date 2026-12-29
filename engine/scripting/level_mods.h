#pragma once
#include <memory>
#include <string>
#include <vector>

#include "flow/level_hook.h"
#include "mods/mod_set.h"

namespace gruntz {

class BitmapFont;

namespace scripting {

class ModScripts;

// Runs the scripts of the active mods in every level: turns what happens there into the events of docs/modding.md.
// The scripts are loaded anew for each level.
class LevelMods : public LevelHook {
public:
    // game_folder: where TINY.FNT lies, the font of what the mods write.
    LevelMods(const ModSet& set, const std::string& game_folder);
    ~LevelMods() override;
    LevelMods(const LevelMods&) = delete;
    LevelMods& operator=(const LevelMods&) = delete;
    LevelMods(LevelMods&&) = delete;
    LevelMods& operator=(LevelMods&&) = delete;

    void level_started(LevelPlay& level, bool resumed) override;
    void level_left(LevelPlay& level) override;
    void step(LevelPlay& level, const std::vector<GameEvent>& events, const std::vector<int>& keys) override;
    void draw(const LevelPlay& level, Surface& target) override;

    const ModScripts* scripts() const { return scripts_.get(); }  // of the running level, for tests

private:
    void pass_on(const GameEvent& e);
    void end_level(const char* result);

    const ModSet& set_;
    std::unique_ptr<BitmapFont> font_;
    std::unique_ptr<ModScripts> scripts_;
    const LevelPlay* level_ = nullptr;  // the one scripts_ belong to
    uint32_t next_tick_ms_ = 0;
    bool ended_ = false;  // on_level_end is out
};

// The name of a key for on_key ("K", "7", "F4", "Space"), empty for keys that mods do not see.
std::string key_name(int key);

}  // namespace scripting
}  // namespace gruntz
