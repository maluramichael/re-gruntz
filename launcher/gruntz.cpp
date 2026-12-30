#include "gruntz.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>

#include <re/launcher/performance.h>

#include "core/display_ini.h"
#include "core/game_options.h"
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

constexpr bool kDeveloperPage = true;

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

// "4" and "4x" are the same speed.
bool whole_number(std::string v, long lowest, long highest) {
    if (!v.empty() && (v.back() == 'x' || v.back() == 'X')) v.pop_back();
    char* end = nullptr;
    const long n = std::strtol(v.c_str(), &end, 10);
    return !v.empty() && !*end && n >= lowest && n <= highest;
}

std::vector<std::string> words(const std::string& v) {
    std::vector<std::string> out(1);
    for (const char c : v) {
        if (c != ' ' && c != '\t' && c != ',')
            out.back() += c;
        else if (!out.back().empty())
            out.emplace_back();
    }
    if (out.back().empty()) out.pop_back();
    return out;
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

// The display and intro settings reach a run that leaves the ini files alone only as switches.
bool pass_switches(const re::launcher::Model& m) {
    return m.checked("pass_switches");
}

// The controls of the Workshop page, for one start: passed to the game, never stored. The id is the switch.
struct Once {
    re::launcher::Model& model;
    const char* group;

    Control& operator()(Kind kind, const char* name, const char* label) const {
        Control& c = model.add("workshop", kind, name, label);
        c.in_group(group);
        if (kind == Kind::Check)
            c.as_flag({name});
        else
            c.as_switch(name);
        return c;
    }
    void file(const char* name, const char* label, PathKind kind, const char* filter) const {
        Control& c = (*this)(Kind::Path, name, label);
        c.path_kind = kind;
        c.filter = filter;
    }
};

std::function<std::string(const re::launcher::Model&, const std::string&)> above_zero(const char* label) {
    return [label](const re::launcher::Model&, const std::string& v) {
        return v.empty() || std::atof(v.c_str()) > 0 ? std::string() : std::string(label) + ": more than 0.";
    };
}

void declare_game(re::launcher::Model& model, const GameOptions& options) {
    model.add_page("game", "Game");
    stored(model.add("game", Kind::Check, "skip_intro", "Skip the logo and intro movies"), "game",
           options.skip_intro ? "1" : "0")
        .with_help("Esc or a click skips a running movie.")
        .as_flag({"-skipintro"}, {"-intro"})
        .passed_when(pass_switches);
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
}

void declare_picture(re::launcher::Model& model) {
    const DisplaySettings screen;  // the defaults of the engine
    model.add_page("picture", "Picture");
    stored(model.add("picture", Kind::Choice, "window", "Display"), "display", "windowed")
        .with_choices({{"windowed", "Window", "window"},
                       {"borderless", "Borderless window"},
                       {"fullscreen", "Fullscreen (640x480)"}})
        .as_switch("-mode")
        .passed_when(pass_switches);
    stored(model.add("picture", Kind::Choice, "fullscreen", "Alt+Enter switches to"), "display", "borderless")
        .with_choices({{"borderless", "Borderless window"}, {"exclusive", "Fullscreen (640x480)"}});
    stored(model.add("picture", Kind::Check, "integer_scale", "Sharp pixels (whole factors)"), "display",
           screen.integer_scale ? "1" : "0")
        .as_flag({"-integer", "1"}, {"-integer", "0"})
        .passed_when(pass_switches);
    stored(model.add("picture", Kind::Check, "borders", "Blurred borders around the menus"), "display", "")
        .with_words("blur", "black")
        .with_default(screen.blur_borders ? "blur" : "black")
        .as_flag({"-borders", "blur"}, {"-borders", "black"})
        .passed_when(pass_switches);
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
    model.add_page("sound", "Sound");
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

    model.add_page("controls", "Controls");
    Control& menu = stored(model.add("controls", Kind::Choice, "menu_key", "In-game menu"), "game",
                           std::to_string(options.menu_key));
    for (int i = 1; i <= 12; ++i) menu.choices.push_back({std::to_string(i), "F" + std::to_string(i)});
    menu.with_help("The key that opens the menu while you play.");
}

void declare_online(re::launcher::Model& model, const GameOptions& options) {
    model.add_page("online", "Online");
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
        })
        .as_switch("-lobby")
        .passed_when(pass_switches);
    model.add("online", Kind::Check, "-host", "Open a game lobby right away").as_flag({"-host"});
    model.add("online", Kind::Text, "-join", "Join the game at this address")
        .with_help("address or address:port")
        .as_switch("-join");
    model.add("online", Kind::Message, "online_hint", "")
        .with_default("You can also leave these empty and use MULTIPLAYER in the main menu of the game.");
}

void declare_testing(re::launcher::Model& model) {
    stored(model.add("workshop", Kind::Check, "cheats", "Teleporter for testers"), "game", "0")
        .with_help("Adds the tab Teleporter to the in-game menu (F10): jump into any level.")
        .in_group("Testing");
}

void declare_one_start(const Once& once) {
    Control& speed = once(Kind::Choice, "-speed", "Game speed");
    speed.editable = true;
    speed.with_choices({{"1x", "1x"}, {"2x", "2x"}, {"4x", "4x"}, {"8x", "8x"}, {"16x", "16x"}})
        .with_default("1x")
        .with_help("Above 1x the game is silent. Or type 1 to 1000.")
        .with_check([](const re::launcher::Model&, const std::string& v) {
            return v.empty() || whole_number(v, 1, 1000) ? std::string() : "Game speed: 1 to 1000.";
        });
    speed.arg.none = "1x";
    once(Kind::Text, "-level", "Start level").with_help("Level number or archive path, _ for spaces.");
    Control& page = once(Kind::Choice, "-menu", "Menu page");
    page.editable = true;
    for (const char* target :
         {"",        "attract", "main",    "single",      "questz", "training", "area1",   "area2",
          "area3",   "area4",   "area5",   "area6",       "area7",  "area8",    "multi",   "moviez",
          "options", "custom",  "battlez", "battlesetup", "help",   "credits",  "loading", "booty"})
        page.choices.push_back({target, *target ? target : "none"});
    page.with_help("Or type target:BUTTON.").with_check([](const re::launcher::Model&, const std::string& v) {
        return v.empty() || v[0] != '-' ? std::string() : "Menu page: must not start with a minus.";
    });
    once(Kind::Text, "-cam", "Camera x y")
        .with_help("Two numbers, used with a start level.")
        .with_check([](const re::launcher::Model&, const std::string& v) {
            const std::vector<std::string> xy = words(v);
            const auto number = [](const std::string& s) {
                char* end = nullptr;
                std::strtol(s.c_str(), &end, 10);
                return !*end;
            };
            return v.empty() || (xy.size() == 2 && number(xy[0]) && number(xy[1])) ? std::string()
                                                                                   : "Camera: two numbers, x y.";
        });
    once(Kind::Text, "-mods", "Mods folder")
        .with_help("Mods of this folder instead of mods/, also in a hidden run. none: without mods.");
    once(Kind::Check, "-solve", "Autopilot wins the level").disabled_when([](const re::launcher::Model& m) {
        return m.value("-level").empty() && m.value("-replay").empty() ? "Needs a start level or a replay file." : "";
    });
    once(Kind::Check, "-headless", "Hidden and fast");
    once(Kind::Check, "-background", "Background").with_help("No focus, no sound, the ini files are left alone.");
    once(Kind::Number, "-quit", "Quit after seconds")
        .with_range(0, 1000000)
        .with_check(above_zero("Quit after seconds"));
}

void declare_scripts(const Once& once) {
    once.file("-shot", "Screenshot", PathKind::SaveFile, "Picture|*.bmp");
    once(Kind::Number, "-shot-at", "Screenshot at second")
        .with_range(0, 1000000)
        .with_help("Empty: 3.")
        .with_check(above_zero("Screenshot at second"));
    once(Kind::Text, "-script", "Input script");
    once.file("-record", "Record to file", PathKind::SaveFile, "All files|*.*");
    once.file("-replay", "Replay file", PathKind::OpenFile, "All files|*.*");
    once(Kind::Text, "-music", "Music preview").with_help("Name of an XMI piece.");
    once(Kind::Text, "-sound", "Sound preview").with_help("Name of a WAV sound.");
    once(Kind::Check, "-grunts", "Grunt preview");
    once(Kind::Check, "-grunt-gallery", "Grunt gallery");
    once.model.add("workshop", Kind::Check, "pass_switches", "Pass display and intro settings as switches")
        .in_group(once.group)
        .with_help("For runs that leave the ini files alone.");
}

void declare_autopilot(const Once& once) {
    once(Kind::Check, "-showcase", "Watch it play the whole campaign");
    once(Kind::Text, "-showcase-window", "Window").with_help("x,y,w,h in real pixels.");
    once(Kind::Text, "-showcase-speed", "Speed").with_help("1 to 128 or max; for a video also 6,5.");
    once(Kind::Text, "-autopilot-from", "From").with_help("T1 to T4 or 1 to 32.");
    once(Kind::Text, "-autopilot-to", "To").with_help("T1 to T4 or 1 to 32.");
    once.file("-showcase-record", "Save as video", PathKind::SaveFile, "Video|*.mp4");
    once(Kind::Check, "-showcase-sound", "Sound on (original speed only)");
    once(Kind::Check, "-showcase-nomusic", "No music").with_help("Effects and voices stay, films are silent.");
    once(Kind::Check, "-showcase-hold", "Keep the window open at the end");
    once.model.add("workshop", Kind::Message, "showcase_hint", "")
        .in_group(once.group)
        .with_default(
            "The window never takes the focus or goes full screen and leaves your settings alone. Click "
            "into it to use Esc, + and - (speed). Levels without a route are skipped. A video needs ffmpeg "
            "in PATH.");
}

}  // namespace

Info info() {
    return {"re-gruntz", "Gruntz", REGRUNTZ_VERSION, "GRUNTZ", {"gruntz", "re-gruntz"}, true};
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
    model.add_page("mods", "Mods");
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
    // The engine reads all three beside its exe only. gruntz.ini comes first: the one -ini names.
    IniSpec display{"display", "gruntz.ini"};
    display.beside_only = true;
    IniSpec game{"game", "options.ini"};
    game.beside_only = true;
    IniSpec own{"own", "launcher.ini"};
    own.beside_only = true;
    own.ansi = true;  // the engine reads the folder from it with the functions of Windows
    add_ini(display);
    add_ini(game);
    add_ini(own);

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

    model.add_page("workshop", "Workshop", kDeveloperPage);
    declare_testing(model);
    declare_one_start({model, "For one start"});
    declare_scripts({model, "Pictures, scripts and tests"});
    declare_autopilot({model, "Autopilot"});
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
    if (background() || !model.value("name").empty() || !own.load(join_path(dir(), "launcher.ini"))) return;
    const std::optional<std::string> old = own.get("launcher", "name");
    if (old && !old->empty()) model.set("name", *old);
}

bool Launcher::save() {
    if (!re::launcher::Launcher::save()) return false;
    const std::string path = join_path(dir(), "launcher.ini");
    IniFile own(true);
    if (background() || !own.load(path)) return true;
    const std::optional<std::string> old = own.get("launcher", "name");
    if (old && !old->empty() && own.set("launcher", "name", "")) own.save(path);
    return true;
}

// A number out of range in options.ini: the engine clamps it (GameOptions::clamp), so does the launcher.
std::optional<std::string> Launcher::read_value(const Control& control, const IniFile& ini, const IniRef& ref) {
    std::optional<std::string> value = re::launcher::Launcher::read_value(control, ini, ref);
    if (!value || control.kind != Kind::Slider) return value;
    const int lowest = int(control.min), highest = int(control.max);
    return std::to_string((std::max)(lowest, (std::min)(highest, std::atoi(value->c_str()))));
}

std::vector<std::string> Launcher::arguments() {
    std::vector<std::string> out = model.arguments();
    // -cam takes two arguments, the field holds both.
    const auto cam = std::find(out.begin(), out.end(), "-cam");
    if (cam != out.end() && cam + 1 != out.end()) {
        const std::vector<std::string> xy = words(*(cam + 1));
        if (xy.size() == 2) {
            *(cam + 1) = xy[0];
            out.insert(cam + 2, xy[1]);
        }
    }
    // An unattended run ends by itself.
    if (background() && std::find(out.begin(), out.end(), "-quit") == out.end()) out.insert(out.end(), {"-quit", "2"});
    return out;
}

}  // namespace gruntz::launcher
