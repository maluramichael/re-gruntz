# re-gruntz

Eigene Engine für Gruntz (Monolith Productions, 1999) in C++, für Windows XP und nativ für macOS (Apple Silicon, nie Wine). Sie liest die Original-Spieldaten und baut das Spiel nach: kein Code aus der Original-Exe, keine Hooks, keine Original-DLLs. Angaben, die nur für die eigenen Rechner gelten, stehen in `CLAUDE.local.md` (nicht eingecheckt).

## Regeln

- Basisbranch `master`, direkt darauf arbeiten, nur eigene Dateien per Pfad committen (`git add <pfade>`). Pushen erst am Ende einer Karte oder Welle (Playbook HANDBUCH.md Abschnitt 15). Keine Merge-Commits, kein Force-Push.
- Alles Eingecheckte ist öffentlich, auch diese Datei: nie Zugangsdaten, Tokens oder Seriennummern, keine Rechnernamen, internen Adressen oder Benutzerpfade (HANDBUCH.md Abschnitt 33). Was nicht raus soll, liegt unter `.local/` oder in `CLAUDE.local.md` (beide gitignored).
- README, LICENSE (Apache-2.0, dazu NOTICE) und THIRD_PARTY.md sind englisch und öffentlich, `docs/` ist ebenfalls englisch.
- Nie einchecken: Spieldateien, Exes, DLLs, Speicherabbilder, Zugangsdaten. Vor jedem Commit `git status` prüfen.
- Fremde Quellen (Formatbeschreibungen, offene Nachbauten) lesen und sauber nachbauen, Herkunft im Code-Kommentar oder in `docs/` nennen. Nichts aus fremden Klonen ausführen, ohne es gelesen zu haben.
- Belegt und vermutet trennen.
- Docs in `docs/` auf Englisch, keine Em-Dashes.
- Python nur über `uv run --no-project python -I`.

## Pfade

| | |
|---|---|
| Plan, Quellen, Stand | Index `docs/README.md`, `docs/xp-build.md`, Moduldokus `docs/module-*.md` |
| Engine | `engine/` (Bibliothek: `core`, `assets`, `gfx`, `platform`, `scene`), `app/` (gruntz.exe), `tests/` (gruntz_test.exe) |
| Gemeinsamer Code | anvil (`github.com/maluramichael/anvil`), per FetchContent auf festem Tag in `CMakeLists.txt`, nie auf master; heben mit `uv run --no-project python -I tools/anvil_bump.py --to latest --cmd "pwsh -File tools/build.ps1"`. Änderungen daran gehören nach anvil |
| Bauen und testen | `pwsh -File tools/build.ps1` (CMake, VS 2022, `-A Win32 -T v141_xp`) → `.local/bin/`, danach läuft der Test gegen `.local/game` |
| Starten | `.local/bin/gruntz.exe -data .local/game -level 1 [-shot bild.bmp -shot-at 2]` |
| macOS | `sh tools/build-mac.sh -t` (clang, SDL2 über anvil) → `sh tools/build-mac.sh -i` installiert nach `~/Games/gruntz`, `-a` baut `Gruntz.app` nach `/Applications`, `gruntz` ohne Argumente startet das Menü mit den Daten neben dem Programm, Aufbau in `docs/macos.md`; Plattformcode nur in `*_sdl`, `*_mac`, `*_posix` (Mac und Linux), `*_linux` (nur Linux) und `window.cpp`, `*_win32`, `*_dsound` (Windows), Rest über `platform/os.h` |
| Spieldaten lokal | `.local/game/` (gitignored): `GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ`, `*.FNT` aus der eigenen Installation |
| Fremde Quellen | Dizgruntled (MIT), OpenClaw (GPL, nur Formatwissen), gruntz-tomalla (aus der Exe, nur lesen), gruntz-unityverse (MIT) |

## Playbook

Gemeinsames Handbuch und Vorlagen für alle re-Projekte im Nachbarordner `../re-playbook` (`HANDBUCH.md`, `templates/`). Es ist die Quelle der Wahrheit für Renderer, Auflösung und Skalierung, Fenster und Alt+Enter, Maus, Launcher, Installer, CI, Icons, Hintergrundmodus, Tests, Orakel und Filme. Vor Arbeit an so einem Thema den Abschnitt lesen: `pwsh -File ../re-playbook/tools/handbuch.ps1 <Nummer oder Stichwort>` (ohne Argument die Abschnittsliste). Etwas Grundsätzliches, das besser gelöst ist als im Handbuch, per `kb_add` in die Wissensbasis legen (Scope `gruppe:reverse-engineering`, Quelle ist die Karte: was, wo gebaut mit Commit, warum, offen).

## Original: the Ghidra repository

The analysis of the original (`Gruntz.exe` 1.01) lives in the private repository `re-gruntz-ghidra`, cloned next to this one (where to clone it from: knowledge base, `learn --list re-gruntz`, or `CLAUDE.local.md`).

- Before guessing how the original behaves, look it up there: `uv run tools/ghidra.py find <0xaddress|name>`.
- Write what you find out back at once (`tools/ghidra.py name` / `comment`, structs in `types/`, mark guesses with `assumption:`), then add a summary with the address to `docs/` here.
- Never in this repository: Ghidra projects or archives (`*.gpr`, `*.rep`, `*.gar`), decompiled code, original game files.

## graphify

This project has a knowledge graph at graphify-out/ with god nodes, community structure, and cross-file relationships.

Rules:
- For codebase questions, first run `graphify query "<question>"` when graphify-out/graph.json exists. Use `graphify path "<A>" "<B>"` for relationships and `graphify explain "<concept>"` for focused concepts. These return a scoped subgraph, usually much smaller than GRAPH_REPORT.md or raw grep output.
- If graphify-out/wiki/index.md exists, use it for broad navigation instead of raw source browsing.
- Read graphify-out/GRAPH_REPORT.md only for broad architecture review or when query/path/explain do not surface enough context.
- After modifying code, run `graphify update .` to keep the graph current (AST-only, no API cost).
