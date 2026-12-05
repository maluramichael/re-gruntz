# re-gruntz

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-gruntz)
[![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-gruntz)
<!-- links:end -->

A new engine for Gruntz (Monolith Productions, 1999), written from scratch in C++17 and built to run on Windows XP. It reads the data files of an original installation (`GRUNTZ.REZ`, the 1.01 patch `GRUNTZ.ZZZ` and the voice archive `GRUNTZ.VRZ`) and plays the game without any code from the original executable, without hooks and without the original DLLs.

You need your own copy of Gruntz. No game data is included.

## Status

| Part | State |
|---|---|
| Archives and images: REZ, PID, PAL, ANI, WWD, own inflate | done, tested against every file of the 1.01 archives |
| Levels: tile planes with parallax background, objects | done |
| Animation: animated objects, grunts in team colours, all eight directions | done |
| Game logic: tile rules, path finding, tools (gauntletz, shovel), hazards, exit | first playable version |
| Sound: WAV mixer on DirectSound, XMI music via MIDI | done, being wired into the game |
| Menu: title screens, main menu, level select, booty screen, original fonts | done |

Plan, sources and findings (in German): [`docs/xp-build.md`](docs/xp-build.md) and the module notes in [`docs/`](docs).

## Building

Visual Studio 2022 with the "MSVC v141" toolset and "C++ Windows XP Support for VS 2017 (v141)", plus CMake.

```
pwsh -File tools/build.ps1     # configures Win32 / v141_xp, builds, runs the tests against .local/game
```

Copy `GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ` (if patched) and the `*.FNT` files of your installation to `.local/game/`. The test program checks all readers against these files.

## Running

```
.local/bin/gruntz.exe -data <gruntz directory>          # menu
.local/bin/gruntz.exe -data <gruntz directory> -level 1 # straight into a level
```

Or place `gruntz.exe` next to `GRUNTZ.REZ`. Further options are listed at the top of `app/main.cpp`.

The window can be resized freely: the picture keeps its proportions and a larger or wider window shows more of the level (at least 640x480 pixels, set with `-res`). Pixels are scaled by whole factors where that does not shrink the picture much (`-integer 0` turns this off). Around the 640x480 menus the free space shows a blurred, darkened copy of the menu (`-borders black` for plain black). `-mode window|borderless|fullscreen` picks the display mode, Alt+Enter switches between them, and the choice is kept in `gruntz.ini` next to the exe. Fullscreen sets the screen to the `-res` resolution. In a level, a click into the game keeps the mouse inside it so scrolling at the edge works in a window too; Alt+Tab and the menus release it.

<img src="docs/images/icon.png" width="64" align="left" alt="re-gruntz icon">

re-gruntz has its own icon with a red "re" badge, on the exe, the window and the taskbar, so it is not mistaken for the original game. It is drawn by [tools/make-icon.ps1](tools/make-icon.ps1) and uses nothing from Gruntz.
<br clear="left">

## Layout

`engine/core` (bytes, files, inflate), `engine/assets` (archive and format readers), `engine/gfx` (software renderer), `engine/platform` (window, input), `engine/scene` and `engine/anim` (level and sprite drawing), `engine/game` (rules), `engine/audio` (sound and music), `engine/frontend` (menus), `app/` (the executable), `tests/` (checks against the real data).

## Credits

File formats and rules were worked out from the game data and from open projects, mainly [Dizgruntled](https://github.com/Dizgruntled/Dizgruntled) (MIT) and the format knowledge in [OpenClaw](https://github.com/pjasicek/OpenClaw). Details in [`THIRD_PARTY.md`](THIRD_PARTY.md).

## License

MIT, see [`LICENSE`](LICENSE). Gruntz is a trademark of its respective owners.
