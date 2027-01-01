# Building and running from source

How to build re-gruntz, an unofficial fan-made engine for Gruntz, from source.

## Requirements

Building needs Windows 10 or 11; the result runs on XP, but the sources do not build on XP itself. Visual Studio 2022 with the "MSVC v141" toolset and "C++ Windows XP Support for VS 2017 (v141)", plus CMake. For macOS see [macos.md](macos.md), for Linux [linux.md](linux.md).

## Build and test

```
uv run --no-project python -I tools/build.py     # configures Win32 / v141_xp, builds into .local/bin, runs the tests
uv run --no-project python -I tools/build.py --filter integration_   # the same, but only the cases with that in the name
```

With game data the whole run takes about six minutes on a busy machine, the largest cases are `flow_autopilot_campaign` and the comparisons with the original (`original_*`). After a change, build and run the cases of the topic with `--filter`; before a push, run everything once. A filtered run deletes the old `test-results.json` and writes none, so `tools/progress.py` records only after a full run.

Copy `GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ` (if patched) and the `*.FNT` files of your installation to `.local/game/`. The test program checks all readers against these files; without them those cases are skipped.

Before a pull request: `uv run --no-project python -I tools/check.py` (format, lint, tests with AddressSanitizer), on macOS `sh tools/check.sh`, and everywhere `uv run --no-project python -I tools/check_files.py`.

### Broken files and sanitizers

`tests/test_broken_files.cpp` gives every file reader damaged files: files made up in `tests/made_up_files.h` and, with game data, those of your installation. A reader may read them or throw an exception with a message, nothing else. The damage comes from a fixed seed, so a failure repeats. `GRUNTZ_TEST_BROKEN_ROUNDS=8000` tries more versions of each file than the normal run.

The job `sanitizers` in `.github/workflows/linux-tests.yml` runs the tests without game data on Linux with the address, leak and undefined behaviour checks of clang. For a run with game data take the commands from there and pass the folder of the game instead of `/nonexistent`. `tests/lsan.supp` lists leaks of system libraries only.

## Running

```
.local/bin/gruntz.exe -data <gruntz folder>            # menu
.local/bin/gruntz.exe -data <gruntz folder> -level 1   # straight into a level
```

All switches are listed at the top of `app/main.cpp`. Some for testing:

- Speed mode: `-speed`, `-headless`, `-solve`, `-record` and `-replay`. `-solve` only checks that a level loads and can end: it hands a Grunt the warpstone and puts it at the fort. Levels solved with real player commands are counted in the status (`tests/test_playthrough.cpp`, [durchspielen.md](durchspielen.md)).
- `-showcase` plays those routes in a window that never takes the focus, with `+` and `-` changing the speed (`-showcase-window x,y,w,h`, `-showcase-speed 1..128|max`, `-showcase-sound`, `-showcase-nomusic`, `-showcase-hold`).

## Screenshots of the README

`uv run --no-project --with pillow python -I tools/shots.py` takes them again, the list is `docs/images/shots.txt`.

## Folders

Layers, modules, data flow and known debt: [architecture.md](architecture.md).

`engine/core` (bytes, files, inflate), `engine/assets` (archive and format readers), `engine/gfx` (software renderer), `engine/platform` (window, input), `engine/scene` and `engine/anim` (level and sprite drawing), `engine/game` (rules), `engine/audio` (sound and music), `engine/frontend` (menus), `app/` (the game), `launcher/`, `setup/`, `tests/` (checks against the real data).

## Icon

<img src="images/icon.png" width="64" align="left" alt="re-gruntz icon">

re-gruntz has its own icon with a red "re" badge, on the exe, the window and the taskbar, so it is not mistaken for the original game. It is drawn by [tools/make_icon.py](../tools/make_icon.py) and uses nothing from Gruntz.
<br clear="left">
