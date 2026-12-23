# re-gruntz

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-gruntz)
[![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-gruntz)
[![Join the Discord](https://malura.de/assets/badge/discord.svg)](https://malura.de/go/discord?ref=re-gruntz)
<!-- links:end -->
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

A new engine for Gruntz (Monolith Productions, 1999), written from scratch in C++17 and built to run on Windows XP. It reads the data files of an original installation (`GRUNTZ.REZ`, the 1.01 patch `GRUNTZ.ZZZ` and the voice archive `GRUNTZ.VRZ`) and plays the game without any code from the original executable, without hooks and without the original DLLs.

You need your own copy of Gruntz. No game data is included.

## Status

<!-- status:start -->
**Features: 158 of 158 (100 %).** Data 3/3, Display 7/7, Interface 13/13, Menu 13/13, Rules 19/19, Objects 17/17, Tools 21/21, Toys 10/10, Powerups 7/7, Curses 4/4, Items 6/6, Combat 4/4, AI 16/16, Flow 8/8, Sound 5/5, Multiplayer 3/3, Extras 2/2. As of 2026-12-11 15:42, details in [docs/progress.md](docs/progress.md).

**Same as the original (start screen and sound at level start): 36 of 36 levels.** See [docs/original-vergleich.md](docs/original-vergleich.md).

**Same as the original (first walk order, tile reached and travel time): 35 of 36 levels.** See [docs/original-vergleich.md](docs/original-vergleich.md).

**Autopilot solves 36 of 36 levels with real player commands (automated run, not played by hand).** See [docs/durchspielen.md](docs/durchspielen.md).

![Progress](docs/progress.svg)
<!-- status:end -->

## Installing

To play you need Windows XP SP3 (32 bit) or newer and your own copy of Gruntz. Nothing else has to be installed. Every release setup is checked statically for XP (x86, subsystem 5.1, only imports that XP SP3 has); it has not been run on XP hardware for every release.

Download `re-gruntz-setup.exe` from the [releases](https://github.com/maluramichael/re-gruntz/releases) (or the artifact of the latest build run), start it and pick your Gruntz folder (the one with `GRUNTZ.REZ` and `GRUNTZ.VRZ`). It checks the game version (CD 1.00 and patch 1.01 are known), installs re-gruntz for your user only to `%LOCALAPPDATA%\Programs\re-gruntz` without admin rights and adds a Start menu entry. The entry opens the launcher, where you pick the Gruntz folder and the game, picture, sound and online settings. Your Gruntz installation is not changed. The setup is not signed, so Windows SmartScreen warns on the first start.

![The launcher of re-gruntz](docs/images/launcher.png)

The front of the box shows a title screen from your copy of the game; without it, a screenshot of the first level.

### macOS

re-gruntz also builds natively for macOS on Apple Silicon (clang and SDL2 through [anvil](https://github.com/maluramichael/anvil), no Wine or other compatibility layer). There is no installer yet: build it with `sh tools/build-mac.sh` (needs `brew install cmake sdl2`), copy the data files of your installation (`GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ`, `*.FNT`, `Gruntz.exe`, `MOVIEZ/`) next to the program (`sh tools/build-mac.sh -i` installs it to `~/Games/gruntz`) and start `gruntz`: without arguments it reads the game data from the folder of the program and opens the main menu. `sh tools/build-mac.sh -a` builds `Gruntz.app` with its own icon and SDL inside and puts it into `/Applications`; it reads the data from `~/Games/gruntz` or from the folder the app is in. `-data <folder>` and `-level <n>` override that. Details: [docs/macos.md](docs/macos.md) (German).

Plan, sources and findings (in German): see the [documentation index](docs/README.md).

Bugs, questions, ideas: come to the [Discord](https://malura.de/go/discord?ref=re-gruntz).

## Building

Building needs Windows 10 or 11; the result runs on XP, but the sources do not build on XP itself. Visual Studio 2022 with the "MSVC v141" toolset and "C++ Windows XP Support for VS 2017 (v141)", plus CMake.

```
pwsh -File tools/build.ps1     # configures Win32 / v141_xp, builds, runs the tests against .local/game
```

Copy `GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ` (if patched) and the `*.FNT` files of your installation to `.local/game/`. The test program checks all readers against these files.

## Running

```
.local/bin/gruntz.exe -data <gruntz directory>          # menu
.local/bin/gruntz.exe -data <gruntz directory> -level 1 # straight into a level
```

Or place `gruntz.exe` next to `GRUNTZ.REZ`. For testing there is a speed mode (`-speed`, `-headless`, `-solve`, `-record`/`-replay`). `-solve` only checks that a level loads and can end: it hands a grunt the warpstone and puts it at the fort. Levels solved with real player commands are counted above (`tests/test_playthrough.cpp`). To watch that run, start `gruntz.exe -showcase` (optionally `-showcase-window x,y,w,h`, `-showcase-speed 1..128|max`, `-showcase-sound`, `-showcase-hold`): the same routes play in a window that never takes the focus, with `+` and `-` changing the speed. Further options are listed at the top of `app/main.cpp`; the launcher has a control for each of them, developer switches on its "Workshop" page.

In a level the keys follow the original game (pages of the side bar on A, S, D, F, G, groups on the digit keys, forts on H and Tab, map points on Space, the numeric keypad grabs items from the Grunt Machine); the arrow keys and the screen edge scroll. Battlez against computer players is under Single Player. The window can be resized freely: the picture keeps its proportions and a larger or wider window shows more of the level (at least 640x480 pixels, set with `-res`). Pixels are scaled by whole factors where that does not shrink the picture much (`-integer 0` turns this off). Around the 640x480 menus the free space shows a blurred, darkened copy of the menu (`-borders black` for plain black). `-mode window|borderless|fullscreen` picks the display mode, Alt+Enter switches between them, and the choice is kept in `gruntz.ini` next to the exe. Fullscreen sets the screen to the `-res` resolution. In a level, a click into the game keeps the mouse inside it so scrolling at the edge works in a window too; Alt+Tab and the menus release it.

<img src="docs/images/icon.png" width="64" align="left" alt="re-gruntz icon">

re-gruntz has its own icon with a red "re" badge, on the exe, the window and the taskbar, so it is not mistaken for the original game. It is drawn by [tools/make-icon.ps1](tools/make-icon.ps1) and uses nothing from Gruntz.
<br clear="left">

## Layout

Layers, modules, data flow and known debt: [docs/architecture.md](docs/architecture.md).

`engine/core` (bytes, files, inflate), `engine/assets` (archive and format readers), `engine/gfx` (software renderer), `engine/platform` (window, input), `engine/scene` and `engine/anim` (level and sprite drawing), `engine/game` (rules), `engine/audio` (sound and music), `engine/frontend` (menus), `app/` (the executable), `tests/` (checks against the real data).

## Credits

File formats and rules were worked out from the game data and from open projects, mainly [Dizgruntled](https://github.com/Dizgruntled/Dizgruntled) (MIT) and the format knowledge in [OpenClaw](https://github.com/pjasicek/OpenClaw). Details in [`THIRD_PARTY.md`](THIRD_PARTY.md).

## License

Apache-2.0, see [`LICENSE`](LICENSE) and [`NOTICE`](NOTICE). Please credit Michael Malura (malura.de) when you use this code. Gruntz is a trademark of its respective owners.

## Screenshots

<!-- gallery:start -->
| | |
|---|---|
| ![Main menu](docs/images/menu.jpg)<br>Main menu | ![Level 1, the grunts arrive](docs/images/level1.jpg)<br>Level 1, the grunts arrive |
| ![Level 6 (area 2)](docs/images/level6.jpg)<br>Level 6 (area 2) | ![Level 13 (area 4)](docs/images/level13.jpg)<br>Level 13 (area 4) |
| ![Level 21 (area 6)](docs/images/level21.jpg)<br>Level 21 (area 6) | ![Level 29 (area 8)](docs/images/level29.jpg)<br>Level 29 (area 8) |
| ![Battlez: choose a map](docs/images/battlez-menu.jpg)<br>Battlez: choose a map | ![Battlez Setup: opponents](docs/images/battlez-setup.jpg)<br>Battlez Setup: opponents |
| ![Battlez: Rumble in the Rockz](docs/images/battlez-rumble.jpg)<br>Battlez: Rumble in the Rockz |  |
<!-- gallery:end -->

## More reverse engineering projects

| Project | Game | What it is |
|---|---|---|
| [re-evermore](https://github.com/maluramichael/re-evermore) | Secret of Evermore (SNES, 1995) | A new C++ engine that converts your own ROM once and then runs on its own data. |
| [secret-of-evermore-re](https://github.com/maluramichael/secret-of-evermore-re) | Secret of Evermore (SNES, 1995) | Reverse-engineering notes, labels and ROM extraction tools. |
| [re-sacredgold](https://github.com/maluramichael/re-sacredgold) | Sacred Gold (2004) | A from-scratch C++ engine that reads the original game data. |
| [re-silver](https://github.com/maluramichael/re-silver) | Silver (1999) | A from-scratch C++ engine that reads the original game data. |
| [re-nfsu](https://github.com/maluramichael/re-nfsu) | Need for Speed Underground (2003) | A from-scratch C++ engine that reads the original game data. |
| [re-stta](https://github.com/maluramichael/re-stta) | Starship Troopers: Terran Ascendancy (2000) | The game rebuilt function by function into a native executable. |
| [stta-community-patch](https://github.com/maluramichael/stta-community-patch) | Starship Troopers: Terran Ascendancy (2000) | Unofficial patch that restores missing menu texts and fixes the mouse and the startup crash. |
| [azeroth-survivors-re](https://github.com/maluramichael/azeroth-survivors-re) | World of Warcraft 1.12.1 | A survivors roguelite running on a from-scratch WoW 1.12.1 client engine (Rust + Bevy). |
| [dll-proxy-generator](https://github.com/maluramichael/dll-proxy-generator) | Any Windows game | A tool that creates a proxy DLL sitting between a game and the original DLL. |
