#include "scripting/mod_scripts.h"

#include <algorithm>
#include <exception>

#include "core/file.h"
#include "core/log.h"
#include "mods/mod_set.h"
#include "mods/mod_text.h"
#include "scripting/mod_api.h"

namespace gruntz::scripting {
namespace {

constexpr size_t kKeptLines = 1000;

const char* fault_name(re::LuaFault fault) {
    return fault == re::LuaFault::InstructionLimit ? "too many instructions"
           : fault == re::LuaFault::MemoryLimit    ? "too much memory"
                                                   : "error";
}

// xorshift32 (Marsaglia). The random numbers of the game stay its own: a mod must not shift them, or a saved game would
// play back differently.
uint32_t next_random(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

}  // namespace

struct ModScripts::Script {
    std::string name;
    uint32_t random = 1;
    ApiContext context;
    std::unique_ptr<re::LuaHost> host;  // after what its functions use
};

ModScripts::ModScripts(const ModSet& set, LevelPlay* level, uint32_t seed) : level_(level) {
    const std::vector<ModInfo>& mods = set.mods();
    for (auto mod = mods.rbegin(); mod != mods.rend(); ++mod) {
        if (mod->script_ok)
            load(mod->name, path_join(mod->dir, mod->script), seed + uint32_t(scripts_.size()));
        else if (!mod->script.empty())
            note(mod->name + ": " + mod->note);
    }
}

ModScripts::~ModScripts() = default;

void ModScripts::note(const std::string& text) {
    messages_.push_back(text);
    log_line("Mod script: %s", text.c_str());
}

re::LuaHostOptions ModScripts::options_for(Script& script) {
    re::LuaHostOptions o;
    o.name = script.name;
    o.api_version = kLuaApiVersion;
    o.known_events.assign(std::begin(kModEvents), std::end(kModEvents));
    Script* const s = &script;
    o.random = [s] { return next_random(s->random); };
    o.log = [this, s](const std::string& line) {
        if (output_.size() >= kKeptLines) return;
        output_.push_back(s->name + ": " + line);
        log_line("Mod %s", output_.back().c_str());
    };
    o.report = [this, s](const re::LuaReport& r) {
        note(s->name + " stopped (" + fault_name(r.kind) + ", " + r.where + "): " + r.message);
    };
    return o;
}

void ModScripts::load(const std::string& name, const std::string& file, uint32_t seed) {
    std::string source;
    try {
        source = read_mod_text(file);
    } catch (const std::exception& ex) {
        note(name + ": " + ex.what());
        return;
    }
    scripts_.push_back(std::make_unique<Script>());
    Script& script = *scripts_.back();
    script.name = name;
    script.random = (seed * 2654435761u) | 1u;  // never 0, xorshift would stay there
    script.context.level = level_;
    script.host = std::make_unique<re::LuaHost>(options_for(script));
    if (!script.host->usable()) return;
    register_api(*script.host, script.context);
    script.host->load_script(file.substr(file.find_last_of("/\\") + 1), source);
}

void ModScripts::emit(const char* event, const std::vector<re::LuaValue>& args) {
    for (const auto& script : scripts_) {
        if (script->host->usable()) script->host->emit(event, args);
        if (!script->host->usable()) script->context.drawings.clear();
    }
}

void ModScripts::tick(uint32_t level_ms) {
    for (const auto& script : scripts_) script->context.drawings.clear();
    emit("on_tick", {re::LuaValue::make_int(level_ms)});
}

void ModScripts::draw(const LevelPlay& level, const BitmapFont* font, Surface& target) const {
    for (const auto& script : scripts_) draw_mod_drawings(script->context.drawings, level, font, target);
}

size_t ModScripts::drawing_count() const {
    size_t count = 0;
    for (const auto& script : scripts_) count += script->context.drawings.size();
    return count;
}

size_t ModScripts::running() const {
    return size_t(std::count_if(scripts_.begin(), scripts_.end(),
                                [](const std::unique_ptr<Script>& s) { return s->host->usable(); }));
}

}  // namespace gruntz::scripting
