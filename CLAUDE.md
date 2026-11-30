# re-gruntz

Eigene Engine für Gruntz (Monolith Productions, 1999) in C++, nur für Windows XP (usagi). Sie liest die Original-Spieldaten und baut das Spiel nach: kein Code aus der Original-Exe, keine Hooks, keine Original-DLLs. Vorlage für Aufbau und Arbeitsweise ist `D:/development/projects/re/re-nfsu` (CLAUDE.md, docs/xp-build.md, CMakeLists.txt, engine/, tools/). Tickets: Kanboard-Board "RE Gruntz" (#66), Karte #3254.

## Regeln

- Privates Repo auf vault (`git@vault:maluramichael/re-gruntz.git`), Basisbranch `master`, direkt darauf arbeiten, nur eigene Dateien per Pfad committen (`git add <pfade>`), pushen nach vault ist Auslieferung. Nie öffentlich machen.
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
| Spieldaten lokal | `.local/game/` (gitignored) |
| Screenshots | `~/.claude/screenshots/re-gruntz/3254/` |
| usagi (XP) | vor jedem Start `uv run --no-project D:/development/projects/homelab/xpctl/client/xpctl.py --host 192.168.2.20 lock private-re-gruntz --minutes <n>`, danach `unlock`. Exit 1 heißt belegt: offline weiterarbeiten. |
