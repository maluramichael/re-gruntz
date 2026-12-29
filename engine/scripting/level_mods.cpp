#include "scripting/level_mods.h"

#include <exception>

#include "core/file.h"
#include "core/log.h"
#include "flow/keys.h"
#include "flow/level_play.h"
#include "frontend/font.h"
#include "scripting/mod_scripts.h"

namespace gruntz::scripting {
namespace {

using re::LuaValue;

constexpr uint32_t kTickMs = 100;

// FNV-1a: the same level gives the same random numbers on every computer.
uint32_t hash_of(const std::string& text) {
    uint32_t h = 2166136261u;
    for (const char c : text) h = (h ^ static_cast<unsigned char>(c)) * 16777619u;
    return h;
}

}  // namespace

std::string key_name(int key) {
    if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) return std::string(1, char(key));
    if (key > key::kFKeyBase && key <= key::kFKeyBase + 12) return "F" + std::to_string(key - key::kFKeyBase);
    if (key >= key::Num0 && key <= key::Num9) return "Num" + std::to_string(key - key::Num0);
    switch (key) {
        case key::Space:
            return "Space";
        case key::Tab:
            return "Tab";
        case key::Enter:
            return "Enter";
        case key::Back:
            return "Backspace";
        default:
            return {};
    }
}

LevelMods::LevelMods(const ModSet& set, const std::string& game_folder) : set_(set) {
    try {
        font_ = std::make_unique<BitmapFont>(BitmapFont::load(path_join(game_folder, "TINY.FNT")));
    } catch (const std::exception& ex) {
        log_line("Mods: no text on the screen, %s", ex.what());
    }
}

LevelMods::~LevelMods() = default;

void LevelMods::level_started(LevelPlay& level, bool resumed) {
    if (level_ != &level) {
        scripts_ = std::make_unique<ModScripts>(set_, &level, hash_of(level.path()));
        level_ = &level;
    }
    next_tick_ms_ = 0;
    ended_ = false;
    scripts_->emit("on_level_start", {LuaValue::make_text(level.path()), LuaValue::make_bool(resumed)});
}

void LevelMods::end_level(const char* result) {
    if (ended_) return;
    ended_ = true;
    scripts_->emit("on_level_end", {LuaValue::make_text(result)});
}

void LevelMods::level_left(LevelPlay& level) {
    if (level_ != &level) return;
    end_level("left");
    scripts_.reset();
    level_ = nullptr;
}

void LevelMods::pass_on(const GameEvent& e) {
    const LuaValue id = LuaValue::make_int(e.grunt_id), detail = LuaValue::make_text(e.detail);
    switch (e.kind) {
        case GameEventKind::Pickup:
            scripts_->emit("on_pickup", {id, detail});
            break;
        case GameEventKind::ToolUse: {
            const TilePos tile = tile_at(e.x, e.y);
            scripts_->emit("on_tool_used", {id, detail, LuaValue::make_int(tile.x), LuaValue::make_int(tile.y)});
            break;
        }
        case GameEventKind::Death:
            scripts_->emit("on_grunt_died", {id, detail});
            break;
        case GameEventKind::Checkpoint:
            scripts_->emit("on_checkpoint", {});
            break;
        case GameEventKind::Won:
            end_level("won");
            break;
        case GameEventKind::Lost:
            end_level("lost");
            break;
        default:
            break;
    }
}

void LevelMods::step(LevelPlay& level, const std::vector<GameEvent>& events, const std::vector<int>& keys) {
    if (level_ != &level) return;
    for (const GameEvent& e : events) pass_on(e);
    for (const int key : keys) {
        const std::string name = key_name(key);
        if (!name.empty()) scripts_->emit("on_key", {LuaValue::make_text(name)});
    }
    const uint32_t now = level.game().time_ms();
    if (now < next_tick_ms_) return;
    next_tick_ms_ = now - now % kTickMs + kTickMs;
    scripts_->tick(now);
}

void LevelMods::draw(const LevelPlay& level, Surface& target) {
    if (level_ == &level) scripts_->draw(level, font_.get(), target);
}

}  // namespace gruntz::scripting
