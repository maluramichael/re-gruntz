# Setup und automatischer Build (Stand 06.12.2026, Karte 3353)

Nach re-sacredgold `setup/` und `docs/installer.md` (Playbook HANDBUCH.md Abschnitte 12 und 13). Eigenes Win32-Programm statt Installer-Baukasten, Engine als Ressource, Prüfung der Spielfassung per Hash, Protokoll in `%TEMP%`. Seit Karte 3331 bringt das Setup auch den Launcher mit (`docs/launcher.md`).

## Was das Setup tut

`re-gruntz-setup.exe` (Quellen in `setup/`) ist ein Dialog, gebaut wie die Engine (v141_xp, statische Runtime, Subsystem 5.01, Manifest `asInvoker`). Es enthält `gruntz.exe` als `RCDATA` 2000 und `re-gruntz-launcher.exe` als 2001, keine Spieldateien. Dazu `LICENSE`, `NOTICE` und `THIRD_PARTY.md` (2002 bis 2004) und die Lizenz der Schrift im Launcher (2005), installiert als `LICENSE.txt`, `NOTICE.txt`, `THIRD_PARTY.txt` und `OFL-Archivo.txt` neben dem Programm.

1. Gruntz-Ordner: vorbelegt aus dem eigenen Apps-Eintrag (Wert `GruntzDir`), sonst leer, "Browse..." wählt ihn. Keine Händler-Registry: ob und unter welcher Kennung Gruntz bei GOG oder Steam liegt, ist nicht geprüft.
2. Prüfung (`setup/game_check.cpp`): `GRUNTZ.REZ` und `GRUNTZ.VRZ` müssen da sein, sonst bleibt Installieren aus. Danach SHA256 von `Gruntz.exe` und `GRUNTZ.REZ` gegen die bekannten Fassungen. Unbekannt: Hinweis mit beiden Hashes, Installieren erst nach Rückfrage.
3. Installieren nach `%LOCALAPPDATA%\Programs\re-gruntz`: `re-gruntz.exe`, `re-gruntz-launcher.exe`, Kopie des Setups (für die Deinstallation), Verknüpfung `re-gruntz` im Startmenü und auf Wunsch auf dem Desktop (auf den Launcher, ohne Argumente), `re-gruntz (direct)` im Startmenü (`re-gruntz.exe -data "<Spielordner>"`), Apps-Eintrag unter `HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\re-gruntz`.
4. Deinstallieren (Knopf oder Apps-Eintrag): Engine, Launcher, Verknüpfungen, `gruntz.log` und Apps-Eintrag weg. `gruntz.ini` und `launcher.ini` bleiben, dann bleibt auch der Ordner. Die Setup-Kopie löscht sich über ein kurz wartendes `cmd`.

Filme (Karte 3265): Beim Installieren sucht das Setup `MOVIEZ\GRUNTZ.FEC` (sonst `GRUNTZLO.FEC`), zuerst in `/movies`, dann im Spielordner, dann auf jedem CD-Laufwerk. Es kopiert die Datei nach `<Installationsordner>\MOVIEZ`, wo die Engine sie neben sich findet. Ohne Datei geht die Installation ohne Filme weiter (Protokoll). Beim Deinstallieren wird die Kopie entfernt.

The setup creates, patches and rebuilds no file of the original game. The film file is the only one it touches, and it copies it unchanged from the player's own folder or CD.

Still: `re-gruntz-setup.exe /S /game <ordner> [/desktop] [/force] [/movies <ordner>]` und `/S /uninstall`. Exitcodes 0 ok, 1 Fehler, 2 unbekannte Fassung ohne `/force`, 3 keine Spieldaten. Protokoll in `%TEMP%\re-gruntz-setup.log`.

## Portable zip

`uv run --no-project python -I tools/build_setup.py --portable` also packs `.local/bin/re-gruntz-<version|dev>-portable.zip` with one folder `re-gruntz/`: `re-gruntz.exe`, `re-gruntz-launcher.exe`, `LICENSE.txt`, `NOTICE.txt`, `THIRD_PARTY.txt`, `OFL-Archivo.txt` and a generated `README.txt`. The names are those the setup installs. No installer, no registry entry, no admin rights: settings and saves stay beside the program. The engine only reads the value `GruntzDir` of an installed setup. The folder of the original comes from the launcher, from `re-gruntz.exe -data <folder>`, or is the folder the programs lie in. The workflow keeps the zip as artifact `re-gruntz-portable` and attaches it to a release.

## Bekannte Fassungen

| Fassung | Quelle | SHA256 `Gruntz.exe` | SHA256 `GRUNTZ.REZ` |
|---|---|---|---|
| 1.00 | CD (`GAME/GRUNTZ.EXE`) | `6e319f07...115868bb7` | `f5ec3c77...d2d76d92` |
| 1.01 | Patch `1_Gruntz101-eng` | `ef636e84...e52b2228d4` | wie 1.00 |

Volle Werte in `setup/game_check.cpp`, gemessen am 05.12.2026. Andere Sprachen und Wiederveröffentlichungen meldet das Setup als unbekannt.

## Bauen und veröffentlichen

- `uv run --no-project python -I tools/build.py [--version 0.1.0]`: baut auch das Setup nach `.local/bin/re-gruntz-setup.exe`; ohne `--version` bleibt die zuletzt gesetzte Nummer im CMake-Cache (`GRUNTZ_VERSION`).
- `uv run --no-project python -I tools/build_setup.py [--version 0.1.0] [--full]`: derselbe Ablauf wie auf GitHub, Tests gegen einen leeren Ordner (Fälle mit `GRUNTZ_TEST_DATA` werden übersprungen), mit `--full` zusätzlich gegen `.local/game`.
- `.github/workflows/build.yml` (from the playbook template): on every push to `master` the job `build` on `windows-2022` installs v141_xp and SDK 7.1A and keeps the setup as an artifact, the job `linux` builds the Linux archive and starts it on Debian 12 ([linux.md](linux.md#archive)). A tag `v*` makes a GitHub release with both (job `release`).
- `uv run --no-project python -I tools/release.py [--dry-run]`: taggt `v<Version aus CMakeLists.txt>`, vorher prüft es Stand, `tools/release-notes.md` (Versionsnummer und "## New since") und den grünen Build samt Artefakten. Den Rest macht der Workflow.

## Tests (06.12.2026, Windows 11)

- `gruntz_test`: `setup_sha256_and_missing` (SHA256 von "abc", leerer Ordner), `setup_known_version` (lokale Daten als 1.01 erkannt), `setup_quiet_exit_codes` (das Setup selbst: leerer Ordner 3, fremde Dateien 2).
- Ohne Spieldaten: 139 Fälle, 123 übersprungen, 0 Fehler.
- Von Hand still installiert (`/S /game .local/game`, Exit 0): Ordner mit `re-gruntz.exe` und Setup-Kopie, Apps-Eintrag mit `GruntzDir`, Startmenü-Verknüpfung mit `-data` und eigenem Icon. Die installierte Engine lädt Level 1 und speichert ein Bild. `/S /uninstall` (Exit 0): Ordner, Apps-Eintrag und Startmenü-Ordner weg.
- Nicht geprüft: Fenster des Setups von Hand, Start unter Windows XP.
