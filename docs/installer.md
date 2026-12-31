# Setup and automatic build

`re-gruntz-setup.exe` is one program with everything inside: engine, launcher and licence texts, no game files. It installs for the signed-in user only and needs no administrator rights. Window, switches, installing and uninstalling come from [`anvil::setup`](https://github.com/maluramichael/anvil/blob/master/docs/setup.md). `setup/setup.cpp` only describes this game (`re::setup::Spec`), and `anvil_add_setup` in `setup/CMakeLists.txt` packs the files.

## What the setup does

1. Gruntz folder: filled in from the own Apps entry (value `GruntzDir`), otherwise empty, "Browse..." chooses it. The registry of stores is not read: whether and under which name GOG or Steam have Gruntz is not checked.
2. Check (`setup/game_check.cpp`, the launcher uses it too): without `GRUNTZ.REZ` and `GRUNTZ.VRZ` there is no Install. Then the SHA-256 of `Gruntz.exe` and `GRUNTZ.REZ` are compared with the known versions. For an unknown one the window shows both hashes and asks before it installs.
3. Install, or Update when re-gruntz is already there: `re-gruntz.exe`, `re-gruntz-launcher.exe`, `LICENSE.txt`, `NOTICE.txt`, `THIRD_PARTY.txt`, `OFL-Archivo.txt` (the font of the launcher) and a copy of the setup go to `%LOCALAPPDATA%\Programs\re-gruntz` or the folder in the field "Install to". The next setup finds that folder again. The Start menu gets `re-gruntz` (the launcher) and `re-gruntz (direct)` (`re-gruntz.exe -data <game folder>`), the desktop a link on request, and Windows an entry in its list of programs (`HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\re-gruntz`).
4. Films: the setup looks for `MOVIEZ\GRUNTZ.FEC`, else `GRUNTZLO.FEC`, in the folder of `/movies`, then in the game folder, then on every CD drive, and copies the file to `MOVIEZ` in the install folder, where the engine finds it. This has a progress bar and Cancel. After Cancel everything is as it was before. Without a film the installation goes on, the log says so.
5. Uninstall (button or Windows settings) deletes what the setup wrote: programs, licence texts, the copied films, links, the Apps entry, and `gruntz.log`. Settings (`*.ini`), saved games and `mods` stay, and then the folder stays too. The copy of the setup deletes itself shortly after its end.

The setup creates, patches and rebuilds no file of the original game. The film file is the only one it touches, and it copies it unchanged from the player's own folder or CD.

## Silent

| Switch | |
|---|---|
| `/S` | no window and no question |
| `/game <folder>` | the Gruntz folder, a full path |
| `/dir <folder>` | the install folder; without it the one of the last installation, else the default |
| `/desktop` | link on the desktop |
| `/force` | an unknown version too |
| `/movies <folder>` | a folder with `MOVIEZ\GRUNTZ.FEC` instead of the CD |
| `/uninstall` | uninstall |
| `/testroot <folder>` | for tests: everything goes below this folder, with a registry key of its own |

Exit codes: 0 done, 1 failed, 2 unknown version without `/force`, 3 no game data in the folder. Log: `%TEMP%\re-gruntz-setup.log`. `-background -shot <png> -quit` writes a picture of the window without showing it.

## Portable zip

`uv run --no-project python -I tools/build_setup.py --portable` also packs `.local/bin/re-gruntz-<version|dev>-portable.zip` with one folder `re-gruntz/`: `re-gruntz.exe`, `re-gruntz-launcher.exe`, `LICENSE.txt`, `NOTICE.txt`, `THIRD_PARTY.txt`, `OFL-Archivo.txt` and a generated `README.txt`. The names are those the setup installs. No installer, no registry entry, no admin rights: settings and saves stay beside the program. The engine only reads the value `GruntzDir` of an installed setup. The folder of the original comes from the launcher, from `re-gruntz.exe -data <folder>`, or is the folder the programs lie in. The workflow keeps the zip as artifact `re-gruntz-portable` and attaches it to a release.

## Known versions

| Version | Source | SHA-256 of `Gruntz.exe` | SHA-256 of `GRUNTZ.REZ` |
|---|---|---|---|
| 1.00 | CD (`GAME/GRUNTZ.EXE`) | `6e319f07...115868bb7` | `f5ec3c77...d2d76d92` |
| 1.01 | patch `1_Gruntz101-eng` | `ef636e84...e52b2228d4` | as 1.00 |

The full values are in `setup/game_check.cpp`, measured on 2026-12-05. Other languages and re-releases count as unknown.

## Build and publish

- `uv run --no-project python -I tools/build.py [--version 0.1.0]` builds the setup too, to `.local/bin/re-gruntz-setup.exe`. Without `--version` the last number in the CMake cache stays (`GRUNTZ_VERSION`).
- `uv run --no-project python -I tools/build_setup.py [--version 0.1.0] [--full]`: the same steps as on GitHub, tests against an empty folder (cases with `GRUNTZ_TEST_DATA` are skipped), with `--full` also against `.local/game`.
- `.github/workflows/build.yml` (from the playbook template): on every push to `master` the job `build` on `windows-2022` installs v141_xp and SDK 7.1A and keeps the setup as an artifact, the job `linux` builds the Linux archive and starts it on Debian 12 ([linux.md](linux.md#archive)). A tag `v*` makes a GitHub release with both (job `release`).
- `uv run --no-project python -I tools/release.py [--dry-run]` tags `v<version of CMakeLists.txt>`. Before that it checks the state, `tools/release-notes.md` (number and "## New since") and the green build with its artifacts. The workflow does the rest.

## Tests

- `tests/test_setup.cpp` (Windows) runs the built setup with `/testroot`, in folders with umlauts: the exit codes, install with `/dir`, `/desktop` and `/movies`, uninstall, the installed copy that deletes itself, and an update over the files, links and registry values of a setup up to 0.11.0, with settings, a saved game and a mod that have to stay.
- `tests/test_game_check.cpp`: a folder without game data, and the local data as version 1.01.
- By hand on 2026-12-31 (Windows 11, GRU-6581): release 0.9.0 installed silently, then this setup. Same folder, one Apps entry, `GruntzDir`, `gruntz.ini` and `savegame.txt` unchanged, the film copied (119,597,073 bytes). The installed engine started without `-data` and wrote a picture of level 1. After `/uninstall` only `gruntz.ini` was left (the save was taken away by hand before).
- Not checked: the setup on Windows XP. `tools/xp_check.py` checks its imports only.
