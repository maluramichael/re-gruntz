#include "gruntz.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include <re/launcher/performance.h>
#include <re/launcher/standard.h>
#include <re/user_dir.h>

#include "core/display_ini.h"
#include "core/file.h"
#include "core/game_options.h"
#include "core/old_settings.h"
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

// The ids of the two ini files. gruntz.ini belongs to the game and has no sections, launcher.ini has one.
constexpr const char* kSettings = "settings";
constexpr const char* kOwn = "own";

// A value of an ini file under the id of its control.
Control& stored(Control& c, const char* ini, const std::string& standard) {
    c.stored(ini, std::string(ini) == kOwn ? "launcher" : "", c.id);
    return c.with_default(standard);
}

void declare_game(re::launcher::Model& model, const GameOptions& options) {
    add_standard_page(model, "game");
    add_skip_intro(model, kSettings, "", options.skip_intro).with_help("Esc or a click skips a running movie.");
    add_close_on_play(model, kSettings, "");
    stored(model.add("game", Kind::Slider, "scroll_speed", "Scroll speed"), kSettings, std::to_string(options.scroll))
        .with_range(1, GameOptions::kScrollLevels)
        .whole = true;
    stored(model.add("game", Kind::Check, "easy_mode", "Easy mode"), kSettings, options.easy_mode ? "1" : "0")
        .with_help("Questz only: half damage, no traps, no secret letters. From the next level on.");
    const char* const opponents[] = {"Opponent 1", "Opponent 2", "Opponent 3"};
    for (int i = 0; i < 3; ++i)
        stored(model.add("game", Kind::Choice, "battle_opponent" + std::to_string(i + 1), opponents[i]), kSettings,
               std::to_string(options.battle_opponent[i]))
            .with_choices({{"0", "None"}, {"1", "Easy"}, {"2", "Normal"}, {"3", "Difficult"}})
            .in_group("Battlez");
    Control& team = stored(model.add("game", Kind::Slider, "battle_max_gruntz", "Gruntz per team"), kSettings,
                           std::to_string(options.battle_max_gruntz));
    team.with_range(1, 15).in_group("Battlez");
    team.whole = true;
    add_cheats(model, kSettings, "", options.cheats)
        .with_help("Shows the tab Cheats in the in-game menu (F10), which takes you into every level.");
}

// The picture: how much of the level is visible. "0x0" (automatic) is the size of the original too.
void declare_picture_size(re::launcher::Model& model, const DisplaySettings& screen) {
    const std::string original = std::to_string(screen.width) + "x" + std::to_string(screen.height);
    Control& size = add_window_size(model, kSettings, "", screen.width, screen.height);
    size.label = "Picture size";
    size.with_choices({{original, "640x480 (original)"},
                       {"800x600", "800x600"},
                       {"1024x768", "1024x768"},
                       {"1280x720", "1280x720"},
                       {"1280x960", "1280x960"}})
        .with_help("How much of the level is visible. Or type your own: width x height.")
        .as_switch("-res")
        .passed_when([](const re::launcher::Model& m) { return m.value(kWindowSizeId) != "0x0"; })
        .with_check([](const re::launcher::Model&, const std::string& v) {
            int w = 0, h = 0;
            char rest = 0;
            const bool ok = v.empty() || v == "0x0" ||
                            (std::sscanf(v.c_str(), "%dx%d%c", &w, &h, &rest) == 2 && is_picture_size(w, h));
            return ok ? std::string() : "Picture size: width x height, 320x240 to 8192x8192.";
        });
    size.arg.none = original;
}

void declare_picture(re::launcher::Model& model) {
    const DisplaySettings screen;  // the defaults of the engine
    const bool exclusive = true;
    add_standard_page(model, "picture");
    add_window_mode(model, kSettings, "", exclusive, "windowed").choices[2].label = "Full screen (640x480)";
    stored(model.add("picture", Kind::Choice, "fullscreen", "Alt+Enter switches to"), kSettings, "borderless")
        .with_choices({{"borderless", "Borderless"}, {"exclusive", "Full screen (640x480)"}});
    add_integer_scale(model, kSettings, "", screen.integer_scale);
    add_borders(model, kSettings, "", screen.blur_borders ? "blur" : "black")
        .with_help("What fills the window beside the menus.");
    add_performance_display(model, "picture", kSettings, "");
    declare_picture_size(model, screen);
    Control& factor = stored(model.add("picture", Kind::Choice, "window_scale", "Window size"), kSettings,
                             std::to_string(screen.window_scale));
    factor.with_choices({{"1", "1x"}, {"2", "2x"}, {"3", "3x"}, {"4", "4x"}})
        .with_help("How often the picture is enlarged.")
        .as_switch("-scale");
    factor.arg.none = factor.initial;
}

void declare_sound_and_controls(re::launcher::Model& model, const GameOptions& options) {
    using re::settings::Volume;
    add_standard_page(model, "sound");
    add_volume(model, kSettings, "", Volume::Sfx, options.sound).whole = true;
    add_volume(model, kSettings, "", Volume::Voice, options.voice).whole = true;
    add_volume(model, kSettings, "", Volume::Music, options.music).whole = true;

    add_standard_page(model, "controls");
    Control& menu = add_menu_key(model, kSettings, "", "F" + std::to_string(options.menu_key))
                        .with_help("The key that opens the menu while you play, F1 to F12.");
    for (int i = 1; i <= GameOptions::kMenuKeys; ++i) menu.key_names.push_back("F" + std::to_string(i));
}

void declare_online(re::launcher::Model& model, const GameOptions& options) {
    add_standard_page(model, "online");
    model.add("online", Kind::Text, "name", "Player name").stored(kSettings, "", "player_name").as_switch("-name");
    Control& port = stored(model.add("online", Kind::Number, "port", "Port"), kOwn, "");
    port.with_range(1, 65535)
        .with_help("Empty: 28800. To host over the internet, forward this TCP port in your router.")
        .as_switch("-port");
    port.whole = true;
    stored(model.add("online", Kind::Text, "lobby_server", "Lobby server"), kSettings, options.lobby_server)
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
    stored(model.add("mods", Kind::Check, "load_mods", "Play with mods"), kSettings,
           GameOptions().load_mods ? "1" : "0")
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
    add_ini({kSettings, "gruntz.ini"});
    add_ini({kOwn, "launcher.ini"});
    if (!background()) {
        const PlayerFiles files = player_files(dir(), re::user_dir(info.id), re::data_dir(info.id, dir()));
        move_in_options(files);
        move_in_picture_size(files);
    }

    model.add("", Kind::Path, "game_dir", "Game folder")
        .with_help("The one with GRUNTZ.REZ and GRUNTZ.VRZ.")
        .stored(kOwn, "launcher", "game")
        .as_switch("-data");

    const GameOptions options;  // the defaults of the engine
    declare_game(model, options);
    declare_picture(model);
    declare_sound_and_controls(model, options);
    declare_online(model, options);
    add_match_report("online", kReportGame, REGRUNTZ_VERSION, kReportMode, kReportPage)
        .stored(kSettings, "", "match_report")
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
    const setup::FolderCheck found = setup::check_game_dir(path);
    if (found.state == setup::FolderState::Missing)
        return {false, Severity::Error, tr("No Gruntz installation here (%1 is missing).", {found.missing})};
    if (found.state == setup::FolderState::Known) return {true, Severity::Ok, tr("Found Gruntz %1.", {found.version})};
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

// A number out of range in gruntz.ini: the engine clamps it (GameOptions::clamp), so does the launcher.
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
