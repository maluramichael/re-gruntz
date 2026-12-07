# re-gruntz

Eigene Engine für Gruntz (Monolith Productions, 1999) in C++, nur für Windows XP (XP-Testrechner). Sie liest die Original-Spieldaten und baut das Spiel nach: kein Code aus der Original-Exe, keine Hooks, keine Original-DLLs. Vorlage für Aufbau und Arbeitsweise ist `<projekte>/re/re-nfsu` (CLAUDE.md, docs/xp-build.md, CMakeLists.txt, engine/, tools/). Tickets: Kanboard-Board "RE Gruntz" (#66), Karte #3254.

## Regeln

- Remote `origin` mit zwei Push-Adressen: Server (`git@server:maluramichael/re-gruntz.git`) zuerst, dann GitHub (`maluramichael/re-gruntz`). Ein `git push` liefert an beide aus. Basisbranch `master`, direkt darauf arbeiten, nur eigene Dateien per Pfad committen (`git add <pfade>`). Pushen erst am Ende einer Karte oder Welle (Playbook re-playbook HANDBUCH.md Abschnitt 15). Kein Force-Push mehr (der einmalige Umstieg von Snapshots auf die echte History war am 05.12.2026).
- GitHub zeigt die normale History (Entscheidung Projektinhaber 05.12.2026). Alles Eingecheckte ist öffentlich, auch diese Datei: nie Zugangsdaten, Tokens oder Seriennummern. Interne Angaben (Rechnernamen, Pfade, Kartennummern) dürfen öffentlich sein. Was nicht raus soll, liegt unter `.local/` (gitignored), Rechnerangaben in `.local/machine.json` (Vorlage `tools/machine.example.json`).
- README, LICENSE (MIT) und THIRD_PARTY.md sind englisch und öffentlich, `docs/` bleibt deutsch.
- Nie einchecken: Spieldateien, Exes, DLLs, Speicherabbilder, Zugangsdaten. `.gitignore` deckt `.local/` ab, vor jedem Commit `git status` prüfen.
- Fremde Quellen (Formatbeschreibungen, offene Nachbauten) lesen und sauber nachbauen, Herkunft im Code-Kommentar oder in `docs/` nennen. Nichts aus fremden Klonen ausführen, ohne es gelesen zu haben. Klone nach `<projekte>/_extern/`.
- Belegt und vermutet trennen.
- Docs in `docs/` auf Deutsch, echte Umlaute, keine Em-Dashes.
- Python nur über `uv run --no-project python -I`.
- Falle auf Build-Rechner: Bash läuft über einen rtk-Hook, der Backslashes in Strings auswertet. Pfade mit Vorwärtsschrägstrichen schreiben (xpctl nimmt `C:/...`) oder Dateien mit dem Write-Werkzeug anlegen.

## Pfade

| | |
|---|---|
| Assets (Quelle, nur lesen) | Server `/pfad/Gruntz (1999)/`: `Gruntz.iso` (292 MB), `Installed/Gruntz/` (126 MB: `GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ`, `Gruntz.exe`, dazu dgVoodoo-Dateien), `Patches/1_Gruntz101-eng`, `GruntzEd/` (Level-Editor). Projektinhaber erlaubt, dort zu suchen und zu kopieren (30.11.2026). Holen z. B. `scp -r "server:/pfad/Gruntz (1999)/Installed/Gruntz" .local/game` |
| Plan, Quellen, Stand | `docs/xp-build.md`, Moduldokus `docs/module-*.md` |
| Engine | `engine/` (Bibliothek: `core`, `assets`, `gfx`, `platform`, `scene`), `app/` (gruntz.exe), `tests/` (gruntz_test.exe) |
| Bauen und testen | `pwsh -File tools/build.ps1` (CMake, VS 2022, `-A Win32 -T v141_xp`) → `.local/bin/`, danach läuft der Test gegen `.local/game` |
| Starten | `.local/bin/gruntz.exe -data .local/game -level 1 [-shot bild.bmp -shot-at 2]` |
| Auf XP-Testrechner starten | `pwsh -File tools/run-xp.ps1 [-ExtraArgs "-level 13"]` (Lock, Exe als `re-gruntz.exe` nach `C:/Games/Gruntz`, Bilder, räumt ab; Angaben aus `.local/machine.json`). Dort liegt Gruntz 1.00 ohne Patch |
| Rechnerangaben | `.local/machine.json` (gitignored): xpctl-Pfad, XP-Testrechner-Adresse, Lock `private-re-gruntz`, scp-Quelle der Spieldaten, Bilderordner |
| Spieldaten lokal | `.local/game/` (gitignored), holen mit `pwsh -File tools/fetch-game.ps1` |
| Fremde Quellen | `<projekte>/_extern/gruntz-dizgruntled` (MIT), `openclaw` (GPL, nur Formatwissen), `gruntz-tomalla` (aus der Exe, nur lesen), `gruntz-unityverse` (MIT) |
| Screenshots | `<bilder>/re-gruntz/3254/` |
| XP-Testrechner (XP) | vor jedem Start `uv run --no-project <projekte>/homelab/xpctl/client/xpctl.py --host xp-testrechner lock private-re-gruntz --minutes <n>`, danach `unlock`. Exit 1 heißt belegt: offline weiterarbeiten. |

## Playbook (gemeinsames Handbuch aller re-Projekte, Projektinhaber, 06.12.2026)

Gemeinsames Handbuch und Vorlagen für alle re-Projekte: `<projekte>/re/re-playbook` (`HANDBUCH.md`, `templates/`). Es ist die Quelle der Wahrheit für Renderer, Auflösung und Skalierung, Fenster und Alt+Enter, Maus, Launcher, Installer, CI, Icons, Hintergrundmodus, Tests, Orakel und Filme. Vor Arbeit an so einem Thema den Abschnitt lesen: `pwsh -File <projekte>/re/re-playbook/tools/handbuch.ps1 <Nummer oder Stichwort>` (ohne Argument die Abschnittsliste). Etwas Grundsätzliches, das besser gelöst ist als im Handbuch, als Datei nach `<projekte>/re/re-playbook/.inbox/` legen (`<JJJJMMTT-HHMM>-<projekt>-<thema>.md`: was, wo gebaut mit Commit, warum, offen). Die Session `private-re-playbook` ordnet es ein und meldet Widersprüche.

## graphify

This project has a knowledge graph at graphify-out/ with god nodes, community structure, and cross-file relationships.

Rules:
- For codebase questions, first run `graphify query "<question>"` when graphify-out/graph.json exists. Use `graphify path "<A>" "<B>"` for relationships and `graphify explain "<concept>"` for focused concepts. These return a scoped subgraph, usually much smaller than GRAPH_REPORT.md or raw grep output.
- If graphify-out/wiki/index.md exists, use it for broad navigation instead of raw source browsing.
- Read graphify-out/GRAPH_REPORT.md only for broad architecture review or when query/path/explain do not surface enough context.
- After modifying code, run `graphify update .` to keep the graph current (AST-only, no API cost).
