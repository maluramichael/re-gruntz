# Architecture

re-gruntz is an unofficial fan-made engine for Gruntz (Monolith, 1999). It reads the original game files and runs the game with its own code. Nothing from the original executable is linked or hooked. The target is Windows XP (SP3), 32 bit, built with Visual Studio 2022 and the `v141_xp` toolset; it also builds natively for macOS (clang and SDL2 through anvil, [docs/macos.md](macos.md)).

## Layers

```
app/ (gruntz.exe)          window loop, command line, audio device sink
launcher/, setup/          own executables, share setup/game_check and engine/core
        |
engine/editor, engine/scripting  level editor without the game running in it; Lua scripts of mods in a level
        |
engine/flow                a running session: menu, level, movies, save games, input
        |
engine/frontend            menus, loading and booty screens (draws into a Surface)
engine/net                 multiplayer transport, lobby and lockstep: no game, no window
engine/scene               draws a level (tiles, objects, grunts, minimap data)
        |
engine/anim                animation tables (read the pose and item contracts of game)
        |
engine/game                game rules: no drawing, no Windows headers
        |
engine/audio               mixer, XMI music, sound lookup
engine/gfx, engine/platform  software surface; window and presentation (Win32 GDI, or SDL2 on macOS)
engine/mods                folders and load order of mods, what they change in a level
engine/assets              REZ/VRZ/ZZZ archives, PID images, ANI, WWD levels
engine/core                files, bytes, inflate, logging, ini files, options
```

Dependencies point downward. `engine/game` does not include anything from `scene`, `flow`, `frontend` or the platform layer, so tests run the rules without a window. Paths are UTF-8 everywhere in the engine; files are opened by anvil (`re/file.h`, under the names of `engine/core/file.h`), and `engine/core/wide_win32.h` turns a path into wide text for the other calls of Windows. `engine/net` depends on nothing but `core` and Winsock; `engine/flow` connects it to the game.

There is one time source: the app loop counts milliseconds with `re::Timeline` ([anvil](https://github.com/maluramichael/anvil), shared code of the re projects, fetched by CMake) and hands them to `Session::update`. Anything that keeps its own position (movie audio, ambient loops) realigns after jumps; the picture of a movie follows its audio.

## Data flow in a level

1. `Session` (flow) owns the current `LevelPlay` and turns window input into `LevelInput`.
2. `LevelPlay` translates clicks and keys into `Game` commands (select, move, use, drop).
3. `Game::tick` advances the rules in fixed 10 ms steps with its own random generator. The same commands at the same time give the same result.
4. `Game` reports what changed: tile changes, object changes, events (sounds, deaths, messages). `LevelPlay` applies them to `LevelView` and the sound sink.
5. `LevelPlay::draw` renders the view, the overlays and the side bar into a `Surface`; `platform::Window` puts the surface on screen.

Because the game is deterministic, a save game is the level plus the command log (`flow/save_game`); loading replays the commands. Mods change the level before `Game` sees it (`LevelPlay`), so a save also notes which changes it was played with.

## Mods

[modding.md](modding.md) is the page for people who make mods. In the engine:

1. `ModSet` reads `mods/load_order.txt` and the folders in it. It gives a `GameOverlay` (archive path to file, and number to text) and per level a `LevelDiff` with the changes from the level editor. The launcher uses the same class for its list of conflicts.
2. `GameData` takes the overlay and looks there first, so nothing above it knows about replaced files. `LevelPlay` gets the `LevelDiff` and applies it before `Game` sees the level. `GameData::without_mods()` is the view for network games.
3. `flow/level_hook.h` is the only thing a level knows of scripts: `LevelPlay` tells a `LevelHook` what happened after every step. `scripting::LevelMods` implements it and passes the events to `scripting::ModScripts`, one closed off Lua machine per mod (anvil).
4. A script changes the game through `Game` commands only (`game/mod_commands.cpp`). They are in the command log, so a saved game replays them without the script. The hook is silent during the replay.

`scripting/mod_api.cpp` holds the list of Lua functions. A new one needs a line in `modding.md`, or the tests fail.

## Multiplayer

The same determinism carries network games (`docs/module-netz.md`). Only commands travel, in turns of 100 ms ordered by the host:

1. `LevelPlay` calls `Game` as usual. A network game installs a command sink, so the call changes nothing and hands the `GameCommand` (with the team of the player) to `net::Match`.
2. The host collects the commands of all players into the next turn and sends it out. The team is taken from the seat of the connection, never from the packet.
3. Every machine, the host included, applies the commands of a turn and then advances ten steps. Nobody runs a turn it does not have.
4. Each client reports a checksum of its state after every turn; a mismatch ends the match.

Three notions of "team" are kept apart: the team of a command, whether a human plays a team (a rule, identical everywhere), and the local team, which only affects what is shown and lives outside the state of the rules.

`net::Link` has two implementations, TCP (`net/tcp`) and an in-memory pair (`net/memory_link`), so tests drive two sessions in one process with or without sockets. Everything received is bounds checked; a violation drops the connection.

## Where things are

| Topic | Location |
|---|---|
| Original data formats | `engine/assets` |
| Rules, tiles, items | `engine/game` (the class `Game::Impl` in `game_impl.h`, `tile_rules`, `items`) |
| Rules: scheduler, events, tiles, puddles, public API | `engine/game/game.cpp` |
| Rules: loading a level | `engine/game/game_load.cpp` |
| Rules: commands of the players, replay, checksum | `engine/game/game_commands.cpp` |
| Rules: walking, path finding, the tile under a grunt | `engine/game/game_movement.cpp` |
| Rules: computer control | `engine/game/game_ai.cpp` |
| Rules: combat, ranged weapons, deaths | `engine/game/game_combat.cpp` |
| Rules: tool use | `engine/game/game_tools.cpp` |
| Rules: toys and spells | `engine/game/game_toys.cpp` |
| Rules: items, megaphone, help books | `engine/game/game_items.cpp` |
| Rules: wormholes, switches, bridges, checkpoints, level end | `engine/game/game_triggers.cpp` |
| Rules: traps, spot lights, movers, rolling balls | `engine/game/game_hazards.cpp` |
| Battlez (teams, forts, computer players, curses) | `engine/game/game_battle.cpp` |
| Side bar, cursor, hotkeys | `engine/flow` (`side_bar`, `level_keys.cpp`, `level_pointer.cpp`, `level_overlays.cpp`, `level_minimap.cpp`, `level_sound.cpp`, `keys.h`) |
| Speed mode (`-speed`, `-headless`, autopilot, record/replay) | `app/main.cpp`, `engine/flow` (`autopilot`, `script`, `save_game`) |
| Menus and screens | `engine/frontend` |
| In-game settings menu (F10) | `engine/flow/internal_menu.*` on the shared `re::menu` (anvil), see `docs/internes-menue.md` |
| Mods | `engine/mods` (folders, load order, level changes), `engine/scripting` (Lua), `engine/assets/overlay.*`, `engine/game/mod_commands.cpp`, see `docs/modding.md` |
| Level editor | `engine/editor`, `app/editor.cpp`, see `docs/editor.md` |
| Network games | `engine/net` (protocol, lockstep), `engine/flow` (`net_game`, `session_net`) |
| List of open games | `engine/net` (`lobby_client`, `lan` for the home network, `udp`), `engine/flow` (`online_lobby`, `session_online`), `engine/frontend/join_page.cpp` |
| Lobby server (list of hosted games) | `lobby_server/` (program, Dockerfile), `engine/net/lobby.*` (registry, no sockets), `lobby_protocol.h` (magic, version and port of this game; the packets are `re/lobby_protocol.h` of anvil) |
| Settings file (`gruntz.ini`) | `engine/core` (`display_ini`, `game_options`) on `re::IniFile` of anvil, shared with the launcher; comments and unknown keys stay. `old_settings` takes over the files of versions up to 0.11.0 |
| Installer and game-folder check | `setup/` on `anvil::setup` (the check is reused by the launcher) |
| Launcher | `launcher/` on `anvil::launcher` and `anvil::launcher_ui` (`gruntz.cpp` declares one control per engine switch and ini key; tests enforce it) |
| Tests | `tests/` (one executable, cases registered by name) |

Module notes in German, with evidence for rules and measured values, are in `docs/module-*.md`. All documents are listed in the [index](README.md).

## Testing and tooling

- `tests/` builds `gruntz_test.exe`. Cases that need game data are skipped without it (CI).
- Network tests only ever listen on 127.0.0.1 (anything else makes the Windows firewall open a dialog), and so does the engine in background mode.
- The test process limits its own memory with a job object (`re/mem_limit.h` of anvil).
- A test case that runs longer than `GRUNTZ_TEST_TIMEOUT_S` seconds (default 1800, 0 turns it off) ends the test process with exit code 124 and its name. `tools/build.py` also limits the whole build and the whole test run.
- Windows are created hidden and inputs go through test switches or window messages; tests never use the real keyboard or mouse.
- `tests/test_playthrough.cpp` plays the campaign from the main menu with player commands only, one route file per level in `routes/` (`docs/durchspielen.md`). `tools/route/` is a separate developer tool that searches for routes on copies of the game state; it is not part of the normal build.
- `tools/progress.py` turns the recorded test run into `docs/progress.md` and the progress graph.
- `tools/shots.py` regenerates the screenshots in the README from the engine itself.
- `tools/check.py` runs clang-format, clang-tidy on the changed files and the tests under AddressSanitizer with the tools of Visual Studio 2022 (separate v143 builds, `cmake/ReCheck.cmake`); the pre-push hook calls it, and CI calls it with `--full`, which adds a leak check that runs every test case twice on the debug heap. The XP build with `v141_xp` is untouched by these check builds.
