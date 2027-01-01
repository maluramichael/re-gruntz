# For coding agents

re-gruntz is an unofficial fan-made engine for Gruntz (Monolith Productions, 1999), written from scratch in C++, for Windows XP and later and natively for macOS (Apple Silicon) and Linux (never through Wine). It reads the data files of the player's own copy and runs the game mechanics with its own code: no code from the original EXE, no hooks, no original DLLs. People read [CONTRIBUTING.md](CONTRIBUTING.md); this file is the short version for you, plus what you would otherwise search for.

## Hard limits

- Never add game files, original programs or decompiler output, also not renamed or translated line by line. Your user may decompile their own copy and you may read the result to understand the behaviour. Then write down in words what it does, and write new code from that, in the structure of this engine. Name program and address as the source, for example `Gruntz.exe 1.01, 0x00475b30`.
- Never download the game or ask for a download. Without game data, work with the tests that need none.
- Do not invent how the original behaves. Look in `docs/`, measure, or ask your user. Mark what is a guess as a guess, in the code comment and in the pull request.
- Do not claim a test, a level or a screenshot you did not run. Say what is untested.
- Do not open issues or pull requests without your user having read them.

## Git

- Everything checked in is public: no credentials, tokens or serial numbers, no machine names, internal addresses or user paths. Private notes belong under `.local/` or `CLAUDE.local.md` (both ignored by git). Check `git status` before every commit.
- Never add memory dumps, Ghidra projects or archives (`*.gpr`, `*.rep`, `*.gar`). Keep what is proven apart from what is assumed.
- The base branch is `master`. Commit only your own files, by path (`git add <paths>`). No merge commits, no force push. The one exception is a contributor's pull request: its commits keep their SHAs, and if `master` moved on, `master` is merged into the pull request's branch.
- Switch the hooks on in every clone, with the absolute path of the main work tree: `git config core.hooksPath "<main tree>/.githooks"`.

## Build and test

| What | Command |
|---|---|
| Windows: build and test | `uv run --no-project python -I tools/build.py` (CMake, VS 2022, `-A Win32 -T v141_xp`) builds to `.local/bin/`, then runs the test against `.local/game` |
| macOS | `sh tools/build-mac.sh -t` builds and tests, `-i` installs to `~/Games/gruntz`, `-a` builds `Gruntz.app` into `/Applications` |
| Linux | `sh tools/build-linux.sh -t` builds and tests, `-i` installs game and launcher to `~/Games/gruntz` ([docs/linux.md](docs/linux.md)) |
| Before a pull request | Windows `uv run --no-project python -I tools/check.py`, macOS `sh tools/check.sh`; everywhere `uv run --no-project python -I tools/check_files.py` |
| Tests of a change | `uv run --no-project python -I tools/affected.py` lists the cases your change can break, each with its reason; `--run` builds and runs them (`--explain <case>`, `--full`; how it chooses: the head of [tools/affected.py](tools/affected.py)) |
| Run | `.local/bin/gruntz.exe -data .local/game -level 1 [-shot picture.bmp -shot-at 2]`; without switches it opens the menu |

Python only through `uv run --no-project python -I <tool>`. Requirements: [docs/building.md](docs/building.md), [docs/macos.md](docs/macos.md), [docs/linux.md](docs/linux.md). Tests that need game data skip themselves without it, so report the number of skipped cases. Game data in `.local/game/`: `GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ` and `*.FNT` from your own installation.

## Where things are

| Folder | |
|---|---|
| `engine/` | library: `core`, `assets`, `mods`, `gfx`, `platform`, `scene`, `anim`, `game`, `audio`, `frontend`, `flow`, `scripting` |
| `app/`, `launcher/`, `setup/` | `gruntz.exe`, the launcher, the installer |
| `tests/` | `gruntz_test.exe`, checks against the real data |
| `routes/` | autopilot routes, one per level |

[docs/architecture.md](docs/architecture.md) shows layers, modules and data flow. Index of all documents: [docs/README.md](docs/README.md); plan and state in [docs/xp-build.md](docs/xp-build.md), one `docs/module-*.md` per module. Many of the older documents are in German.

Shared code lives in [anvil](https://github.com/maluramichael/anvil), pulled by FetchContent on a fixed tag in `CMakeLists.txt`, never on master. Raise it with `uv run --no-project python -I tools/anvil_bump.py --to latest --cmd "uv run --no-project python -I tools/build.py"`. Changes to that code belong in anvil.

Other people's work (format descriptions, open engines) is read and then written cleanly here, with the origin in a code comment or in `docs/`. Run nothing from a foreign clone without having read it. Known sources: Dizgruntled (MIT), OpenClaw (GPL, format knowledge only), gruntz-tomalla (derived from the EXE, read only), gruntz-unityverse (MIT), see [THIRD_PARTY.md](THIRD_PARTY.md).

## Code quality

Write simple, direct code that reads from top to bottom, and leave every place you work in a little cleaner than you found it. Read these two before larger work, they hold for all our game engines: [50 C++ mistakes and how to avoid them](https://github.com/maluramichael/anvil/blob/master/docs/cpp-rules.md) and [clean code](https://github.com/maluramichael/anvil/blob/master/docs/clean-code.md) (structure, managers, ECS, call chains, comments). What this file says about this project goes first.

- Search before you write: use or extend the helper that exists. The same logic or value in two places becomes one, when both change for the same reason.
- Do not let huge files and functions grow. Put new code into a file of its own and move out the part you work on, by topic.
- Every resource has one owner that frees it. No `new`, `delete` or `malloc`, a raw pointer never owns, every member has a value where it is declared.
- Game files, saves and network data are untrusted: check sizes, counts, offsets and nesting before you allocate, index or loop. Broken data throws an exception that names the file, it never crashes.
- No chains like `a->b()->c()->d()`: pass in what is needed. Name a class after what it does, not `Manager`, `Helper` or `Util`.
- A variable earns its line when it names something new, is used more than once or is expensive. No leftovers in the diff.
- A comment says only what the code cannot: a trap, a reason, the source of a fact, an oddity of the original. Never what the next line does. Comments get old, so read the code itself, and change or delete the comment together with the code.
- A clean-up changes no behaviour and gets its own commit. Anything larger or elsewhere: tell your user and suggest a pull request of its own.
- Changed a lot? Run the tests of the modules you changed and of those that use them, and compare with the state before. A test that passed before and fails now is yours to fix, not to adapt or skip.
- Everything others see is in English: code, names, comments, commits, branches, issues, pull requests, reviews, messages to other developers and their agents. What you talk about with your own user is up to you.

## Conventions the compiler does not tell you

- The original behaviour is the default or stays selectable. An improvement is an option.
- A new setting (ini key) gets its control in `launcher/gruntz.cpp` in the same commit, or the tests fail. A developer switch in `app/options.cpp` gets a line in [docs/launcher.md](docs/launcher.md) and an entry in `command_line_only` in `tests/test_launcher.cpp`.
- Platform code only in `*_sdl`, `*_mac`, `*_posix` (Mac and Linux), `*_linux` (Linux only) and `*_win32`, `*_dsound` (Windows); everything else goes through `platform/win_types.h` (`re/os.h` of anvil). Windows XP has to keep working: 32 bit, no newer imports.
- Windows, tests and `-shot` run unseen and silent (`GRUNTZ_BACKGROUND=1`). A test never opens a visible window.
- Never name a variable `near` or `far`: the Windows headers define both.
- Code comments, commit messages and new documentation in English. No em-dashes in documentation. `docs/progress.*` and the status block in the README are generated, do not edit them.
- One topic per pull request. Clean-up of the code you touch belongs to it as its own commit, other clean-up does not ([Code quality](#code-quality)). Fill in the template, with screenshots when something can be seen.
