// The finished launcher beside the test program, on every system: opens and closes, draws itself, starts the engine.
// Always in the background mode, without a visible window.
#include <cstdio>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <climits>
#include <cstdlib>
#endif

#include "check.h"
#include "core/display_ini.h"
#include "re/launcher/system.h"

using namespace re::launcher;
using gruntz::test::check;

namespace {

constexpr int kOk = 0, kNoGameFolder = 3;  // exit codes of the launcher (docs/launcher.md)

// Its exit code, -1 if it did not start or hung.
int run_launcher(std::vector<std::string> args) {
    args.insert(args.begin(), "-background");
    Run start;
#ifdef _WIN32
    start.exe = join_path(executable_dir(), "re-gruntz-launcher.exe");
#else
    start.exe = join_path(executable_dir(), "re-gruntz-launcher");
#endif
    start.args = args;
    start.capture = true;
    // tools/check.py runs the tests at BelowNormal priority: on a saturated machine a child that needs 1 s when idle
    // gets no CPU for well over 30 s (KOM-5623).
    start.timeout_ms = 300000;
    const RunResult result = run(start);
    std::string line;
    for (const std::string& arg : args) line += " " + arg;
    std::printf("     re-gruntz-launcher%s: exit %d %s%s\n", line.c_str(), result.exit_code, result.error.c_str(),
                result.output.c_str());
    return result.started && !result.timed_out ? result.exit_code : -1;
}

std::string temp_path(const char* name) {
    return join_path(env_value("TEMP"), name);
}

// The game runs in the launcher's folder, so a relative game folder of the test's command line would not be found.
std::string absolute(const std::string& path) {
#ifdef _WIN32
    char full[MAX_PATH] = {};
    return GetFullPathNameA(path.c_str(), MAX_PATH, full, nullptr) ? full : path;
#else
    char full[PATH_MAX] = {};
    return realpath(path.c_str(), full) ? full : path;
#endif
}

}  // namespace

// Extras | Launcher: gruntz.ini survives the way launcher -> file -> engine (core/display_ini), the launcher opens and
// closes, and Play without game data is refused.
GRUNTZ_TEST(launcher_settings_and_play) {
    const std::string ini = temp_path("re-gruntz-display-test.ini");
    gruntz::DisplaySettings out;
    out.mode = "borderless";
    out.fullscreen_mode = "fullscreen";
    out.integer_scale = false;
    out.blur_borders = false;
    gruntz::DisplaySettings in;
    const bool written = write_display_ini(ini, out);
    read_display_ini(ini, in);
    std::remove(ini.c_str());
    check(written && in.mode == "borderless" && in.fullscreen_mode == "fullscreen" && !in.integer_scale &&
              !in.blur_borders,
          "gruntz.ini: all four values come back as written");
    check(run_launcher({"-quit", "1"}) == kOk, "the launcher opens and closes");
    const std::string empty = temp_path("re-gruntz-launcher-empty");
    make_dirs(empty);
    check(run_launcher({"-play", "-data", empty}) == kNoGameFolder, "Play without game data is refused");
}

// The window draws itself to a picture without being shown.
GRUNTZ_TEST(launcher_window_takes_its_picture) {
    const std::string png = temp_path("re-gruntz-launcher-window.png");
    std::remove(png.c_str());
    check(run_launcher({"-tab", "picture", "-shot", png}) == kOk, "the launcher ends well");
    check(file_size(png) > 20000, "a picture of the window");
    std::remove(png.c_str());
}

GRUNTZ_TEST_DATA(launcher_play_starts_engine) {
    check(run_launcher({"-play", "-data", absolute(game_dir)}) == kOk, "Play with game data starts the engine");
}
