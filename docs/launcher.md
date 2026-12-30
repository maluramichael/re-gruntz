# Launcher

`re-gruntz-launcher` (`.exe` on Windows) is the window the Start menu opens. Logic and look come from [anvil](https://github.com/maluramichael/anvil) (`anvil::launcher` and `anvil::launcher_ui`, `docs/launcher.md` and `docs/launcher-ui.md` there). This repo only holds what is specific to the game. Built like the engine: on Windows v141_xp, static runtime, subsystem 5.01, on macOS and Linux with SDL2 ([macos.md](macos.md), [linux.md](linux.md)).

| File | What it holds |
|---|---|
| `launcher/gruntz.cpp`, `gruntz.h` | theme, ini files, the controls, the game folder check, `-cam` and unattended runs |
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

## Pages

| Page | Controls | Passed as |
|---|---|---|
| Game | skip movies, scroll speed, easy mode, Battlez opponents and team size | stored in `options.ini` |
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
| Workshop, "Testing" | teleporter for testers | stored in `options.ini` (`cheats`) |
| Workshop, "For one start" | speed, start level, menu page, camera, another mods folder, autopilot wins, hidden, background, quit after | `-speed`, `-level`, `-menu`, `-cam`, `-mods`, `-solve`, `-headless`, `-background`, `-quit` |
| Workshop, "Pictures, scripts and tests" | screenshot, input script, record, replay, sound previews, galleries, "pass display and intro settings" | `-shot`, `-shot-at`, `-script`, `-record`, `-replay`, `-music`, `-sound`, `-grunts`, `-grunt-gallery`, and `-mode -integer -borders -skipintro/-intro -lobby` |
| Workshop, "Autopilot" | showcase window, speed, stretch, video, sound, no music, hold | `-showcase*`, `-autopilot-from`, `-autopilot-to` |

Apart from "Testing", Workshop values are never stored. The engine ignores `gruntz.ini` and `options.ini` in its background mode, which is why "pass display and intro settings" exists. Volumes, scroll speed and Battlez have no switch.

A new switch in `app/options.cpp` or a new ini key needs a control in `gruntz.cpp` in the same commit, or the tests fail. The exception is a tool for people who build mods, `-editor` ([editor.md](editor.md)). It stands in `command_line_only` in `tests/test_launcher.cpp`.

## Switches of the launcher

Those of every anvil launcher: `-data`, `-ini`, `-set <id>=<value>`, `-save`, `-play`, `-tab <page>`, `-shot <png>`, `-dump <file>`, `-quit [s]`, `-background`, `-size WxH`, `-scale N`, and each switch of a control as a preset (`-speed 4`, `-level 3`). In background mode no ini is read or written, Play passes `-quit 2` to the game and returns its exit code. Exit codes: 0 ok, 1 failed, 2 unknown switch or setting, 3 no usable game folder.

## Tests

- `tests/test_launcher.cpp`: every switch of `app/options.cpp` and every ini key has a control (with a counter-check), the command line is read back with the engine's parser, files written by the engine and by the older launcher stay readable and are only changed where a value changed, wrong values are refused, the game folder messages, the art of the launcher, the Mods page with the conflicts the engine sees.
- `tests/test_launcher_program.cpp`: the window opens, closes and writes a picture of itself, Play without a game folder fails, Play with game data starts the engine.
- `tests/test_game_check.cpp`: the check of the game folder, its SHA-256 and the known version.

All three run on Windows, macOS and Linux. The setup has `tests/test_setup.cpp` (Windows).

Not checked: the launcher on Windows XP.
