# macOS-Build (nativ, SDL2)

Stand 15.12.2026 (Karte #3327). Die Engine baut auf macOS nativ mit clang (Apple Silicon geprüft), ohne Wine, CrossOver oder eine andere Kompatibilitätsschicht. Der Windows-Pfad (XP, GDI, DirectSound, winmm) bleibt, jede Plattform hat genau eine Umsetzung der Plattformteile, CMake wählt sie. Aufbau wie bei re-silver (`docs/macos.md` dort).

## Bauen und starten

```
brew install cmake sdl2
sh tools/build-mac.sh -t        # baut nach .local/bin-mac und lässt gruntz_test gegen ~/Games/gruntz laufen
sh tools/build-mac.sh -i        # kopiert Programm und Routen nach ~/Games/gruntz, neben die Spieldaten
sh tools/build-mac.sh -a        # baut Gruntz.app und legt es nach /Applications (Abschnitt "App bundle")
~/Games/gruntz/gruntz           # ohne Argumente: Spieldaten aus dem Ordner des Programms, Menü (Logo und Intro nur, wenn in gruntz.ini nicht übersprungen)
gruntz -level 5                 # gleich ins Level
gruntz -data <ordner>           # andere Spieldaten
```

Ohne Argumente startet das Menü (Entscheidung 15.12.2026: nicht Level 1). Geprüft in `tests/test_options_mac.cpp`.

Das erste Konfigurieren lädt anvil (gemeinsamer Code, fester Tag in `CMakeLists.txt`) von GitHub und braucht Netz. Gegen einen lokalen anvil-Checkout: `ANVIL_DIR=<pfad> sh tools/build-mac.sh -t`.

Spieldaten (eigene Installation, nie im Repo): ein Ordner mit `GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ`, `*.FNT`, `Gruntz.exe` (nur gelesen, für Texte) und `MOVIEZ/`. Vorgesehen ist `~/Games/gruntz`, die Daten kommen von der Windows-Installation (rsync oder scp), `gruntz` und die Daten liegen nebeneinander. `progress.ini`, `gruntz.ini`, `savegame.txt` und `gruntz.log` entstehen neben dem Programm.

## App bundle

`sh tools/build-mac.sh -a` builds `Gruntz.app` and installs it to `/Applications`; `tools/make-app-mac.sh` alone packs an existing build to `.local/bin-mac/Gruntz.app`. A double click starts the menu, like `gruntz` without arguments. Command line: `/Applications/Gruntz.app/Contents/MacOS/gruntz -level 5`, all switches work.

- **Game data stays outside of the app.** It looks for `GRUNTZ.REZ` in the folder that contains `Gruntz.app`, otherwise it uses `~/Games/gruntz`. `-data <folder>` overrides the data folder.
- **Settings, saves and the log** go to that same folder, never into the bundle: writing there would break the signature, and an update would delete them. The app and `~/Games/gruntz/gruntz` therefore share progress and saves. The rule is `program_directory()` in `engine/core/folders.cpp`, test `app_bundle_directories`.
- **Routes** (`-showcase`) and the licenses are in `Contents/Resources`.
- **SDL** is in `Contents/Frameworks`. SDL2 from Homebrew is sdl2-compat, which loads SDL3 from the folder it is in, so both are copied. The script removes every search path into Homebrew and stops if one is left.
- **Icon:** `app/macos/gruntz.icns`, drawn by `tools/make-icon-mac.sh` from `app/macos/icon.svg`: the motif of the Windows icon, nothing from the game. Launcher and game also set `launcher/art/icon.png` as their window icon (`re::sdl::Window::set_icon`): that is what the Dock shows while they run, also when they are started as bare programs from `~/Games`.
- **Signature:** ad hoc, which is enough on the Mac that built it. `CODESIGN_IDENTITY="Developer ID Application: ..."` signs with a certificate (not tried). There is no notarization.
- **Not a download yet:** the Homebrew libraries need the macOS version they were built for, and the script writes that version into `LSMinimumSystemVersion`. An app for other Macs needs its own SDL build with an older target.

## Local network

macOS 15 and later lets a program into the home network only with the permission "Local Network" (System Settings, Privacy & Security). Measured on macOS 26.6 with a program that is blocked:

| | Blocked |
|---|---|
| TCP to an address of the home network | fails at once, errno 65 (`EHOSTUNREACH`). A computer that is off gives errno 64 instead |
| UDP to one computer, and to 255.255.255.255 | the first packet is accepted but does not arrive, then errno 65 |
| UDP to the broadcast address of the network (x.x.x.255) | works, the answers arrive too |
| The DNS server of the Mac | not blocked (one case, the reason is assumed) |

So a blocked game still shows up in the JOIN list and cannot be joined.

- **Who needs the permission** is the app that started the game, not the game. From `Gruntz.app` it is that app, from another terminal program that program. Apple exempts Terminal and ssh.
- **How macOS recognises the app:** by its bundle identifier and the UUID of its running main program (seen in the system log, `log show --info --predicate 'subsystem == "com.apple.networkextension"'`). An ad hoc signature is enough for the question to appear (tried with an app of ours, which has a small main program that never changes). The stored permission names only the identifier, so a rebuilt `Gruntz.app` should keep it; that was not tried.
- **An app replaced while it runs is blocked,** although the switch is on: macOS then knows only the UUID of the new file. Quit and start the app again. This was the cause in GRU-7148, the app was the terminal program.
- **A shell script as the main program of an app** has no UUID, so the permission can never match.
- `NSLocalNetworkUsageDescription` in `tools/make-app-mac.sh` is the sentence in the question of the system.

## Aufbau der Plattformschicht

| Teil | Windows | macOS |
|---|---|---|
| Typen, Tastencodes | `windows.h` | `re/os.h` (anvil): `RECT`, `HWND`, `VK_*` mit denselben Werten |
| Fenster, Eingabe, Bild | `re::win32::Window` (anvil::win32), Zeichentasten `[ ] - + =` nach dem getippten Zeichen (`platform/game_window_win32.cpp`) | `re::sdl::Window` (anvil::sdl), Zeichentasten nach dem Tastennamen von SDL und das Dock-Symbol (`platform/game_window_sdl.cpp`); gemeinsam ist `platform/game_window.cpp` |
| Ton | `re::win32::AudioOutput` (anvil) | `re::sdl::AudioOutput` (anvil); `audio/audio_device.cpp` is the same for both, the audio thread pulls the mixer |
| Musik (XMI) | `audio/music_player_win32.cpp` (midiOut) | `audio/music_player_mac.cpp`: derselbe Sequenzer, Nachrichten an den DLS-Synthesizer von Apple (AudioToolbox, `gs_instruments.dls` des Systems) |
| Dateien | `re/file.h` von anvil | ebenso (mmap, `/` als Trenner) |
| Netz | Winsock | BSD-Sockets, dieselbe Datei `net/tcp.cpp` mit kleiner Schicht oben |
| Start | `WinMain` | `main(argc, argv)`, `re::set_command_line` |

Gemeinsamer Code kennt nur `platform/win_types.h` und `platform/window.h`. Aufruf von `gruntz.exe` und `gruntz` ist sonst derselbe, mit allen Schaltern (`-shot`, `-script`, `-headless`, `-solve`, `-showcase` und so weiter).

## Eigenheiten

- Alle Größen sind echte Pixel. Auf Retina ist das Fenster in Punkten halb so groß, die Ganzzahl-Skalierung bleibt ganzzahlig. Das Bild kommt in Fenstergröße bei anvil an (das Spiel passt es selbst mit `fit_view` ein), `Window::present` streckt auf das Zielrechteck.
- Option+Enter, Alt+Enter und Cmd+Enter wechseln Fenster und Vollbild. "Exklusiv" gibt es nicht (kein Wechsel des Bildschirmmodus), Vollbild ist immer randlos.
- Hintergrundmodus (`GRUNTZ_BACKGROUND=1`, von `-shot`, `-quit`, `-script`, `-headless` gesetzt): Fenster versteckt, kein Dock-Eintrag, kein Ton, keine Musik, Maus nie gefangen.
- clang läuft mit `-ffp-contract=off`, damit die Gleitkommarechnung nicht durch Fused-Multiply-Add von MSVC x86 abweicht.
- `Cmd` zählt nicht als Strg im Spiel.

## Belegt

- Dasselbe Bild wie Windows: `-level 1 -headless -shot a.bmp -shot-at 5` ergibt auf dem Mac und mit der Windows-Exe byte-gleiche Dateien (SHA-256 gleich).
- `gruntz_test` gegen die Spieldaten (15.12.2026, Apple Silicon): 329 Fälle, 0 Fehler, 0 übersprungen (nach dem Rebase auf die Musik-Commits mit dls.cpp). Darin laufen alle 36 Level mit den Routen durch.
- Ton und Musik öffnen ihre Geräte (SDL 22050 Hz, Apple-DLS-Synthesizer); Position und Stopp sind im Test `device_silent_audio_and_music` belegt, ohne etwas auszugeben.
- Der Windows-Pfad baut mit demselben Stand unter MSVC v141_xp mit `/W4 /WX` und besteht dort die Testsuite (355 Fälle; die Setup- und Launcher-Fälle brauchen die Exes neben `gruntz_test.exe`, wie `tools/build.py` sie ablegt, und bestehen dann).

## Internes Menü (F10)

Das Menü im Spiel (Einstellungen, Save und Load) lässt sich auch mit der Maus bedienen, auf dem Mac wie unter Windows: Die Maus über einer Zeile wählt sie, ein Linksklick in der rechten Fensterhälfte hebt den Wert (Schalter und Save/Load wie Enter), in der linken senkt er ihn, ein Rechtsklick senkt immer, ein Klick auf einen Reiter wechselt ihn, ein Klick neben das Fenster schließt es. Der Reiter Picture stellt Fenster, randlos oder Vollbild, die Skalierung (ganze Pixel oder stufenlos) und die Ränder (unscharf oder schwarz) ein, sofort wirksam und in `gruntz.ini` gemerkt. Solange es offen ist, zeigt das Spiel den Zeiger des Systems statt des eigenen (`Session::game_cursor`). Test: `menu_mouse` in `tests/test_internal_menu.cpp`.

## Tests

`gruntz_test` läuft auf dem Mac ohne die Fälle, die Win32 selbst prüfen: `test_display` und ein Fall aus `test_hotkeys` (Fensternachrichten), `test_setup`, `test_showcase` und der Vergleich mit den Aufnahmen des Originals (`test_original*`, die Aufnahmen gibt es nur auf dem Windows-Rechner).

## Offen

- App bundle for other Macs: Developer ID signature, notarization, SDL built for older macOS versions.
- The launcher (`re-gruntz-launcher`, window by SDL) is built into `.local/bin-mac` too. No setup (Win32).
- Nicht geprüft: das sichtbare Fenster, Maus, Option+Enter, die Klangfarbe der Musik. Das ist beim ersten Start von Hand zu prüfen.
- Fehlende Plattformtests für Fenster (Fenstermodi, Mausfang) unter macOS.
- Spielstände und Einstellungen liegen im Spielordner statt in `~/Library/Application Support`.
- Gamepad, VSync.

## Checks before a push

On macOS `.githooks/pre-push` runs `tools/check.sh` in place of `tools/check.py`: clang-format over all files, clang-tidy with the rules of `.clang-tidy` over the changed `.cpp`, a build with AddressSanitizer and its tests without game data, then `tools/sauber.py --gate`. Findings in code that Windows never compiles are counted in `.sauber-basis-posix.json` (`uv run --no-project python -I tools/sauber.py --only tidy --update` writes it). The tools come through `uvx` in fixed versions. `sh tools/check.sh --fix` formats, `--all` lints every file. A tree that passed is not checked twice.

Only Windows and the CI check for leaks, 32 bit and the files that only the Windows build compiles. clang-tidy is 19.1.0.1 here and 19.1.5 in the CI, and a few checks that misfire on macOS are off (`TIDY_OFF` in the script), so the CI can still find something.
