// The setup for Windows from the outside (setup/setup.cpp, docs/installer.md): silent runs of re-gruntz-setup.exe,
// which tools/build.py puts beside the test. With /testroot everything lands in the temporary folder, nothing in the
// profile of the user. The window and the steps of an installation have their tests in anvil. The check of the game
// folder: test_game_check.cpp.
#include <windows.h>

#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "core/wide_win32.h"
#include "game_check.h"
#include "mods_fixture.h"
#include "re/clock.h"
#include "re/file.h"
#include "re/launcher/system.h"
#include "re/setup.h"

using namespace gruntz::test;
using gruntz::setup::find_movie_source;
using re::file_exists;
using re::join_path;

namespace {

constexpr const char* kInstalled[] = {"re-gruntz.exe",   "re-gruntz-launcher.exe", "LICENSE.txt",        "NOTICE.txt",
                                      "THIRD_PARTY.txt", "OFL-Archivo.txt",        "re-gruntz-setup.exe"};
constexpr bool kFiles = false, kFolders = true;  // list_dir
constexpr bool kOfTheUser = false;               // registry_value
constexpr bool kOverwrite = true;                // copy_file
constexpr int kTimeLimitMs = 300000;             // a child gets little time on a busy machine

std::string built(const char* name) {
    return join_path(re::executable_dir(), name);
}

void set_attributes(const std::string& path, DWORD attributes) {
    SetFileAttributesW(gruntz::wide(path).c_str(), attributes);
}

// A game folder of an unknown version, a folder that stands for the CD and a test root, in folders with umlauts.
struct Bench {
    std::string base, root, game, cd, film, exe;
    re::setup::Places places;

    explicit Bench(const std::string& name)
        : base(join_path(join_path(re::launcher::env_value("TEMP"), "setup f\xc3\xbcr Gr\xc3\xbctzi"), name)),
          root(join_path(base, "root")),
          game(join_path(base, "Spiele \xc3\xa4")),
          cd(join_path(base, "CD \xc3\x96")),
          film(join_path(cd, "MOVIEZ\\GRUNTZ.FEC")),
          exe(built("re-gruntz-setup.exe")) {
        re::setup::Spec spec;
        spec.name = spec.menu_folder = "re-gruntz";
        places = places_for(spec, "", root);
        clear();
        write_text(join_path(game, "GRUNTZ.REZ"), "archive");
        write_text(join_path(game, "GRUNTZ.VRZ"), "voices");
        write_text(film, "a film");
        set_attributes(film, FILE_ATTRIBUTE_READONLY);
    }
    ~Bench() {
        run({"/S", "/uninstall"});  // takes its registry key away
        clear();
    }
    Bench(const Bench&) = delete;
    Bench& operator=(const Bench&) = delete;
    Bench(Bench&&) = delete;
    Bench& operator=(Bench&&) = delete;

    void clear() const {
        set_attributes(film, FILE_ATTRIBUTE_NORMAL);
        re::make_dirs(base);
        remove_files(base);
    }

    int run(std::vector<std::string> args) const {
        args.insert(args.end(), {"/testroot", root});
        re::launcher::Run start;
        start.exe = exe;
        start.args = std::move(args);
        start.wait = true;
        start.timeout_ms = kTimeLimitMs;
        return re::launcher::run(start).exit_code;
    }

    std::string in_dir(const std::string& name) const { return join_path(places.install_dir, name); }
    std::string value(const std::string& name) const {
        return re::launcher::registry_value(kOfTheUser, places.apps_key, name);
    }
};

void check_text(const std::string& got, const std::string& want, const std::string& what) {
    check(got == want, what + " (\"" + got + "\", wanted \"" + want + "\")");
}

// A shortcut keeps its arguments as UTF-16.
bool link_says(const std::string& link, const std::string& text) {
    if (!file_exists(link)) return false;
    const std::wstring wanted = gruntz::wide(text);
    return read_text(link).find(std::string(reinterpret_cast<const char*>(wanted.data()),
                                            wanted.size() * sizeof(wchar_t))) != std::string::npos;
}

void check_installed(const Bench& bench) {
    for (const char* name : kInstalled) check(file_exists(bench.in_dir(name)), std::string("installed: ") + name);
    check(read_text(bench.in_dir("re-gruntz.exe")) == read_text(built("gruntz.exe")), "the engine of this build");
    check_text(bench.value("GruntzDir"), bench.game, "GruntzDir");
    check_text(bench.value("InstallLocation"), bench.places.install_dir, "install folder");
    check(re::list_dir(bench.places.menu_dir, kFiles) ==
              std::vector<std::string>{"re-gruntz (direct).lnk", "re-gruntz.lnk"},
          "two links in the Start menu");
    check(link_says(join_path(bench.places.menu_dir, "re-gruntz (direct).lnk"), "-data \"" + bench.game + "\""),
          "the direct link passes the game folder");
}

// What a setup up to 0.11.0 left behind, with files of the player beside it.
void lay_out_old_installation(const Bench& bench) {
    for (const char* name : kInstalled) write_text(bench.in_dir(name), "old");
    write_text(bench.in_dir("MOVIEZ\\GRUNTZ.FEC"), "old film");
    set_attributes(bench.in_dir("MOVIEZ\\GRUNTZ.FEC"), FILE_ATTRIBUTE_READONLY);
    for (const char* name : {"re-gruntz.lnk", "re-gruntz (direct).lnk"})
        write_text(join_path(bench.places.menu_dir, name), "old");
    const std::string setup = "\"" + bench.in_dir("re-gruntz-setup.exe") + "\"";
    HKEY key = nullptr;
    RegCreateKeyExW(HKEY_CURRENT_USER, gruntz::wide(bench.places.apps_key).c_str(), 0, nullptr, 0, KEY_WRITE, nullptr,
                    &key, nullptr);
    const std::pair<const char*, std::string> values[] = {{"DisplayName", "re-gruntz"},
                                                          {"DisplayVersion", "0.9.0"},
                                                          {"DisplayIcon", bench.in_dir("re-gruntz.exe")},
                                                          {"InstallLocation", bench.places.install_dir},
                                                          {"UninstallString", setup + " /uninstall"},
                                                          {"QuietUninstallString", setup + " /S /uninstall"},
                                                          {"GruntzDir", bench.game}};
    for (const auto& [name, text] : values) {
        const std::wstring wide_text = gruntz::wide(text);
        RegSetValueExW(key, gruntz::wide(name).c_str(), 0, REG_SZ, reinterpret_cast<const BYTE*>(wide_text.c_str()),
                       DWORD(wide_text.size() + 1) * DWORD{sizeof(wchar_t)});
    }
    RegCloseKey(key);
}

constexpr std::pair<const char*, const char*> kOfThePlayer[] = {{"gruntz.ini", "[display]\r\nscale=2\r\n"},
                                                                {"launcher.ini", "[launcher]\r\n"},
                                                                {"savegame.txt", "a saved game"},
                                                                {"mods\\mine\\mod.ini", "a mod"}};

void check_player_files(const Bench& bench, const std::string& when) {
    for (const auto& [name, text] : kOfThePlayer) {
        const std::string path = bench.in_dir(name);
        check(file_exists(path) && read_text(path) == text, std::string(name) + " is kept " + when);
    }
}

}  // namespace

GRUNTZ_TEST(setup_quiet_exit_codes) {
    const Bench bench("codes");
    check(bench.run({"/S"}) == 3, "no /game: 3");
    check(bench.run({"/S", "/game", bench.cd}) == 3, "a folder without the game: 3");
    check(bench.run({"/S", "/game", bench.game}) == 2, "an unknown version: 2");
    check(!re::dir_exists(bench.root), "nothing was installed");
    check(bench.run({"/S", "/game", bench.game, "/force", "/dir"}) == 1, "a switch without its value: 1");
    check(bench.run({"/S", "/game", bench.game, "/force", "/movies", bench.cd}) == 0, "with /force: 0");
    check(bench.run({"/S", "/uninstall"}) == 0, "/uninstall: 0");
}

GRUNTZ_TEST(setup_installs_and_uninstalls) {
    Bench bench("install");
    // The setup itself lies in a folder with an umlaut too.
    const std::string own = join_path(bench.cd, "re-gruntz-setup.exe");
    check(re::copy_file(bench.exe, own, kOverwrite), "copy of the setup");
    bench.exe = own;
    const std::string dir = join_path(bench.root, "Zubeh\xc3\xb6r"), film = join_path(dir, "MOVIEZ\\GRUNTZ.FEC");
    bench.places.install_dir = dir;
    check(bench.run({"/S", "/game", bench.game, "/dir", dir, "/force", "/desktop", "/movies", bench.cd}) == 0,
          "installs");
    check_installed(bench);
    check(file_exists(join_path(bench.places.desktop_dir, "re-gruntz.lnk")), "link on the desktop");
    check(file_exists(film) && read_text(film) == "a film", "the film of /movies");
    check(!(GetFileAttributesW(gruntz::wide(film).c_str()) & FILE_ATTRIBUTE_READONLY), "is not read-only as on the CD");
    for (const char* name : {"LICENSE.txt", "NOTICE.txt", "THIRD_PARTY.txt", "OFL-Archivo.txt"})
        check(re::file_size(bench.in_dir(name)) > 100, std::string("text in ") + name);

    write_text(bench.in_dir("gruntz.log"), "log");
    for (const auto& [name, text] : kOfThePlayer) write_text(bench.in_dir(name), text);
    check(bench.run({"/S", "/uninstall"}) == 0, "uninstalls");
    check_player_files(bench, "by uninstall");
    check(re::list_dir(dir, kFiles) == std::vector<std::string>{"gruntz.ini", "launcher.ini", "savegame.txt"},
          "no other file is left");
    check(re::list_dir(dir, kFolders) == std::vector<std::string>{"mods"}, "no folder but mods is left");
    check(!re::dir_exists(bench.places.menu_dir) && !re::dir_exists(bench.places.desktop_dir), "no link is left");
    check_text(bench.value("DisplayName"), "", "no Apps entry");
}

// The installed copy removes itself, as the button of the Windows settings starts it.
GRUNTZ_TEST(setup_installed_copy_removes_itself) {
    Bench bench("own-copy");
    check(bench.run({"/S", "/game", bench.game, "/force", "/movies", bench.cd}) == 0, "installs");
    bench.exe = bench.in_dir("re-gruntz-setup.exe");
    check(bench.run({"/S", "/uninstall"}) == 0, "uninstalls");
    for (int i = 0; i < 300 && re::dir_exists(bench.places.install_dir); ++i) re::sleep_ms(100);
    check(!re::dir_exists(bench.places.install_dir), "the install folder is gone");
    bench.exe = built("re-gruntz-setup.exe");
}

// Players of 0.11.0 and before get an update, not a second installation.
GRUNTZ_TEST(setup_updates_an_old_installation) {
    const Bench bench("update");
    lay_out_old_installation(bench);
    for (const auto& [name, text] : kOfThePlayer) write_text(bench.in_dir(name), text);
    check(bench.run({"/S", "/game", bench.game, "/force", "/movies", bench.cd}) == 0, "updates");
    check_installed(bench);
    check_text(bench.value("DisplayName"), "re-gruntz", "the same Apps entry");
    check(bench.value("DisplayVersion") != "0.9.0", "with the new version " + bench.value("DisplayVersion"));
    check(read_text(bench.in_dir("MOVIEZ\\GRUNTZ.FEC")) == "a film", "the new film replaces a read-only one");
    check_player_files(bench, "by the update");
    check(bench.run({"/S", "/uninstall"}) == 0, "uninstalls");
    check_player_files(bench, "by uninstall");
}

// GRUNTZ.FEC before GRUNTZLO.FEC, then the places in their order.
GRUNTZ_TEST(setup_find_movie_source) {
    const std::string base = join_path(re::launcher::env_value("TEMP"), "re-gruntz-movies");
    const std::string a = join_path(base, "a"), b = join_path(base, "b");
    const std::string low_b = join_path(b, "MOVIEZ\\GRUNTZLO.FEC"), high_b = join_path(b, "MOVIEZ\\GRUNTZ.FEC"),
                      high_a = join_path(a, "MOVIEZ\\GRUNTZ.FEC");
    constexpr bool kNoDrives = false;
    re::make_dirs(base);
    remove_files(base);
    check(find_movie_source({a, b}, kNoDrives).empty(), "no films: empty");
    write_text(low_b, "x");
    check(find_movie_source({a, b}, kNoDrives) == low_b, "only the small ones in b");
    write_text(high_b, "x");
    check(find_movie_source({a, b}, kNoDrives) == high_b, "the large ones first");
    write_text(high_a, "x");
    check(find_movie_source({a, b}, kNoDrives) == high_a, "the first place first");
    remove_files(base);
}
