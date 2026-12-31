#include "flow/internal_menu.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <optional>
#include <set>
#include <tuple>

#include "assets/rez_archive.h"
#include "core/file.h"
#include "core/log.h"
#include "flow/keys.h"
#include "frontend/font.h"
#include "gfx/surface.h"
#include "re/key_names.h"
#include "re/menu_standard.h"

namespace gruntz {

namespace {

constexpr const char* kOpponents[] = {"none", "easy", "normal", "difficult"};
constexpr const char* kModes[] = {"window", "borderless", "fullscreen"};
constexpr const char* kScaling[] = {"fit", "integer"};
constexpr const char* kBorders[] = {"blur", "black"};

std::vector<re::menu::Entry> settings_entries() {
    using re::menu::Kind;
    using re::menu::kTabControls;
    using re::menu::kTabGame;
    using re::menu::kTabPicture;
    using re::menu::kTabSaves;
    // Tab by tab in the order of re::menu::kStandardTabs.
    std::vector<re::menu::Entry> all = {
        {"skip_intro", kTabGame, Kind::Toggle, nullptr, nullptr, 1},
        {"easy_mode", kTabGame, Kind::Toggle, nullptr, nullptr, 0},
        {"opponent1", kTabGame, Kind::Choice, nullptr, nullptr, 2, 0, 3, 1, kOpponents},
        {"opponent2", kTabGame, Kind::Choice, nullptr, nullptr, 2, 0, 3, 1, kOpponents},
        {"opponent3", kTabGame, Kind::Choice, nullptr, nullptr, 2, 0, 3, 1, kOpponents},
        {"max_gruntz", kTabGame, Kind::Number, nullptr, nullptr, 8, 1, 15, 1},
        {"window", kTabPicture, Kind::Choice, nullptr, nullptr, 0, 0, 2, 1, kModes},
        {"scaling", kTabPicture, Kind::Choice, nullptr, nullptr, 1, 0, 1, 1, kScaling},
        {"borders", kTabPicture, Kind::Choice, nullptr, nullptr, 0, 0, 1, 1, kBorders},
    };
    const std::vector<re::menu::Entry> performance = re::perf::menu_entries(kTabPicture, nullptr);
    all.insert(all.end(), performance.begin(), performance.end());
    const std::vector<re::menu::Entry> volumes = re::menu::volume_entries(nullptr, {"sfx", "voice", "music"});
    all.insert(all.end(), volumes.begin(), volumes.end());
    const re::menu::Entry rest[] = {
        {"scroll", kTabControls, Kind::Number, nullptr, nullptr, 3, 1, GameOptions::kScrollLevels, 1},
        re::menu::menu_key_entry(nullptr),
        {"save", kTabSaves, Kind::Action},
        {"load", kTabSaves, Kind::Action},
    };
    all.insert(all.end(), std::begin(rest), std::end(rest));
    return all;
}

struct Label {
    const char* id;
    const char* text;
};
constexpr Label kLabels[] = {
    {"tp_area", "Area"},
    {"tp_level", "Level"},
    {"tp_go", "Teleport"},
    {"window", "Display mode"},
    {"scaling", "Scaling"},
    {"borders", "Borders"},
    {"window", "Window"},
    {"borderless", "Borderless"},
    {"fullscreen", "Fullscreen"},
    {"fit", "Fit window"},
    {"integer", "Whole pixels"},
    {"blur", "Blurred"},
    {"black", "Black"},
    {"sfx_volume", "Sound effects"},
    {"voice_volume", "Voices"},
    {"music_volume", "Music"},
    {"scroll", "Scroll speed"},
    {"menu_key", "Menu key"},
    {"skip_intro", "Skip logo and intro"},
    {"easy_mode", "Easy mode (next level)"},
    {"opponent1", "Opponent 1"},
    {"opponent2", "Opponent 2"},
    {"opponent3", "Opponent 3"},
    {"max_gruntz", "Gruntz per team"},
    {"save", "Save Game"},
    {"load", "Load Game"},
    {"performance_display", "Performance display"},
    {"performance_corner", "Display corner"},
    {"small", "Small"},
    {"detailed", "Detailed"},
    {"top_left", "Top left"},
    {"top_right", "Top right"},
    {"bottom_left", "Bottom left"},
    {"bottom_right", "Bottom right"},
    {"on", "on"},
    {"off", "off"},
};

std::string label_of(std::string_view id) {
    for (const Label& l : kLabels)
        if (id == l.id) return l.text;
    return std::string(id);
}

// Farbe front (argb) halbdurchsichtig über back (0x00RRGGBB).
std::uint32_t blend_pixel(std::uint32_t back, std::uint32_t argb) {
    const int alpha = int(argb >> 24);
    std::uint32_t out = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const int below = int((back >> shift) & 0xFF), above = int((argb >> shift) & 0xFF);
        out |= std::uint32_t((above * alpha + below * (255 - alpha)) / 255) << shift;
    }
    return out;
}

// Halbdurchsichtiges Rechteck (Menü über dem Spiel).
void fill_blend(Surface& s, const re::menu::Rect& r, std::uint32_t argb) {
    const int x0 = std::max(0, r.x), x1 = std::min(s.width(), r.x + r.w);
    for (int py = std::max(0, r.y); py < std::min(s.height(), r.y + r.h); ++py) {
        std::uint32_t* row = s.pixels() + std::size_t(py) * std::size_t(s.width());
        for (int px = x0; px < x1; ++px) row[px] = blend_pixel(row[px], argb);
    }
}

// Taste im offenen Menü: Pfeile wählen und ändern, Tab wechselt den Reiter, Enter und Leertaste wählen, Esc schließt.
std::optional<re::menu::Nav> nav_for(int k) {
    using re::menu::Nav;
    switch (k) {
        case key::Up:
            return Nav::Up;
        case key::Down:
            return Nav::Down;
        case key::kArrowLeft:
            return Nav::Left;
        case key::kArrowRight:
            return Nav::Right;
        case key::Tab:
            return Nav::NextTab;
        case key::Enter:
        case key::Space:
            return Nav::Activate;
        case key::Esc:
            return Nav::Back;
        default:
            return std::nullopt;
    }
}

// "LEVEL101" -> "Level 101", "CASINO CONFLICTZ" -> "Casino Conflictz".
std::string pretty(const std::string& upper) {
    std::string out;
    char before = ' ';
    for (const char c : upper) {
        const auto u = static_cast<unsigned char>(c);
        if (std::isdigit(u) && std::isalpha(static_cast<unsigned char>(before))) out += ' ';
        out += char(std::isalpha(static_cast<unsigned char>(before)) ? std::tolower(u) : std::toupper(u));
        before = c;
    }
    return out;
}

// Folder, name without digits, number: LEVEL9 comes before LEVEL10.
using LevelOrder = std::tuple<std::string, std::string, int>;
LevelOrder level_order(const std::string& path) {
    const std::size_t slash = path.find_last_of('/');
    const std::string stem = path.substr(slash + 1, path.size() - slash - 5);
    const std::size_t digit = stem.find_first_of("0123456789");
    return {path.substr(0, slash), stem.substr(0, digit),
            digit == std::string::npos ? 0 : std::atoi(stem.c_str() + digit)};
}

}  // namespace

std::vector<TeleportLevel> teleport_levels(const GameData& data) {
    std::set<std::pair<LevelOrder, std::string>> sorted;
    for (const std::vector<RezEntry>* files : data.file_lists()) {
        for (const RezEntry& e : *files)
            if (e.path.size() > 4 && e.path.compare(e.path.size() - 4, 4, ".WWD") == 0)
                sorted.emplace(level_order(e.path), e.path);
    }
    std::vector<TeleportLevel> levels;
    for (const auto& [order, path] : sorted) {
        // "AREA3/WORLDZ/..." is the area, "GAME/BATTLEZ/..." the folder of the maps.
        std::string folder = path.substr(0, path.find_last_of('/'));
        if (folder.compare(0, 4, "AREA") == 0)
            folder = folder.substr(0, folder.find('/'));
        else
            folder = folder.substr(folder.find_last_of('/') + 1);
        const std::size_t slash = path.find_last_of('/');
        levels.push_back({path, pretty(folder), pretty(path.substr(slash + 1, path.size() - slash - 5)), ""});
    }
    return levels;
}

InternalMenu::InternalMenu() : menu_(entries(), hooks()) {}

std::vector<re::menu::Entry> InternalMenu::entries() const {
    using re::menu::Kind;
    std::vector<re::menu::Entry> all = settings_entries();
    if (levels_.empty()) return all;
    const re::menu::Entry rows[] = {
        {"tp_area", re::menu::kTabCheats, Kind::Choice, nullptr, nullptr, 0, 0, int(area_names_.size()) - 1, 1,
         area_names_.data(), true},
        {"tp_level", re::menu::kTabCheats, Kind::Choice, nullptr, nullptr, 0, 0, int(level_names_.size()) - 1, 1,
         level_names_.data(), true},
        {"tp_go", re::menu::kTabCheats, Kind::Action, nullptr, nullptr, 0, 0, 1, 1, nullptr, true},
    };
    all.insert(all.end(), std::begin(rows), std::end(rows));
    return all;
}

void InternalMenu::set_levels(std::vector<TeleportLevel> levels) {
    levels_ = std::move(levels);
    areas_.clear();
    for (const TeleportLevel& l : levels_)
        if (areas_.empty() || areas_.back() != l.area) areas_.push_back(l.area);
    area_names_.clear();
    for (const std::string& a : areas_) area_names_.push_back(a.c_str());
    level_names_.clear();
    for (const TeleportLevel& l : levels_) level_names_.push_back(l.name.c_str());
    menu_ = re::menu::Menu(entries(), hooks());
}

// Area and level follow each other: a new area selects its first level, a level its area.
void InternalMenu::level_changed(const char* id, int value) {
    const auto at = static_cast<std::size_t>(value);
    if (std::strcmp(id, "tp_area") == 0) {
        for (std::size_t i = 0; i < levels_.size(); ++i)
            if (levels_[i].area == areas_[at]) {
                menu_.set("tp_level", int(i));
                return;
            }
    } else if (std::strcmp(id, "tp_level") == 0) {
        const auto area = std::find(areas_.begin(), areas_.end(), levels_[at].area);
        menu_.set("tp_area", int(area - areas_.begin()));
    }
}

re::menu::Hooks InternalMenu::hooks() {
    re::menu::Hooks h;
    h.label = label_of;
    h.act = [this](const char* id) {
        pending_ = std::strcmp(id, "save") == 0   ? Action::Save
                   : std::strcmp(id, "load") == 0 ? Action::Load
                                                  : Action::Teleport;
        menu_.close();
    };
    h.changed = [this](const char* id, int value) { level_changed(id, value); };
    h.key_name = re::key_name;
    // Under the rows of the teleporter the name the game shows for the chosen level.
    h.hint = [this](std::string_view id) {
        if (id == "menu_key") return std::string(menu_.capturing() ? "Press F1 to F12" : "Enter, then the new key");
        if (id.substr(0, 3) != "tp_") return std::string();
        return levels_[static_cast<std::size_t>(menu_.value("tp_level"))].title;
    };
    return h;
}

InternalMenu::~InternalMenu() = default;

bool InternalMenu::load_font(const std::string& game_dir) {
    try {
        font_ = std::make_unique<BitmapFont>(BitmapFont::load(path_join(game_dir, "TINY.FNT")));
        return true;
    } catch (const std::exception& ex) {
        log_line("Schrift für das interne Menü fehlt: %s", ex.what());
        return false;
    }
}

void InternalMenu::load_from(const GameOptions& o) {
    menu_.set_developer(o.cheats);
    menu_.set("sfx_volume", o.sound);
    menu_.set("voice_volume", o.voice);
    menu_.set("music_volume", o.music);
    menu_.set("scroll", o.scroll);
    menu_.set("menu_key", key::kFKeyBase + o.menu_key);
    menu_.set("skip_intro", o.skip_intro ? 1 : 0);
    menu_.set("easy_mode", o.easy_mode ? 1 : 0);
    menu_.set("opponent1", o.battle_opponent[0]);
    menu_.set("opponent2", o.battle_opponent[1]);
    menu_.set("opponent3", o.battle_opponent[2]);
    menu_.set("max_gruntz", o.battle_max_gruntz);
    menu_.set(re::perf::kLevelKey, int(o.performance_display));
    menu_.set(re::perf::kCornerKey, int(o.performance_corner));
    menu_.set("window", display_.mode);
    menu_.set("scaling", display_.integer_scale ? 1 : 0);
    menu_.set("borders", display_.blur_borders ? 0 : 1);
}

DisplayChoice InternalMenu::display_from_menu() const {
    DisplayChoice d;
    d.mode = menu_.value("window");
    d.integer_scale = menu_.value("scaling") != 0;
    d.blur_borders = menu_.value("borders") == 0;
    return d;
}

GameOptions InternalMenu::store_into(GameOptions o) const {
    o.sound = menu_.value("sfx_volume");
    o.voice = menu_.value("voice_volume");
    o.music = menu_.value("music_volume");
    o.scroll = menu_.value("scroll");
    o.menu_key = menu_.value("menu_key") - key::kFKeyBase;
    o.skip_intro = menu_.value("skip_intro") != 0;
    o.easy_mode = menu_.value("easy_mode") != 0;
    o.battle_opponent[0] = menu_.value("opponent1");
    o.battle_opponent[1] = menu_.value("opponent2");
    o.battle_opponent[2] = menu_.value("opponent3");
    o.battle_max_gruntz = menu_.value("max_gruntz");
    o.performance_display = re::perf::Level(menu_.value(re::perf::kLevelKey));
    o.performance_corner = re::perf::Corner(menu_.value(re::perf::kCornerKey));
    return o;
}

void InternalMenu::reload(const GameOptions& o) {
    if (menu_.is_open()) load_from(o);
}

// Übernimmt, was das Menü an Einstellungen und Darstellung geändert hat, und meldet es in r.
void InternalMenu::take_changes(GameOptions& options, Result& r) {
    const GameOptions now = store_into(options);
    if (!(now == options)) {
        options = now;
        r.options_changed = true;
    }
    const DisplayChoice shown = display_from_menu();
    if (!(shown == display_)) {
        display_ = shown;
        r.display_changed = true;
    }
}

InternalMenu::Result InternalMenu::update(const std::vector<int>& keys, GameOptions& options) {
    return update(keys, MenuPointer{}, options);
}

InternalMenu::Result InternalMenu::update(const std::vector<int>& keys, const MenuPointer& mouse,
                                          GameOptions& options) {
    Result r;
    pending_ = Action::None;
    for (const int k : keys) {
        if (menu_.capturing()) {
            // Only an F key can be the menu key. Esc leaves it as it is, any other key is not taken.
            if (k > key::kFKeyBase && k <= key::kFKeyBase + GameOptions::kMenuKeys) menu_.capture(k);
            if (k == key::Esc) menu_.nav(re::menu::Nav::Back);
            take_changes(options, r);
            continue;
        }
        if (k == key::kFKeyBase + options.menu_key) {
            if (menu_.is_open()) {
                menu_.close();
            } else {
                load_from(options);
                menu_.open();
            }
            continue;
        }
        if (!menu_.is_open()) continue;
        if (const std::optional<re::menu::Nav> n = nav_for(k)) menu_.nav(*n);
        // Eine geänderte Menütaste gilt ab dem nächsten Tastendruck.
        take_changes(options, r);
    }
    update_pointer(mouse, options, r);
    r.open = menu_.is_open();
    r.action = pending_;
    if (r.action == Action::Teleport) r.level = levels_[static_cast<std::size_t>(menu_.value("tp_level"))].path;
    return r;
}

// Maus: Klicks gelten bei einer frischen Flanke, die Maus über einer Zeile wählt sie.
void InternalMenu::update_pointer(const MenuPointer& mouse, GameOptions& options, Result& r) {
    const PointerInput& pointer = mouse.pointer;
    const bool press_left = pointer.left && !was_left_, press_right = pointer.right && !was_right_;
    const bool moved = pointer.x != last_x_ || pointer.y != last_y_;
    was_left_ = pointer.left;
    was_right_ = pointer.right;
    last_x_ = pointer.x;
    last_y_ = pointer.y;
    if (!menu_.is_open() || pointer.x < 0 || mouse.area.w <= 0 || mouse.area.h <= 0) return;
    const re::menu::Layout l = layout(mouse.area);
    const re::menu::Hit hit = re::menu::hit(l, pointer.x, pointer.y);
    if (moved && hit.area == re::menu::Hit::Area::Row) menu_.select(menu_.tab(), hit.index);
    if (!press_left && !press_right) return;
    click(hit, l, press_left, pointer.x);
    take_changes(options, r);
}

// Ein Klick auf Reiter, Zeile oder daneben. Linke Fensterhälfte senkt, rechte hebt (Schalter und Aktionen wie Enter);
// die rechte Taste senkt immer.
void InternalMenu::click(const re::menu::Hit& hit, const re::menu::Layout& l, bool left_button, int x) {
    using Area = re::menu::Hit::Area;
    if (hit.area == Area::Tab) {
        menu_.select(hit.index, 0);
    } else if (hit.area == Area::Row) {
        const std::vector<const re::menu::Entry*> rows = menu_.rows();
        if (!menu_.select(menu_.tab(), hit.index)) return;
        const re::menu::Kind kind = rows[static_cast<size_t>(hit.index)]->kind;
        const bool action = kind == re::menu::Kind::Action || kind == re::menu::Kind::Key;
        const bool up = left_button && (action || x >= l.window.x + l.window.w / 2);
        menu_.nav(up ? re::menu::Nav::Activate : re::menu::Nav::Left);
    } else if (hit.area == Area::Outside) {
        menu_.close();
    }
}

// Drawing surfaces for draw (with a target) and layout (without, needs only the text width).
re::menu::Canvas InternalMenu::canvas(Surface* target) const {
    re::menu::Canvas canvas;
    if (target) {
        canvas.fill = [target](int x, int y, int w, int h, std::uint32_t argb) {
            fill_blend(*target, {x, y, w, h}, argb);
        };
        canvas.text = [target, this](int x, int y, const std::string& text, std::uint32_t argb) {
            font_->draw(*target, x, y, text, argb & 0xFFFFFFu);
        };
    }
    canvas.text_width = [this](const std::string& text) { return font_->text_width(text); };
    return canvas;
}

// The shared style is filled by hand: Menu::style scales a virtual font, TINY.FNT has a fixed size in picture pixels.
re::menu::Style InternalMenu::style(const re::menu::Rect& area) const {
    re::menu::Style s;
    s.area = area;
    s.width = 480;
    s.line = font_->height() + 3;
    s.pad = 12;
    return s;
}

re::menu::Layout InternalMenu::layout(const re::menu::Rect& area) const {
    if (!font_) return {};
    return menu_.layout(canvas(nullptr), style(area));
}

void InternalMenu::draw(Surface& target, const re::menu::Rect& area) const {
    if (!menu_.is_open() || !font_) return;
    menu_.draw(canvas(&target), style(area));
}

}  // namespace gruntz
