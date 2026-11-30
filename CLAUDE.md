# re-gruntz

Eigene Engine für Gruntz (Monolith Productions, 1999) in C++, nur für Windows XP (usagi). Sie liest die Original-Spieldaten und baut das Spiel nach: kein Code aus der Original-Exe, keine Hooks, keine Original-DLLs. Vorlage für Aufbau und Arbeitsweise ist `D:/development/projects/re/re-nfsu` (CLAUDE.md, docs/xp-build.md, CMakeLists.txt, engine/, tools/). Tickets: Kanboard-Board "RE Gruntz" (#66), Karte #3254.

## Regeln

- Hauptrepo auf vault (`git@vault:maluramichael/re-gruntz.git`, volle History), Basisbranch `master`, direkt darauf arbeiten, nur eigene Dateien per Pfad committen (`git add <pfade>`), pushen nach vault ist Auslieferung.
- Öffentlicher Spiegel auf GitHub (`maluramichael/re-gruntz`, Remote `github`), Freigabe Michael 30.11.2026: bereinigte eigene History, je Veröffentlichung ein Snapshot-Commit über `pwsh -File tools/publish-public.ps1` (erst `-DryRun`). Nie direkt nach `github` pushen. Nur `CLAUDE.md`, `.claude/` und `tools/public/deny.txt` bleiben draußen (`tools/public/exclude.txt`); alles andere muss frei von privaten Angaben sein: keine IPs, Rechnernamen, Pfade unter `C:/Users` oder `D:/development`, vault-Pfade, Kartennummern. Rechnerangaben gehören in `.local/machine.json` (Vorlage `tools/machine.example.json`), in Dokus allgemein schreiben ("XP-Testrechner", "Entwicklungsrechner"). Die Sperrliste `tools/public/deny.txt` hält den Push an, wenn doch etwas durchrutscht.
- README, LICENSE (MIT) und THIRD_PARTY.md sind englisch und öffentlich, `docs/` bleibt deutsch.
- Nie einchecken: Spieldateien, Exes, DLLs, Speicherabbilder, Zugangsdaten. `.gitignore` deckt `.local/` ab, vor jedem Commit `git status` prüfen.
- Fremde Quellen (Formatbeschreibungen, offene Nachbauten) lesen und sauber nachbauen, Herkunft im Code-Kommentar oder in `docs/` nennen. Nichts aus fremden Klonen ausführen, ohne es gelesen zu haben. Klone nach `D:/development/projects/_extern/`.
- Belegt und vermutet trennen.
- Docs in `docs/` auf Deutsch, echte Umlaute, keine Em-Dashes.
- Python nur über `uv run --no-project python -I`.
- Falle auf beast: Bash läuft über einen rtk-Hook, der Backslashes in Strings auswertet. Pfade mit Vorwärtsschrägstrichen schreiben (xpctl nimmt `C:/...`) oder Dateien mit dem Write-Werkzeug anlegen.

## Pfade

| | |
|---|---|
| Assets (Quelle, nur lesen) | vault `/tank/games/pc/Gruntz (1999)/`: `Gruntz.iso` (292 MB), `Installed/Gruntz/` (126 MB: `GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ`, `Gruntz.exe`, dazu dgVoodoo-Dateien), `Patches/1_Gruntz101-eng`, `GruntzEd/` (Level-Editor). Michael erlaubt, dort zu suchen und zu kopieren (30.11.2026). Holen z. B. `scp -r "vault:/tank/games/pc/Gruntz (1999)/Installed/Gruntz" .local/game` |
| Plan, Quellen, Stand | `docs/xp-build.md`, Moduldokus `docs/module-*.md` |
| Engine | `engine/` (Bibliothek: `core`, `assets`, `gfx`, `platform`, `scene`), `app/` (gruntz.exe), `tests/` (gruntz_test.exe) |
| Bauen und testen | `pwsh -File tools/build.ps1` (CMake, VS 2022, `-A Win32 -T v141_xp`) → `.local/bin/`, danach läuft der Test gegen `.local/game` |
| Starten | `.local/bin/gruntz.exe -data .local/game -level 1 [-shot bild.bmp -shot-at 2]` |
| Auf usagi starten | `pwsh -File tools/run-xp.ps1 [-ExtraArgs "-level 13"]` (Lock, Exe als `re-gruntz.exe` nach `C:/Games/Gruntz`, Bilder, räumt ab; Angaben aus `.local/machine.json`). Dort liegt Gruntz 1.00 ohne Patch |
| Rechnerangaben | `.local/machine.json` (gitignored): xpctl-Pfad, usagi-Adresse, Lock `private-re-gruntz`, scp-Quelle der Spieldaten, Bilderordner, Identität für GitHub-Snapshots |
| Spieldaten lokal | `.local/game/` (gitignored), holen mit `pwsh -File tools/fetch-game.ps1` |
| Fremde Quellen | `D:/development/projects/_extern/gruntz-dizgruntled` (MIT), `openclaw` (GPL, nur Formatwissen), `gruntz-tomalla` (aus der Exe, nur lesen), `gruntz-unityverse` (MIT) |
| Screenshots | `~/.claude/screenshots/re-gruntz/3254/` |
| usagi (XP) | vor jedem Start `uv run --no-project D:/development/projects/homelab/xpctl/client/xpctl.py --host 192.168.2.20 lock private-re-gruntz --minutes <n>`, danach `unlock`. Exit 1 heißt belegt: offline weiterarbeiten. |
