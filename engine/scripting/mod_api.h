#pragma once
// The Lua functions for mods (tables game, grunt, player, ui). The list api_functions() is the only source of their
// names: the functions are created from it, and tests/test_mods_interface.cpp holds it against docs/modding.md.
#include <cstddef>
#include <vector>

#include "scripting/mod_drawing.h"

namespace re {
class LuaHost;
struct LuaValue;
}  // namespace re

namespace gruntz {

class LevelPlay;

namespace scripting {

// What the functions of one mod work on.
struct ApiContext {
    LevelPlay* level = nullptr;  // without a level every function returns nil
    std::vector<ModDrawing> drawings;
};

// One call of a function: the running level and the arguments (mod_api.cpp).
struct ApiCall;

struct ApiFunction {
    const char* table;
    const char* name;
    re::LuaValue (*call)(const ApiCall& c);
};
const std::vector<ApiFunction>& api_functions();

constexpr size_t kMaxDrawings = 256;  // per mod
constexpr size_t kMaxTextBytes = 200;

// Creates all of them in host, before its script is loaded. ctx must outlive the host.
void register_api(re::LuaHost& host, ApiContext& ctx);

}  // namespace scripting
}  // namespace gruntz
