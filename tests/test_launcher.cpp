// Launcher (launcher/launcher_logic.h, HANDBUCH.md Abschnitt 11, Karte 3463): Jeder Schalter der Engine und jeder
// ini-Schlüssel hat ein Bedienelement, und die gebaute Kommandozeile liest die Engine so zurück. Ohne Spieldaten.
// Nach re-nfsu tests/test_launcher.cpp.
#include <windows.h>

#include <shellapi.h>

#include <cstdlib>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "app.h"
#include "check.h"
#include "core/background.h"
#include "flow/showcase.h"
#include "launcher_logic.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

// Die Quellen liegen beim Bauen neben dem Test.
std::string repo_dir() {
    std::string p = __FILE__;
    p = p.substr(0, p.find_last_of("\\/"));
    return p.substr(0, p.find_last_of("\\/"));
}

std::string read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::set<std::string> matches(const std::string& code, const char* pattern) {
    const std::regex re(pattern);
    std::set<std::string> out;
    for (std::sregex_iterator it(code.begin(), code.end(), re), end; it != end; ++it) out.insert((*it)[1].str());
    return out;
}

const char* const kSwitchPattern = "a == \"-([a-z0-9-]+)\"";
const char* const kKeyPattern = "key == \"([a-z0-9_]+)\"";

std::set<std::string> switch_names() {
    std::set<std::string> out;
    for (const LauncherSwitch& s : launcher_switches()) out.insert(s.name);
    return out;
}

std::set<std::string> ini_key_names(const std::string& file) {
    std::set<std::string> out;
    for (const LauncherIniKey& k : launcher_ini_keys())
        if (file == k.file) out.insert(k.key);
    return out;
}

// Was in der Quelle steht, aber kein Bedienelement hat.
std::string uncovered(const std::set<std::string>& in_source, const std::set<std::string>& covered) {
    std::string out;
    for (const std::string& name : in_source)
        if (!covered.count(name)) out += " " + name;
    return out;
}

void source_files(const std::string& dir, std::vector<std::string>& out) {
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((dir + "/*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::string name = f.cFileName;
        if (name == "." || name == "..") continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            source_files(dir + "/" + name, out);
        else if (std::regex_search(name, std::regex("\\.(cpp|h|inc)$")))
            out.push_back(dir + "/" + name);
    } while (FindNextFileA(h, &f));
    FindClose(h);
}

// Zerlegt wie Windows und liest mit dem Parser der Engine. Im Hintergrundmodus, damit keine gruntz.ini mitredet.
Options parse_command_line(const std::wstring& arguments) {
    int argc = 0;
    wchar_t** wide = CommandLineToArgvW((L"gruntz.exe " + arguments).c_str(), &argc);
    std::vector<std::string> parts;
    for (int i = 0; i < argc; ++i) {
        parts.emplace_back();
        for (const wchar_t* c = wide[i]; *c; ++c) parts.back() += static_cast<char>(*c);  // Testwerte sind ASCII
    }
    LocalFree(wide);  // NOLINT(bugprone-multi-level-implicit-pointer-conversion): LocalFree nimmt void*
    std::vector<char*> argv;
    argv.reserve(parts.size());
    for (std::string& p : parts) argv.push_back(&p[0]);
    const char* before = std::getenv("GRUNTZ_BACKGROUND");
    const std::string saved = before ? before : "";
    set_background_mode();
    const Options o = parse_options(int(argv.size()), argv.data());
    _putenv_s("GRUNTZ_BACKGROUND", saved.c_str());
    return o;
}

}  // namespace

GRUNTZ_TEST(launcher_covers_every_switch_and_ini_key) {
    const std::string root = repo_dir();
    const std::string options = read_file(root + "/app/options.cpp");
    const std::set<std::string> switches = matches(options, kSwitchPattern);
    check(switches.size() >= 25, "Schalter in app/options.cpp gefunden: " + std::to_string(switches.size()));
    check(uncovered(switches, switch_names()).empty(),
          "jeder Schalter hat ein Bedienelement im Launcher" + uncovered(switches, switch_names()));
    check(uncovered(switch_names(), switches).empty() && switch_names().size() == launcher_switches().size(),
          "der Launcher kennt keinen Schalter zu viel" + uncovered(switch_names(), switches));

    const std::set<std::string> display = matches(read_file(root + "/engine/core/display_ini.cpp"), kKeyPattern);
    const std::set<std::string> game = matches(read_file(root + "/engine/core/game_options.cpp"), kKeyPattern);
    check(display.size() >= 4 && game.size() >= 8, "ini-Schlüssel gefunden");
    check(display == ini_key_names("gruntz.ini"),
          "gruntz.ini: Schlüssel und Bedienelemente passen" + uncovered(display, ini_key_names("gruntz.ini")));
    check(game == ini_key_names("options.ini"),
          "options.ini: Schlüssel und Bedienelemente passen" + uncovered(game, ini_key_names("options.ini")));

    // Gegenprobe: ein neuer Schalter und ein neuer Schlüssel ohne Bedienelement fallen auf.
    const std::set<std::string> more = matches(options + "\n else if (a == \"-neu\")", kSwitchPattern);
    check(uncovered(more, switch_names()) == " neu", "Gegenprobe: neuer Schalter macht den Lauf rot");
    check(uncovered(matches("if (key == \"neu\")", kKeyPattern), ini_key_names("options.ini")) == " neu",
          "Gegenprobe: neuer ini-Schlüssel macht den Lauf rot");

    // Jede Lesestelle ist bekannt. Ausnahmen: savegame.txt (save_game.cpp) ist ein Spielstand, progress.ini
    // (session.cpp) der Stand der freigeschalteten Level; beides stellt niemand ein. launcher.ini liest nur
    // app/options.cpp, und nur den Spielordner, den der Launcher dort gemerkt hat (Start ohne -data).
    const std::set<std::string> known_readers = {"engine/core/display_ini.cpp", "engine/core/game_options.cpp",
                                                 "engine/flow/save_game.cpp", "engine/flow/session.cpp"};
    const std::set<std::string> known_files = {"gruntz", "launcher", "options", "progress"};
    std::vector<std::string> files;
    source_files(root + "/engine", files);
    source_files(root + "/app", files);
    check(files.size() > 50, "Quellen gefunden: " + std::to_string(files.size()));
    std::string readers, ini_files;
    for (const std::string& path : files) {
        const std::string code = read_file(path), name = path.substr(root.size() + 1);
        if (!matches(code, kKeyPattern).empty() && !known_readers.count(name)) readers += " " + name;
        ini_files += uncovered(matches(code, "\"([A-Za-z0-9_-]+)\\.ini\""), known_files);
    }
    check(readers.empty(), "keine unbekannte Lesestelle für Schlüssel" + readers);
    check(ini_files.empty(), "keine unbekannte ini-Datei" + ini_files);

    // Die genannten Bedienelemente stehen im Dialog.
    const std::string rc = read_file(root + "/launcher/launcher.rc");
    std::string missing;
    for (const LauncherSwitch& s : launcher_switches())
        if (rc.find(std::string(s.control_name) + ",") == std::string::npos)
            missing += " " + std::string(s.control_name);
    for (const LauncherIniKey& k : launcher_ini_keys())
        if (rc.find(std::string(k.control_name) + ",") == std::string::npos)
            missing += " " + std::string(k.control_name);
    check(missing.empty(), "alle Bedienelemente stehen in launcher.rc" + missing);
}

GRUNTZ_TEST(launcher_command_line_reaches_the_engine) {
    // Ohne geänderte Felder (die Auswahlfelder stehen auf 1x) dieselbe Zeile wie bisher.
    check(engine_arguments(L"C:\\Games\\Gruntz", {}) == L"-data \"C:\\Games\\Gruntz\"", "Normalstart: nur -data");
    check(engine_arguments(L"D:\\", {{"speed", L"1x"}, {"scale", L"1x"}}) == L"-data \"D:\\.\"",
          "Normalstart mit Vorgaben und Backslash am Ende");

    const SwitchValues v = {
        {"res", L"1024x768"},
        {"scale", L"3x"},
        {"speed", L"16x"},
        {"level", L"GAME/BATTLEZ/RUMBLE IN THE ROCKZ"},
        {"solve", L"1"},
        {"showcase", L"1"},
        {"showcase-window", L"10,20,640,480"},
        {"showcase-speed", L"max"},
        {"showcase-sound", L"1"},
        {"showcase-hold", L"1"},
        {"showcase-record", L"video.mp4"},
        {"autopilot-from", L"T3"},
        {"autopilot-to", L"12"},
        {"menu", L"main:SINGLEPLAYER"},
        {"cam", L"120, -40"},
        {"quit", L"12,5"},
        {"shot", L"C:\\Mit Leerzeichen\\bild.bmp"},
        {"shot-at", L"7"},
        {"script", L"t=7000:grunt 1; +300:quit"},
        {"record", L"C:\\Stand\\"},
        {"replay", L"alt.txt"},
        {"music", L"a b.xmi"},
        {"sound", L"klick.wav"},
        {"headless", L"1"},
        {"background", L"1"},
        {"grunts", L"1"},
        {"grunt-gallery", L"1"},
        {"name", L"Zed Two"},
        {"port", L"28801"},
        {"host", L"1"},
        {"join", L"192.0.2.20:28801"},
    };
    check(check_switches(v).empty(), "alle Werte gültig");
    DisplaySettings display;
    display.mode = "borderless";
    display.integer_scale = false;
    display.blur_borders = false;
    GameOptions game;
    game.skip_intro = true;
    const std::wstring data = L"C:\\Spiele\\Gruntz 1999\\";
    const std::wstring line = engine_arguments(data, v, &display, &game);
    const Options o = parse_command_line(line);
    check(o.data_dir == "C:\\Spiele\\Gruntz 1999\\.", "-data mit Leerzeichen und Backslash am Ende: " + o.data_dir);
    check(o.mode == "borderless" && !o.integer_scale && !o.blur_borders && o.skip_intro == 1,
          "-mode, -integer, -borders, -skipintro");
    check(o.width == 1024 && o.height == 768 && o.scale == 3 && o.speed == 16, "-res, -scale, -speed");
    check(o.level == "GAME/BATTLEZ/RUMBLE IN THE ROCKZ" && o.solve, "-level, -solve");
    check(o.showcase && o.showcase_window == "10,20,640,480" && o.showcase_speed == kShowcaseUnlocked &&
              o.showcase_sound && o.showcase_hold,
          "-showcase, -showcase-window, -showcase-speed, -showcase-sound, -showcase-hold");
    check(o.record_path == "video.mp4" && o.record_speed == 1.0, "-showcase-record, -showcase-speed max");
    check(o.autopilot_from == "T3" && o.autopilot_to == "12", "-autopilot-from, -autopilot-to");
    check(parse_command_line(L"gruntz.exe -showcase-record v.mp4 -showcase-speed 6,5").record_speed == 6.5,
          "-showcase-speed 6,5 für das Video");
    check(o.menu && o.menu_target == "main:SINGLEPLAYER", "-menu");
    check(o.cam_set && o.cam_x == 120 && o.cam_y == -40, "-cam");
    check(o.quit_after == 12.5 && o.shot_at == 7, "-quit mit Komma, -shot-at");
    check(o.shot_path == "C:\\Mit Leerzeichen\\bild.bmp" && o.script == "t=7000:grunt 1; +300:quit", "-shot, -script");
    check(o.record == "C:\\Stand\\" && o.replay == "alt.txt", "-record, -replay: " + o.record);
    check(o.music == "a b.xmi" && o.sound == "klick.wav", "-music, -sound");
    check(o.headless && o.preview_grunts && o.grunt_gallery, "-headless, -grunts, -grunt-gallery");
    check(o.name == "Zed Two" && o.port == 28801 && o.host && o.join == "192.0.2.20:28801",
          "-name, -port, -host, -join");

    game.skip_intro = false;
    display.integer_scale = true;
    display.blur_borders = true;
    const std::wstring other = engine_arguments(data, {}, &display, &game);
    const Options i = parse_command_line(other);
    check(i.skip_intro == 0 && i.integer_scale && i.blur_borders, "-intro, -integer 1, -borders blur");

    // Zusammen kommt jeder Schalter der Tabelle vor.
    const std::wstring all = L" " + line + L" " + other + L" ";
    std::string absent;
    for (const LauncherSwitch& s : launcher_switches()) {
        const std::string name = s.name;
        if (all.find(L" -" + std::wstring(name.begin(), name.end()) + L" ") == std::wstring::npos) absent += " " + name;
    }
    check(absent.empty(), "der Test setzt jeden Schalter" + absent);

    check(engine_arguments(L"x", {{"solve", L"1"}}) == L"-data \"x\"", "-solve ohne Level oder Aufnahme bleibt weg");
    for (const SwitchValues& bad : std::vector<SwitchValues>{{{"speed", L"0"}},
                                                             {{"scale", L"two"}},
                                                             {{"res", L"640"}},
                                                             {{"cam", L"5"}},
                                                             {{"quit", L"bald"}},
                                                             {{"menu", L"-shot"}},
                                                             {{"shot", L"a\"b.bmp"}},
                                                             {{"port", L"0"}},
                                                             {{"port", L"70000"}},
                                                             {{"join", L"a\"b"}}})
        check(!check_switches(bad).empty() && engine_arguments(L"x", bad) == L"-data \"x\"",
              "abgelehnt: -" + std::string(bad.begin()->first));
}

// Jede Auswahlliste des Reiters Game schreibt genau ihren Schlüssel in options.ini.
GRUNTZ_TEST(launcher_option_lists_write_their_keys) {
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    const std::string ini = std::string(tmp) + "re-gruntz-launcher-options-test.ini";
    for (const LauncherOptionList& list : launcher_option_lists()) {
        GameOptions o;
        list.value(o) = list.first;
        write_game_options(ini, o);
        const bool low =
            read_file(ini).find(std::string(list.key) + " = " + std::to_string(list.first)) != std::string::npos;
        // Der höchste Eintrag überlebt clamp beim Lesen.
        list.value(o) = list.first + list.count - 1;
        write_game_options(ini, o);
        GameOptions back;
        read_game_options(ini, back);
        check(low && list.value(back) == list.first + list.count - 1, std::string(list.key) + ": " +
                                                                          std::to_string(list.first) + " bis " +
                                                                          std::to_string(list.first + list.count - 1));
    }
    DeleteFileA(ini.c_str());
}
