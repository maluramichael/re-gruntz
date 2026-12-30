# Launcher

`re-gruntz-launcher` (`.exe` on Windows) is the window the Start menu opens. Logic and look come from [anvil](https://github.com/maluramichael/anvil) (`anvil::launcher` and `anvil::launcher_ui`, `docs/launcher.md` and `docs/launcher-ui.md` there). This repo only holds what is specific to the game. Built like the engine: on Windows v141_xp, static runtime, subsystem 5.01, on macOS and Linux with SDL2 ([macos.md](macos.md), [linux.md](linux.md)).

| File | What it holds |
|---|---|
| `launcher/gruntz.cpp`, `gruntz.h` | theme, ini files, the controls, the game folder check and unattended runs |
| `launcher/main.cpp`, `launcher.rc` | the program and its icon |
| `launcher/art/` | `title.png` (left side of the start page), `lettering.png` (the logo), `spine.png` (the name on the settings pages), composed from the game's art; `icon.png` is our own (`tools/make_icon.py --png launcher/art/icon.png`, needs `--with pillow`) |

The start page shows the title picture from edge to edge with Play on it, a page of settings only the spine of the case. All pictures are built into the program.

## Game folder

`-data`, else the folder stored in `launcher.ini`, else `GruntzDir` from the uninstall entry of our setup (Windows), else the launcher's own folder. `setup/game_check` (the same code as the setup) checks it: without `GRUNTZ.REZ` and `GRUNTZ.VRZ` Play is off, an unknown version starts with a warning. A relative folder counts from the launcher's folder.

## Files

They lie beside the launcher, where the engine reads them. Only changed values are written, so comments, foreign keys and what the game wrote in the meantime stay.

| File | Keys |
|---|---|
| `gruntz.ini` | `window`, `fullscreen`, `integer_scale`, `borders` |
| `options.ini` | `skip_intro`, `sound_volume`, `voice_volume`, `music_volume`, `scroll_speed`, `easy_mode`, `menu_key`, `battle_opponent1..3`, `battle_max_gruntz`, `cheats`, `lobby_server`, `load_mods`, `performance_display`, `performance_corner`, `player_name` |
| `launcher.ini`, section `[launcher]` | `game`, `res`, `scale`, `port` |
| `mods/load_order.txt` | one mod folder per line, the top line wins, `# <folder>` is off ([modding.md](modding.md)) |

All ini files are UTF-8. Launcher and game change only the lines of their own keys, comments and unknown keys stay. Up to 0.11.0 `launcher.ini` was in the ANSI code page of Windows: such a folder name is still read.

## Pages

| Page | Controls | Passed as |
|---|---|---|
| Game | skip movies, scroll speed, easy mode, Battlez opponents and team size, Cheats | stored in `options.ini` |
| Picture | display mode, Alt+Enter target, sharp pixels, blurred borders | stored in `gruntz.ini` |
| Picture | picture size, window size | `-res`, `-scale` (stored in `launcher.ini`) |
| Sound | effects, voices, music | stored in `options.ini` |
| Controls | key of the in-game menu | stored in `options.ini` |
| Online | player name | `player_name` in `options.ini`, `-name` |
| Online | port, open a lobby, join an address | `-port`, `-host`, `-join` |
| Online | lobby server | stored in `options.ini` (`lobby_server`) |
| Online | anonymous match report (off), an example of it, the page that explains it | `match_report` in `options.ini`, `-matchreport` |
| Mods | play with mods | stored in `options.ini` (`load_mods`) |
| Mods | the mods in `mods/` with tick, order, description and conflicts | stored in `mods/load_order.txt` |
The pages and their order come from anvil (`re/launcher/standard.h`). The check Cheats shows the tab Teleporter in the in-game menu (F10), which takes you into every level. The engine reads `gruntz.ini` and `options.ini` itself, so these settings are not passed as switches. There is no page for developers: values that an older launcher stored for one are ignored.

## Switches of the game

The launcher has no control for most of these. Give them to `gruntz` directly, or to the launcher as `-set -<name>=<value>` (`-set -<name>` for a switch without a value), which hands them on: `-set -level=3 -set -solve`.

| Switch | Effect |
|---|---|
| `-data FOLDER` | folder with the game files |
| `-level N` | start in this level: number or archive path, `_` for spaces |
| `-menu [PAGE[:BUTTON]]` | open this menu page, without a value the menu |
| `-cam X Y` | camera position, with a start level |
| `-res WxH` | picture size: how much of the level is visible |
| `-scale N` | how often the picture is enlarged |
| `-mode NAME` | `window`, `borderless` or `fullscreen`, goes before `gruntz.ini` |
| `-integer 0\|1` | sharp pixels by whole factors, goes before `gruntz.ini` |
| `-borders blur\|black` | borders around the menus, goes before `gruntz.ini` |
| `-skipintro` | skip the logo and intro movies |
| `-intro` | play them |
| `-speed N` | game speed 1 to 1000, above 1 the game is silent |
| `-mods FOLDER` | mods of this folder instead of `mods/`, `none` for no mods |
| `-editor [MOD]` | level editor ([editor.md](editor.md)) |
| `-name NAME` | player name |
| `-host` | open a game lobby right away |
| `-join ADDRESS` | join the game at `address` or `address:port` |
| `-port N` | TCP port for hosting, 28800 without it |
| `-lobby SERVER` | lobby server, `none` for direct addresses only |
| `-matchreport` | send the anonymous match report |
| `-headless` | hidden and fast |
| `-background` | no focus, no sound, the ini files are left alone |
| `-quit SECONDS` | end after this time |
| `-shot FILE` | save a picture of the screen |
| `-shot-at SECONDS` | when to take it, 3 without it |
| `-script TEXT` | input script |
| `-solve` | the autopilot wins the level (with `-level` or `-replay`) |
| `-record FILE` | record the game to a replay file |
| `-replay FILE` | play a replay file |
| `-music NAME` | preview an XMI piece |
| `-sound NAME` | preview a WAV sound |
| `-grunts` | Grunt preview |
| `-grunt-gallery` | Grunt gallery |
| `-showcase` | watch the autopilot play the campaign ([durchspielen.md](durchspielen.md)) |
| `-showcase-window X,Y,W,H` | place of its window in real pixels |
| `-showcase-speed N` | 1 to 128 or `max`, for a video also 6,5 |
| `-showcase-record FILE` | the same run as a video (needs ffmpeg in PATH) |
| `-showcase-sound` | with sound, at original speed only |
| `-showcase-nomusic` | no music, effects and voices stay |
| `-showcase-hold` | keep the window open at the end |
| `-autopilot-from X` | first level of the run: `T1` to `T4` or 1 to 32 |
| `-autopilot-to Y` | last level of the run |

A new setting (ini key) needs a control in `gruntz.cpp` in the same commit, or the tests fail. A new switch in `app/options.cpp` needs a row here, and, without a control, an entry in `command_line_only` in `tests/test_launcher.cpp`.

## Switches of the launcher

Those of every anvil launcher: `-data`, `-ini`, `-set <id>=<value>`, `-save`, `-play`, `-tab <page>`, `-shot <png>`, `-dump <file>`, `-quit [s]`, `-background`, `-size WxH`, `-scale N`, and each switch of a control as a preset (`-res 800x600`, `-port 28801`), `-set -<name>=<value>` for a switch of the game without a control. In background mode no ini is read or written, Play passes `-quit 2` to the game and returns its exit code. Exit codes: 0 ok, 1 failed, 2 unknown switch or setting, 3 no usable game folder.

## Tests

- `tests/test_launcher.cpp`: every ini key has a control and every switch of `app/options.cpp` has a control or stands in `command_line_only` (with a counter-check), the pages follow the standard, developer switches of an old `launcher.ini` are dropped, the command line is read back with the engine's parser, files written by the engine and by the older launcher stay readable and are only changed where a value changed, wrong values are refused, the game folder messages, the art of the launcher, the Mods page with the conflicts the engine sees.
- `tests/test_launcher_program.cpp`: the window opens, closes and writes a picture of itself, Play without a game folder fails, Play with game data starts the engine.
- `tests/test_game_check.cpp`: the check of the game folder, its SHA-256 and the known version.

All three run on Windows, macOS and Linux. The setup has `tests/test_setup.cpp` (Windows).

Not checked: the launcher on Windows XP.
