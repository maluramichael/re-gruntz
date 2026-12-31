# Linux build (native, SDL2)

The engine and its launcher build natively on Linux with clang or gcc and SDL2. Linux uses the same POSIX and SDL2 platform parts as macOS ([macos.md](macos.md)), only the synthesizer for the music is its own ([module-audio.md](module-audio.md)). Releases carry `re-gruntz-linux-x86_64.tar.gz`, or you build it yourself. The archive is built by `tools/linux_package.py`, see [Archive](#archive).

## Build and start

Requirements: cmake 3.20 or newer, a C++17 compiler, SDL2 with development headers. The list of the CI for Ubuntu 24.04:

```
sudo apt-get install -y cmake clang libsdl2-dev libgl1-mesa-dev libfreetype-dev libfontconfig1-dev libpng-dev
```

```
sh tools/build-linux.sh -t           # builds into .local/bin-linux and runs the tests
sh tools/build-linux.sh -i           # copies game, launcher, SoundFont and routes to ~/Games/gruntz
~/Games/gruntz/re-gruntz-launcher    # the launcher, Play starts the game
~/Games/gruntz/gruntz                # the game without the launcher
```

The first configure loads anvil (shared code, fixed tag in `CMakeLists.txt`), TinySoundFont and a SoundFont from the net ([THIRD_PARTY.md](../THIRD_PARTY.md)).

Game folder: copy the files of your own installation (`GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ`, `*.FNT`, `Gruntz.exe`, `MOVIEZ/`) to `~/Games/gruntz`, with the names spelled exactly like this: Linux tells upper from lower case. `GRUNTZ_GAME_DIR` names another folder for `-t` and `-i`.

## Launcher

`re-gruntz-launcher` is the launcher of Windows and macOS with the same pages and files ([launcher.md](launcher.md)). It takes the game data beside itself, checks the version (1.00 and 1.01 are known) and starts `gruntz` from its own folder. Browse opens the folder dialog of `zenity` or `kdialog`; without either, type the folder.

`TimGM6mb.sf2` has to lie beside `gruntz`, otherwise the game has no music.

## Archive

`tools/linux_package.py` builds `re-gruntz-linux-<x86_64|aarch64>.tar.gz`, the program for players who do not want to build it. It needs Docker, also on Linux itself: the build runs in an AlmaLinux 8 container (`tools/linux/Dockerfile`), so the programs ask for no more than glibc 2.28 and run on current distributions. SDL2 and the C++ library are built into them.

```
uv run --no-project python -I tools/linux_package.py build [--version 1.2.0]   # without --version a "dev" build
uv run --no-project python -I tools/linux_package.py try [--image debian:12] [--data <game folder>]
```

`build` runs the tests that need no game data and writes the archive to `.local/bin/`. The architecture is that of the machine Docker runs on. `try` unpacks it in a fresh container and starts launcher and game on a virtual screen: without `--data` the game has to stop and name the missing file, with it the main menu is drawn. Pictures and logs are in `.local/linux-try/`.

The archive holds one folder `re-gruntz/`: `gruntz`, `re-gruntz-launcher`, `routes/`, `TimGM6mb.sf2` (the sounds of the music), `README.txt` and the licences `LICENSE`, `NOTICE`, `THIRD_PARTY.md`, `SDL2-LICENSE.txt`, `OFL-Archivo.txt`, `TimGM6mb-LICENSE.txt`. No game files.

The aarch64 archive was started on Debian 12 in a container (software OpenGL, virtual X screen), with and without game data, and its music was recorded through PulseAudio. The x86_64 archive is built and started on Debian 12 by the job `linux` of `.github/workflows/build.yml` on every push; a tag attaches it to the release.

## Tests

The CI builds everything with clang on Ubuntu 24.04 (`.github/workflows/platforms.yml`); `linux-tests.yml` runs the launcher tests with the normal build and all tests without game data with the sanitizers of clang. Left out are the cases for Win32 only: `test_display`, `test_setup`, `test_showcase`, `test_original*` and the AltGr case of `test_hotkeys`.

Tried on Ubuntu 24.04 (arm64 container, software OpenGL, virtual X screen): the launcher finds the data beside it, a click on Play starts the game with the chosen settings.

On Fedora 43 (clang 21, sdl2-compat over SDL3 as on Arch Linux) it builds, and the launcher tests pass with game data. gcc 13 builds game and launcher.

Not tried: a real desktop with a graphics card, Wayland, sound output, the folder dialog, other distributions.

## Open

- No setup, no package of a distribution, no entry in the menu of the desktop.
