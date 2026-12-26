# For coding agents

re-gruntz is a new engine in C++ for Gruntz (Monolith Productions, 1999), for Windows XP and later and natively for macOS (Apple Silicon, never through Wine). It reads the data files of the player's own copy and rebuilds the game: no code from the original EXE, no hooks, no original DLLs. People read [CONTRIBUTING.md](CONTRIBUTING.md); this file is the short version for you, plus what you would otherwise search for.

## Hard limits

- Never add game files, original programs, memory dumps or decompiler output, also not renamed or translated line by line. Your user may decompile their own copy and you may read the result to understand the behaviour. Then write down in words what it does, and write new code from that, in the structure of this engine. Name program and address as the source, for example `Gruntz.exe 1.01, 0x00475b30`.
- Never add Ghidra projects or archives (`*.gpr`, `*.rep`, `*.gar`).
- Never download the game or ask for a download. Without game data, work with the tests that need none.
- Do not invent how the original behaves. Look in `docs/`, measure, or ask your user. Keep what is proven apart from what is assumed, and mark a guess as a guess, in the code comment and in the pull request.
- Do not claim a test, a level or a screenshot you did not run. Say what is untested.
- Do not open issues or pull requests without your user having read them.
- Everything checked in is public: no credentials, tokens or serial numbers, no machine names, internal addresses or user paths. Private notes belong under `.local/` or `CLAUDE.local.md` (both ignored by git). Check `git status` before every commit.

## Git

- The base branch is `master`. Commit only your own files, by path (`git add <paths>`). No merge commits, no force push.
- Switch the hooks on in every clone, with the absolute path of the main work tree: `git config core.hooksPath "<main tree>/.githooks"`.

## Build and test

| What | Command |
|---|---|
| Windows: build and test | `pwsh -File tools/build.ps1` (CMake, VS 2022, `-A Win32 -T v141_xp`) builds to `.local/bin/`, then runs the test against `.local/game` |
| macOS | `sh tools/build-mac.sh -t` builds and tests, `-i` installs to `~/Games/gruntz`, `-a` builds `Gruntz.app` into `/Applications` |
| Before a pull request | Windows `pwsh -File tools/check.ps1`, macOS `sh tools/check.sh`; everywhere `uv run --no-project python -I tools/check_files.py` |
| Run | `.local/bin/gruntz.exe -data .local/game -level 1 [-shot picture.bmp -shot-at 2]`; without switches it opens the menu |

Python only through `uv run --no-project python -I <tool>`. Requirements: [docs/building.md](docs/building.md), [docs/macos.md](docs/macos.md). Tests that need game data skip themselves without it, so report the number of skipped cases. Game data in `.local/game/`: `GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ` and `*.FNT` from your own installation.

## Where things are

| Folder | |
|---|---|
| `engine/` | library: `core`, `assets`, `gfx`, `platform`, `scene`, `anim`, `game`, `audio`, `frontend` |
| `app/`, `launcher/`, `setup/` | `gruntz.exe`, the launcher, the installer |
| `tests/` | `gruntz_test.exe`, checks against the real data |
| `routes/` | autopilot routes, one per level |

[docs/architecture.md](docs/architecture.md) shows layers, modules and data flow. Index of all documents: [docs/README.md](docs/README.md); plan and state in [docs/xp-build.md](docs/xp-build.md), one `docs/module-*.md` per module. Many of the older documents are in German.

Shared code lives in [anvil](https://github.com/maluramichael/anvil), pulled by FetchContent on a fixed tag in `CMakeLists.txt`, never on master. Raise it with `uv run --no-project python -I tools/anvil_bump.py --to latest --cmd "pwsh -File tools/build.ps1"`. Changes to that code belong in anvil.

Other people's work (format descriptions, open rebuilds) is read and then written cleanly here, with the origin in a code comment or in `docs/`. Run nothing from a foreign clone without having read it. Known sources: Dizgruntled (MIT), OpenClaw (GPL, format knowledge only), gruntz-tomalla (derived from the EXE, read only), gruntz-unityverse (MIT), see [THIRD_PARTY.md](THIRD_PARTY.md).

## Conventions the compiler does not tell you

- The original behaviour is the default or stays selectable. An improvement is an option.
- A new switch in `app/options.cpp` or a new ini key gets its control in `launcher/gruntz.cpp` in the same commit, or the tests fail.
- Platform code only in `*_sdl`, `*_mac`, `*_posix` (Mac and Linux), `*_linux` (Linux only) and `window.cpp`, `*_win32`, `*_dsound` (Windows); everything else goes through `platform/os.h`. Windows XP has to keep working: 32 bit, no newer imports.
- Windows, tests and `-shot` run unseen and silent (`GRUNTZ_BACKGROUND=1`). A test never opens a visible window.
- Never name a variable `near` or `far`: the Windows headers define both.
- Code comments, commit messages and new documentation in English. No em-dashes in documentation. `docs/progress.*` and the status block in the README are generated, do not edit them.
- One topic per pull request, no unrelated clean-up. Fill in the template, with screenshots when something can be seen.
