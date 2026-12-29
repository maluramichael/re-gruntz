#include "scripting/mod_api.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

#include "flow/level_play.h"
#include "mods/mod_text.h"
#include "re/lua_host.h"

namespace gruntz::scripting {

using re::LuaValue;

namespace {

// Larger numbers mean nothing in a level or a picture, and sums with them must not overflow.
constexpr int kMaxNumber = 1000000;
constexpr uint32_t kWhite = 0xffffff, kGreen = 0x30d030;

// The arguments of a call, checked. A wrong one is an error in the script and stops the mod.
class Args {
public:
    explicit Args(const std::vector<LuaValue>& values) : values_(values) {}

    bool given(size_t index) const { return index < values_.size() && values_[index].type != LuaValue::Type::Nil; }
    int number(size_t index) const {
        const LuaValue::Type type = given(index) ? values_[index].type : LuaValue::Type::Nil;
        if (type != LuaValue::Type::Integer && type != LuaValue::Type::Number) wrong(index, "a number");
        const double v = type == LuaValue::Type::Integer ? double(values_[index].integer) : values_[index].number;
        if (std::isnan(v)) wrong(index, "a number");
        return int(std::max(-double(kMaxNumber), std::min(double(kMaxNumber), std::floor(v))));
    }
    std::string text(size_t index) const {
        if (!given(index) || values_[index].type != LuaValue::Type::String) wrong(index, "a string");
        return values_[index].text;
    }
    // For the screen: in the code of the fonts, not longer than allowed.
    std::string shown_text(size_t index) const { return utf8_to_font_text(text(index)).substr(0, kMaxTextBytes); }
    uint32_t color(size_t index, uint32_t otherwise) const {
        if (!given(index)) return otherwise;
        if (values_[index].type != LuaValue::Type::Integer) wrong(index, "a colour like 0xFF8000");
        return uint32_t(values_[index].integer) & 0xffffff;
    }
    bool flag(size_t index) const {
        return given(index) && (values_[index].type != LuaValue::Type::Boolean || values_[index].boolean);
    }
    TilePos tile() const { return {number(0), number(1)}; }

private:
    [[noreturn]] static void wrong(size_t index, const char* wanted) {
        throw std::runtime_error("argument " + std::to_string(index + 1) + " must be " + wanted);
    }
    const std::vector<LuaValue>& values_;
};

}  // namespace

struct ApiCall {
    LevelPlay& level;
    Args args;
    std::vector<ModDrawing>& drawings;
    Game& game() const { return level.game(); }
};

namespace {

LuaValue whole(int64_t v) {
    return LuaValue::make_int(v);
}

LuaValue yes_no(bool v) {
    return LuaValue::make_bool(v);
}

LuaValue text_or_nil(const std::string& s) {
    return s.empty() ? LuaValue() : LuaValue::make_text(s);
}

LuaValue number_or_nil(int v) {
    return v > 0 ? whole(v) : LuaValue();
}

const char* state_name(GameState state) {
    return state == GameState::Won ? "won" : state == GameState::Lost ? "lost" : "running";
}

LuaValue item_at(const ApiCall& c) {
    const TilePos tile = c.args.tile();
    for (const Game::Item& item : c.game().items())
        if (item.tile == tile) return LuaValue::make_text(item.item);
    return {};
}

LuaValue nth_grunt(const ApiCall& c) {
    const std::vector<GruntInfo> grunts = c.game().grunts();
    const int n = c.args.number(0);
    return n >= 1 && size_t(n) <= grunts.size() ? whole(grunts[size_t(n) - 1].id) : LuaValue();
}

// Reads one value of the grunt whose number is the first argument, nil when there is none.
template <typename Read>
LuaValue of_grunt(const ApiCall& c, Read read) {
    GruntInfo grunt;
    return c.game().grunt(c.args.number(0), grunt) ? read(grunt) : LuaValue();
}

LuaValue nth_selected(const ApiCall& c) {
    const std::vector<int32_t> selection = c.game().selection();
    const int n = c.args.number(0);
    return n >= 1 && size_t(n) <= selection.size() ? whole(selection[size_t(n) - 1]) : LuaValue();
}

// The player gives orders by clicking: into the middle of the tile.
template <typename Order>
LuaValue order_to_tile(const ApiCall& c, Order order) {
    const TilePos tile = c.args.tile();
    return yes_no((c.game().*order)(tile_center(tile.x), tile_center(tile.y)));
}

LuaValue center(const ApiCall& c) {
    const TilePos tile = c.args.tile();
    c.level.center_on(tile_center(tile.x), tile_center(tile.y));
    return {};
}

LuaValue show(const ApiCall& c, ModDrawing drawing) {
    if (c.drawings.size() < kMaxDrawings) c.drawings.push_back(std::move(drawing));
    return {};
}

LuaValue ui_text(const ApiCall& c) {
    ModDrawing d;
    d.x = c.args.number(0);
    d.y = c.args.number(1);
    d.text = c.args.shown_text(2);
    d.color = c.args.color(3, kWhite);
    return show(c, d);
}

LuaValue ui_rect(const ApiCall& c) {
    ModDrawing d;
    d.kind = ModDrawing::Kind::Rect;
    d.x = c.args.number(0);
    d.y = c.args.number(1);
    d.w = std::max(0, c.args.number(2));
    d.h = std::max(0, c.args.number(3));
    d.color = c.args.color(4, kWhite);
    return show(c, d);
}

LuaValue ui_grunt_text(const ApiCall& c) {
    ModDrawing d;
    d.kind = ModDrawing::Kind::GruntText;
    d.grunt_id = c.args.number(0);
    d.text = c.args.shown_text(1);
    d.color = c.args.color(2, kWhite);
    return show(c, d);
}

LuaValue ui_grunt_bar(const ApiCall& c) {
    ModDrawing d;
    d.kind = ModDrawing::Kind::GruntBar;
    d.grunt_id = c.args.number(0);
    d.w = c.args.number(1);
    d.h = c.args.number(2);
    d.color = c.args.color(3, kGreen);
    return show(c, d);
}

LuaValue ui_notice(const ApiCall& c) {
    constexpr int kUsualMs = 5000;
    c.level.set_notice(c.args.shown_text(0), c.args.given(1) ? c.args.number(1) : kUsualMs);
    return {};
}

std::vector<ApiFunction> game_functions() {
    return {
        {"game", "level", [](const ApiCall& c) { return LuaValue::make_text(c.level.path()); }},
        {"game", "name", [](const ApiCall& c) { return text_or_nil(c.level.level().name); }},
        {"game", "time", [](const ApiCall& c) { return whole(c.game().time_ms()); }},
        {"game", "state", [](const ApiCall& c) { return LuaValue::make_text(state_name(c.game().state())); }},
        {"game", "is_battle", [](const ApiCall& c) { return yes_no(c.game().is_battle()); }},
        {"game", "coins", [](const ApiCall& c) { return whole(c.game().coins()); }},
        {"game", "letters", [](const ApiCall& c) { return LuaValue::make_text(c.game().secret_letters()); }},
        {"game", "width", [](const ApiCall& c) { return whole(c.game().tiles_x()); }},
        {"game", "height", [](const ApiCall& c) { return whole(c.game().tiles_y()); }},
        {"game", "tile", [](const ApiCall& c) { return whole(c.game().tile(c.args.tile())); }},
        {"game", "item_at", item_at},
        {"game", "grunt_at", [](const ApiCall& c) { return number_or_nil(c.game().grunt_at(c.args.tile())); }},
        {"game", "put_item",
         [](const ApiCall& c) { return yes_no(c.game().mod_put_item(c.args.tile(), c.args.text(2))); }},
    };
}

std::vector<ApiFunction> grunt_functions() {
    return {
        {"grunt", "count", [](const ApiCall& c) { return whole(int64_t(c.game().grunts().size())); }},
        {"grunt", "id", nth_grunt},
        {"grunt", "team",
         [](const ApiCall& c) { return of_grunt(c, [](const GruntInfo& g) { return whole(g.team); }); }},
        {"grunt", "mine",
         [](const ApiCall& c) {
             return of_grunt(c, [&c](const GruntInfo& g) { return yes_no(g.team == c.game().local_team()); });
         }},
        {"grunt", "x",
         [](const ApiCall& c) { return of_grunt(c, [](const GruntInfo& g) { return whole(g.tile.x); }); }},
        {"grunt", "y",
         [](const ApiCall& c) { return of_grunt(c, [](const GruntInfo& g) { return whole(g.tile.y); }); }},
        {"grunt", "health",
         [](const ApiCall& c) { return of_grunt(c, [](const GruntInfo& g) { return whole(g.health); }); }},
        {"grunt", "stamina",
         [](const ApiCall& c) { return of_grunt(c, [](const GruntInfo& g) { return whole(g.stamina); }); }},
        {"grunt", "tool",
         [](const ApiCall& c) { return of_grunt(c, [](const GruntInfo& g) { return text_or_nil(g.tool); }); }},
        {"grunt", "toy",
         [](const ApiCall& c) { return of_grunt(c, [](const GruntInfo& g) { return text_or_nil(g.toy); }); }},
        {"grunt", "powerup",
         [](const ApiCall& c) { return of_grunt(c, [](const GruntInfo& g) { return text_or_nil(g.powerup); }); }},
        {"grunt", "alive",
         [](const ApiCall& c) { return of_grunt(c, [](const GruntInfo& g) { return yes_no(g.alive); }); }},
        {"grunt", "busy",
         [](const ApiCall& c) { return of_grunt(c, [](const GruntInfo& g) { return yes_no(g.busy); }); }},
        {"grunt", "set_health",
         [](const ApiCall& c) { return yes_no(c.game().mod_set_health(c.args.number(0), c.args.number(1))); }},
        {"grunt", "give_tool",
         [](const ApiCall& c) { return yes_no(c.game().mod_set_tool(c.args.number(0), c.args.text(1))); }},
        {"grunt", "give_toy",
         [](const ApiCall& c) {
             return yes_no(
                 c.game().mod_set_toy(c.args.number(0), c.args.text(1), c.args.given(2) ? c.args.number(2) : 0));
         }},
    };
}

std::vector<ApiFunction> player_functions() {
    return {
        {"player", "selected", nth_selected},
        {"player", "select",
         [](const ApiCall& c) { return yes_no(c.game().select(c.args.number(0), c.args.flag(1))); }},
        {"player", "move", [](const ApiCall& c) { return order_to_tile(c, &Game::command_move); }},
        {"player", "use", [](const ApiCall& c) { return order_to_tile(c, &Game::command_use); }},
        {"player", "toy", [](const ApiCall& c) { return order_to_tile(c, &Game::command_toy); }},
        {"player", "stop", [](const ApiCall& c) { return yes_no(c.game().stop_selection()); }},
        {"player", "center", center},
    };
}

std::vector<ApiFunction> ui_functions() {
    return {
        {"ui", "text", ui_text},
        {"ui", "rect", ui_rect},
        {"ui", "grunt_text", ui_grunt_text},
        {"ui", "grunt_bar", ui_grunt_bar},
        {"ui", "notice", ui_notice},
        {"ui", "width", [](const ApiCall& c) { return whole(c.level.play_w()); }},
        {"ui", "height", [](const ApiCall& c) { return whole(c.level.view_height()); }},
    };
}

}  // namespace

const std::vector<ApiFunction>& api_functions() {
    static const std::vector<ApiFunction> functions = [] {
        std::vector<ApiFunction> all;
        for (const auto& part : {game_functions(), grunt_functions(), player_functions(), ui_functions()})
            all.insert(all.end(), part.begin(), part.end());
        return all;
    }();
    return functions;
}

void register_api(re::LuaHost& host, ApiContext& ctx) {
    ApiContext* const context = &ctx;
    for (const ApiFunction& f : api_functions())
        host.add_function(f.table, f.name, [context, f](const std::vector<LuaValue>& values) {
            if (!context->level) return LuaValue();
            try {
                return f.call(ApiCall{*context->level, Args(values), context->drawings});
            } catch (const std::exception& ex) {
                throw std::runtime_error(std::string(f.table) + "." + f.name + ": " + ex.what());
            }
        });
}

}  // namespace gruntz::scripting
