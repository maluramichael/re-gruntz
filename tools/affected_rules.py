"""Table and settings of tools/affected.py for re-gruntz (the engine is a copy of re-playbook templates/tools)."""

import sys
from pathlib import Path

EVERYTHING = "*"

SOURCES = r"(engine|app|launcher|setup|tests)/.+\.(cpp|h|inc|mm)$"  # C++ read for the include graph
INCLUDE_DIRS = ("engine", "app", "launcher", "setup", "")  # after the folder of the including file
TESTS = r"tests/[^/]+\.cpp$"  # the test sources, each with its cases
CASE = r"^GRUNTZ_TEST(?:_DATA|_ORIGINAL)?\((\w+)\)"  # tests/check.h; _ORIGINAL: with the recordings of the original
# Tests that start a program beside the test (the launcher, which starts the engine; the setup) need all its code.
STARTS = {
    r"tests/test_launcher_program\.cpp$": ("launcher/main.cpp", "app/main.cpp"),
    r"tests/test_setup\.cpp$": ("setup/setup.cpp",),
}
SMOKE = ()  # every case without game data runs anyway, in one process

# The normal build of the project, so --run finds what the work before it has built.
PROGRAM = {"win32": ".local/bin/gruntz_test.exe", "darwin": ".local/bin-mac/gruntz_test",
           "linux": ".local/bin-linux/gruntz_test"}
BUILD = {"win32": [["uv", "run", "--no-project", "python", "-I", "tools/build.py", "--no-test"]],
         "darwin": [["sh", "tools/build-mac.sh"]], "linux": [["sh", "tools/build-linux.sh"]]}
# --record, Windows only: a Release build of its own with a linker map, which tells what each case ran. It builds the
# programs the tests start too, beside the test as tools/build.py puts them.
RECORD_DIR = ".local/build-record"
RECORD_PROGRAM = f"{RECORD_DIR}/bin/Release/gruntz_test.exe"
RECORD_BUILD = [["cmake", "-S", ".", "-B", RECORD_DIR, "-G", "Visual Studio 17 2022", "-A", "Win32", "-T", "v141_xp",
                 "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=/INCREMENTAL:NO /MAP /OPT:REF /OPT:NOICF",
                 f"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY={Path(__file__).resolve().parent.parent.as_posix()}/{RECORD_DIR}/bin"],
                ["cmake", "--build", RECORD_DIR, "--config", "Release", "--target", "gruntz_test", "gruntz",
                 "re_gruntz_launcher", "re_gruntz_setup", "--", "/nologo", "/v:minimal", "/m:4",
                 "/p:XPDeprecationWarning=false"]]
# Where the sources of a library or of the objects linked into a program directly are: main.obj of the test is
# tests/main.cpp, not app/main.cpp or launcher/main.cpp, and showcase.obj of the engine is engine/flow/showcase.cpp.
OBJECT_FOLDERS = {"gruntz_test.exe": "tests/", "gruntz.exe": "app/", "re-gruntz-launcher.exe": "launcher/",
                  "re-gruntz-setup.exe": "setup/", "gruntz_engine": "engine/", "gruntz_launcher_model": "launcher/",
                  "gruntz_setup_check": "setup/"}
CACHE = {"win32": ".local/build/CMakeCache.txt", "darwin": ".local/build-mac/CMakeCache.txt",
         "linux": ".local/build-linux/CMakeCache.txt"}
GAME = ".local/game"  # in the main work tree
GAME_FILE = "GRUNTZ.REZ"
ENV = {"GRUNTZ_BACKGROUND": "1", "SDL_AUDIODRIVER": "dummy", "GRUNTZ_TEST_TIMEOUT_S": "3600"}
CASE_TIMEOUT_S = 3700

# Cases that read the sources as text.
SCAN = "^report_no_original_content$"  # every file below engine, app, launcher, setup, tools and tests
KEYS = "^launcher_every_ini_key_has_a_control$"  # every .cpp, .h and .inc below engine and app
LAUNCHER = ("tests/test_launcher.cpp", "tests/test_launcher_program.cpp", "tests/test_reports.cpp",
            "tests/test_settings_move.cpp")  # the tests that build the launcher's theme


def window_icon(root, match):
    """launcher/art/icon.png: in the launcher everywhere, elsewhere also in the engine as the icon of the window."""
    return (*LAUNCHER, "^mods_png_takes_the_anchor_of_the_picture$") if sys.platform == "win32" else EVERYTHING


# (pattern at the start of the path, tests, reason); the first that matches wins. Tests: EVERYTHING, or a tuple of
# test sources and patterns of case names, or a function (root, match) giving one. A C++ source also selects what the
# record or the include graph gives.
RULES = (
    (r"docs/modding\.md$", ("tests/test_mods_interface.cpp",), "read as text by the test"),
    (r"docs/examples/", ("^mods_examples_run$",), "the example mods, run by the test"),
    (r"README\.md$", ("^report_readme$",), "read as text by the test"),
    (r"(LICENSE|NOTICE|THIRD_PARTY\.md)$", ("tests/test_setup.cpp",), "packed into the setup, which the test installs"),
    (r"(docs|progress)/|[^/]+\.md$|\.github/|\.githooks/|\.clang-format$|\.clang-tidy(-befund)?$|\.editorconfig$|"
     r"\.(git|docker)ignore$|\.git-blame-ignore-revs$|\.re-allow$|\.recomp\.json$|\.decompbuddy\.json$|"
     r"\.sauber-basis(-posix)?\.json$", (), "documentation and settings of the checks"),
    (r"tools/route/", (SCAN,), "the route search, a program of its own; read as text by the test"),
    (r"(.*/)?CMakeLists\.txt$|cmake/|\.gitattributes$|tests/lsan\.supp$", EVERYTHING, "build system"),
    (r"tests/(main\.cpp|check\.h)$", EVERYTHING, "the test frame"),
    (r"tools/(affected|affected_rules|build|machine|check_names)\.py$|tools/build-(mac|linux)\.sh$", EVERYTHING,
     "builds or runs the tests"),
    (r"tools/", (SCAN,), "tool, its own tests are tools/test_*.py; read as text by the test"),
    (r"tests/data/campaign_fingerprints\.txt$", ("tests/test_playthrough.cpp", SCAN), "read by the test"),
    (r"tests/data/movie_(audio|video)_ref\.txt$", ("tests/test_smacker.cpp", SCAN), "read by the test"),
    (r"tests/test_playthrough\.cpp$", ("^playthrough_uses_only_player_commands$", SCAN), "read as text by the test"),
    (r"engine/flow/(route\.h|campaign_player\.(cpp|h))$", ("^playthrough_uses_only_player_commands$", SCAN, KEYS),
     "read as text by the tests"),
    (r"engine/scripting/(level_mods|mod_scripts)\.cpp$", ("^mods_interface_events$", SCAN, KEYS),
     "read as text by the tests"),
    (r"app/options\.cpp$", ("^launcher_every_switch_has_a_control$", SCAN, KEYS), "read as text by the tests"),
    (r"(engine|app)/.*\.(cpp|h|inc)$", (SCAN, KEYS), "read as text by the tests"),
    (r"launcher/art/icon\.png$", window_icon, "picture built into the launcher and the engine"),
    (r"launcher/art/", LAUNCHER, "picture built into the launcher"),
    (r"(app|launcher)/.*\.ico$|app/macos/.*\.icns$", (), "icon of a program, no test reads it"),
    (r"(engine|app|launcher|setup|tests)/", (SCAN,), "read as text by the test"),
    (r"routes/", ("tests/test_playthrough.cpp",), "the autopilot routes, read by the test"),
    (r"lobby_server/", (), "the lobby server, a program of its own that no test starts (the tests use anvil's)"),
)
