#include "gruntz.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include <re/launcher/performance.h>
#include <re/launcher/standard.h>
#include <re/user_dir.h>

#include "core/display_ini.h"
#include "core/file.h"
#include "core/game_options.h"
#include "core/player_files.h"
#include "game_check.h"
#include "mods/mod_set.h"

extern const unsigned char gruntz_title[], gruntz_lettering[], gruntz_spine[], gruntz_icon[];
extern const unsigned int gruntz_title_size, gruntz_lettering_size, gruntz_spine_size, gruntz_icon_size;

#ifndef REGRUNTZ_VERSION
#define REGRUNTZ_VERSION "dev"
#endif

namespace gruntz::launcher {

using namespace re::launcher;
namespace ui = re::launcher::ui;

namespace {

#ifdef _WIN32
std::wstring wide(const std::string& utf8) {
    const int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    std::wstring out(size_t(size > 0 ? size : 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &out[0], size);
    out.resize(out.size() - 1);
    return out;
}

std::string narrow(const std::wstring& w) {
    const int size = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(size_t(size > 0 ? size : 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &out[0], size, nullptr, nullptr);
    out.resize(out.size() - 1);
    return out;
}
#else
std::wstring wide(const std::string& utf8) {
    std::wstring out;
    for (size_t at = 0; at < utf8.size();) out += static_cast<wchar_t>(ui::next_utf8(utf8, &at));
    return out;
}

std::string narrow(const std::wstring& w) {
    std::string out;
    for (const wchar_t c : w) ui::append_utf8(&out, static_cast<uint32_t>(c));
    return out;
}
#endif

// The launcher and the engine run in the launcher's folder: a relative game folder counts from there.
std::string absolute(const std::string& dir, const std::string& folder) {
    const bool rooted = !folder.empty() && (folder[0] == '\\' || folder[0] == '/' || folder.find(':') == 1);
    return folder.empty() || rooted ? folder : join_path(dir, folder);
}

ui::Theme colours() {
    ui::Theme t;
    t.dark = ui::rgb(0x2B160A);  // the earth of the title screens
    t.light = ui::rgb(0xFFF3DC);
    t.main = ui::rgb(0xF28C28);  // the orange of the icon
    t.on_main = ui::rgb(0x1E1004);
    t.hot = ui::rgb(0xFFD23F);
    t.table = ui::rgb(0x1A0E07);
    t.play = ui::rgb(0xC41E24);
    t.on_play = ui::rgb(0xFFFFFF);
    return t;
}

// A value of an ini file under the id of its control. gruntz.ini and options.ini have no sections, launcher.ini has
// one.
Control& stored(Control& c, const char* ini, const std::string& standard) {
    c.stored(ini, std::string(ini) == "own" ? "launcher" : "", c.id);
    return c.with_default(standard);
}

void declare_game(re::launcher::Model& model, const GameOptions& options) {
    add_standard_page(model, "game");
    stored(model.add("game", Kind::Check, "skip_intro", "Skip the logo and intro movies"), "game",
           options.skip_intro ? "1" : "0")
        .with_help("Esc or a click skips a running movie.");
    stored(model.add("game", Kind::Slider, "scroll_speed", "Scroll speed"), "game", std::to_string(options.scroll))
        .with_range(1, GameOptions::kScrollLevels)
        .whole = true;
    stored(model.add("game", Kind::Check, "easy_mode", "Easy mode"), "game", options.easy_mode ? "1" : "0")
        .with_help("Questz only: half damage, no traps, no secret letters. From the next level on.");
    const char* const opponents[] = {"Opponent 1", "Opponent 2", "Opponent 3"};
    for (int i = 0; i < 3; ++i)
        stored(model.add("game", Kind::Choice, "battle_opponent" + std::to_string(i + 1), opponents[i]), "game",
               std::to_string(options.battle_opponent[i]))
            .with_choices({{"0", "None"}, {"1", "Easy"}, {"2", "Normal"}, {"3", "Difficult"}})
            .in_group("Battlez");
    Control& team = stored(model.add("game", Kind::Slider, "battle_max_gruntz", "Gruntz per team"), "game",
                           std::to_string(options.battle_max_gruntz));
    team.with_range(1, 15).in_group("Battlez");
    team.whole = true;
    stored(model.add("game", Kind::Check, "cheats", "Cheats"), "game", "0")
        .with_help("Shows the tab Teleporter in the in-game menu (F10), which takes you into every level.");
}

void declare_picture(re::launcher::Model& model) {
    const DisplaySettings screen;  // the defaults of the engine
    add_standard_page(model, "picture");
    stored(model.add("picture", Kind::Choice, "window", "Display"), "display", "windowed")
        .with_choices({{"windowed", "Window", "window"},
                       {"borderless", "Borderless window"},
                       {"fullscreen", "Fullscreen (640x480)"}});
    stored(model.add("picture", Kind::Choice, "fullscreen", "Alt+Enter switches to"), "display", "borderless")
        .with_choices({{"borderless", "Borderless window"}, {"exclusive", "Fullscreen (640x480)"}});
    stored(model.add("picture", Kind::Check, "integer_scale", "Sharp pixels (whole factors)"), "display",
           screen.integer_scale ? "1" : "0");
    stored(model.add("picture", Kind::Check, "borders", "Blurred borders around the menus"), "display", "")
        .with_words("blur", "black")
        .with_default(screen.blur_borders ? "blur" : "black");
    add_performance_display(model, "picture", "game", "");  // options.ini, as the F10 menu
    Control& size = stored(model.add("picture", Kind::Choice, "res", "Picture size"), "own", "");
    size.editable = true;
    size.with_choices({{"", "640x480 (original)"},
                       {"800x600", "800x600"},
                       {"1024x768", "1024x768"},
                       {"1280x720", "1280x720"},
                       {"1280x960", "1280x960"}})
        .with_help("How much of the level is visible. Or type your own: width x height.")
        .as_switch("-res")
        .with_check([](const re::launcher::Model&, const std::string& v) {
            int w = 0, h = 0;
            char rest = 0;
            const bool ok = v.empty() || (std::sscanf(v.c_str(), "%dx%d%c", &w, &h, &rest) == 2 && w >= 320 &&
                                          w <= 8192 && h >= 240 && h <= 8192);
            return ok ? std::string() : "Picture size: width x height, 320x240 to 8192x8192.";
        });
    Control& factor = stored(model.add("picture", Kind::Choice, "scale", "Window size"), "own", "1x");
    factor.with_choices({{"1x", "1x"}, {"2x", "2x"}, {"3x", "3x"}, {"4x", "4x"}})
        .with_help("How often the picture is enlarged.")
        .as_switch("-scale");
    factor.arg.none = "1x";
}

void declare_sound_and_controls(re::launcher::Model& model, const GameOptions& options) {
    add_standard_page(model, "sound");
    const struct {
        const char *key, *label;
        int standard;
    } volumes[] = {{"sound_volume", "Sound effects", options.sound},
                   {"voice_volume", "Voices", options.voice},
                   {"music_volume", "Music", options.music}};
    for (const auto& v : volumes) {
        Control& c = stored(model.add("sound", Kind::Slider, v.key, v.label), "game", std::to_string(v.standard));
        c.with_range(0, GameOptions::kSteps).whole = true;
    }

    add_standard_page(model, "controls");
    Control& menu = stored(model.add("controls", Kind::Choice, "menu_key", "In-game menu"), "game",
                           std::to_string(options.menu_key));
    for (int i = 1; i <= 12; ++i) menu.choices.push_back({std::to_string(i), "F" + std::to_string(i)});
    menu.with_help("The key that opens the menu while you play.");
}

void declare_online(re::launcher::Model& model, const GameOptions& options) {
    add_standard_page(model, "online");
    model.add("online", Kind::Text, "name", "Player name").stored("game", "", "player_name").as_switch("-name");
    Control& port = stored(model.add("online", Kind::Number, "port", "Port"), "own", "");
    port.with_range(1, 65535)
        .with_help("Empty: 28800. To host over the internet, forward this TCP port in your router.")
        .as_switch("-port");
    port.whole = true;
    stored(model.add("online", Kind::Text, "lobby_server", "Lobby server"), "game", options.lobby_server)
        .with_help("Server with the list of open games under JOIN. none: only direct addresses.")
        .with_check([](const re::launcher::Model&, const std::string& value) {
            return std::string(is_lobby_setting(value) ? "" : "Lobby server: a name like example.org:26201, or none.");
        });
    model.add("online", Kind::Check, "-host", "Open a game lobby right away").as_flag({"-host"});
    model.add("online", Kind::Text, "-join", "Join the game at this address")
        .with_help("address or address:port")
        .as_switch("-join");
    model.add("online", Kind::Message, "online_hint", "")
        .with_default("You can also leave these empty and use MULTIPLAYER in the main menu of the game.");
}

}  // namespace

Info info() {
    re::launcher::Info out{kAppId, "Gruntz", REGRUNTZ_VERSION, "GRUNTZ", {"gruntz", "re-gruntz"}, true};
    out.log_file = "gruntz.log";  // found by anvil as the engine finds it (core/player_files.h)
    return out;
}

ui::Theme theme() {
    ui::Theme t = colours();
    ui::decode_png(gruntz_title, gruntz_title_size, &t.title);
    ui::decode_png(gruntz_lettering, gruntz_lettering_size, &t.lettering);
    ui::decode_png(gruntz_spine, gruntz_spine_size, &t.spine);
    ui::decode_png(gruntz_icon, gruntz_icon_size, &t.icon);
    t.folder_hint = "Choose the folder with GRUNTZ.REZ and GRUNTZ.VRZ.";
    return t;
}

void Launcher::declare_mods() {
    add_standard_page(model, "mods");
    const std::string folder = join_path(dir(), "mods");
    use_mods(folder, kEngineVersion, kLuaApiVersion);
    stored(model.add("mods", Kind::Check, "load_mods", "Play with mods"), "game", GameOptions().load_mods ? "1" : "0")
        .with_help("Off: the game as it is on the CD. Network games never use mods.");
    model.add("mods", Kind::List, "mods", "Load order")
        .with_help("The upper one wins. Put mod folders into " + folder + ".")
        .disabled_when([](const re::launcher::Model& m) {
            return std::string(m.checked("load_mods") ? "" : "Mods are switched off.");
        });
}

std::vector<re::launcher::ModConflict> Launcher::mod_conflicts() {
    std::vector<LoadLine> lines;
    for (const re::launcher::Mod& mod : mods.list())
        if (mod.exists) lines.push_back({mod.folder, mod.enabled});
    std::vector<re::launcher::ModConflict> out;
    const ModSet set = ModSet::build(mods.dir(), lines);
    for (const ModConflict& c : set.conflicts()) out.push_back({c.file, c.winner, c.loser});
    return out;
}

void Launcher::declare() {
    texts.language = "en";  // the labels of this game have no other language yet, a mix of two reads badly
    // Beside the program, or in the user folder when that cannot be written (re::data_file, as the engine).
    // gruntz.ini comes first: the one -ini names.
    add_ini({"display", "gruntz.ini"});
    add_ini({"game", "options.ini"});
    add_ini({"own", "launcher.ini"});

    model.add("", Kind::Path, "game_dir", "Game folder")
        .with_help("The one with GRUNTZ.REZ and GRUNTZ.VRZ.")
        .stored("own", "launcher", "game")
        .as_switch("-data");

    const GameOptions options;  // the defaults of the engine
    declare_game(model, options);
    declare_picture(model);
    declare_sound_and_controls(model, options);
    declare_online(model, options);
    add_match_report("online", kReportGame, REGRUNTZ_VERSION, kReportMode, kReportPage)
        .stored("game", "", "match_report")
        .as_flag({"-matchreport"});
    declare_mods();
}

std::vector<std::string> Launcher::folder_candidates() {
    return {setup_entry("re-gruntz", "GruntzDir")};
}

FolderState Launcher::check_folder(const std::string& folder) {
    const std::string path = absolute(dir(), folder);
    FolderState base = re::launcher::Launcher::check_folder(path);
    if (!base.ok) return base;
    const setup::FolderCheck found = setup::check_game_dir(wide(path));
    if (found.state == setup::FolderState::Missing)
        return {false, Severity::Error, tr("No Gruntz installation here (%1 is missing).", {narrow(found.missing)})};
    if (found.state == setup::FolderState::Known)
        return {true, Severity::Ok, tr("Found Gruntz %1.", {narrow(found.version)})};
    return {true, Severity::Warning, tr("Gruntz found, but this version is unknown to re-gruntz. It may not work.")};
}

// Launchers before GRU-7627 kept the player name in launcher.ini: offered until the first save, then removed there.
void Launcher::loaded() {
    IniFile own(true);
    if (background() || !model.value("name").empty() || !own.load(re::data_file(info.id, dir(), "launcher.ini")))
        return;
    const std::optional<std::string> old = own.get("launcher", "name");
    if (old && !old->empty()) model.set("name", *old);
}

bool Launcher::save() {
    if (!re::launcher::Launcher::save()) return false;
    const std::string path = re::data_file(info.id, dir(), "launcher.ini");
    IniFile own(true);
    if (background() || !own.load(path)) return true;
    const std::optional<std::string> old = own.get("launcher", "name");
    if (old && !old->empty() && own.set("launcher", "name", "")) own.save(path);
    return true;
}

// A number out of range in options.ini: the engine clamps it (GameOptions::clamp), so does the launcher.
std::optional<std::string> Launcher::read_value(const Control& control, const IniFile& ini, const IniRef& ref) {
    std::optional<std::string> value = re::launcher::Launcher::read_value(control, ini, ref);
    if (value && control.kind == Kind::Path) return utf8_or_ansi(*value);
    if (!value || control.kind != Kind::Slider) return value;
    const int lowest = int(control.min), highest = int(control.max);
    return std::to_string((std::max)(lowest, (std::min)(highest, std::atoi(value->c_str()))));
}

std::vector<std::string> Launcher::arguments() {
    std::vector<std::string> out = model.arguments();
    // An unattended run ends by itself, unless -set named its own end.
    if (background() && std::find(out.begin(), out.end(), "-quit") == out.end()) out.insert(out.end(), {"-quit", "2"});
    return out;
}

}  // namespace gruntz::launcher
