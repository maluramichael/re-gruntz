# macOS-Build (nativ, SDL2)

Stand 15.12.2026 (Karte #3327). Die Engine baut auf macOS nativ mit clang (Apple Silicon geprüft), ohne Wine, CrossOver oder eine andere Kompatibilitätsschicht. Der Windows-Pfad (XP, GDI, DirectSound, winmm) bleibt, jede Plattform hat genau eine Umsetzung der Plattformteile, CMake wählt sie. Aufbau wie bei re-silver (`docs/macos.md` dort).

## Bauen und starten

```
brew install cmake sdl2
sh tools/build-mac.sh -t        # baut nach .local/bin-mac und lässt gruntz_test gegen ~/Games/gruntz laufen
sh tools/build-mac.sh -i        # kopiert Programm und Routen nach ~/Games/gruntz, neben die Spieldaten
~/Games/gruntz/gruntz           # ohne Argumente: Spieldaten aus dem Ordner des Programms, Menü (Logo und Intro nur, wenn in options.ini nicht übersprungen)
gruntz -level 5                 # gleich ins Level
gruntz -data <ordner>           # andere Spieldaten
```

Ohne Argumente startet das Menü (Entscheidung 15.12.2026: nicht Level 1). Geprüft in `tests/test_options_mac.cpp`.

Das erste Konfigurieren lädt anvil (gemeinsamer Code, fester Tag in `CMakeLists.txt`) von GitHub und braucht Netz. Gegen einen lokalen anvil-Checkout: `ANVIL_DIR=<pfad> sh tools/build-mac.sh -t`.

Spieldaten (eigene Installation, nie im Repo): ein Ordner mit `GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ`, `*.FNT`, `Gruntz.exe` (nur gelesen, für Texte) und `MOVIEZ/`. Vorgesehen ist `~/Games/gruntz`, die Daten kommen von der Windows-Installation (rsync oder scp), `gruntz` und die Daten liegen nebeneinander. `progress.ini`, `options.ini`, `savegame.txt` und `gruntz.log` entstehen neben dem Programm.

## Aufbau der Plattformschicht

| Teil | Windows | macOS |
|---|---|---|
| Typen, Tastencodes | `windows.h` | `engine/platform/os.h`: `RECT`, `HWND`, `VK_*` mit denselben Werten (aus `re/vk.h`, anvil) |
| Fenster, Eingabe, Bild | `platform/window.cpp` (Win32, GDI) | `platform/window_sdl.cpp`, Adapter auf `re::sdl::Window` (anvil::sdl) plus ein SDL-Ereignisbeobachter für Mausrad, Zeichentasten `[ ] - + =` und die Tempotasten des Schaufensters |
| Ton | `audio/audio_device_dsound.cpp` | `audio/audio_device_sdl.cpp`, Adapter auf `re::sdl::AudioOutput`, der Mischer wird vom Audiofaden gezogen |
| Musik (XMI) | `audio/music_player_win32.cpp` (midiOut) | `audio/music_player_mac.cpp`: derselbe Sequenzer, Nachrichten an den DLS-Synthesizer von Apple (AudioToolbox, `gs_instruments.dls` des Systems) |
| Dateien | `core/file_win32.cpp` | `core/file_posix.cpp` (mmap, `fnmatch` ohne Groß/klein, `/` als Trenner) |
| Netz | Winsock | BSD-Sockets, dieselbe Datei `net/tcp.cpp` mit kleiner Schicht oben |
| Start | `WinMain` | `main(argc, argv)`, `set_command_line` |

Gemeinsamer Code kennt nur `platform/os.h` und `platform/window.h`. Aufruf von `gruntz.exe` und `gruntz` ist sonst derselbe, mit allen Schaltern (`-shot`, `-script`, `-headless`, `-solve`, `-showcase` und so weiter).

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
- Der Windows-Pfad baut mit demselben Stand unter MSVC v141_xp mit `/W4 /WX` und besteht dort die Testsuite (355 Fälle; die Setup- und Launcher-Fälle brauchen die Exes neben `gruntz_test.exe`, wie `tools/build.ps1` sie ablegt, und bestehen dann).

## Internes Menü (F10)

Das Menü im Spiel (Einstellungen, Save und Load) lässt sich auch mit der Maus bedienen, auf dem Mac wie unter Windows: Die Maus über einer Zeile wählt sie, ein Linksklick in der rechten Fensterhälfte hebt den Wert (Schalter und Save/Load wie Enter), in der linken senkt er ihn, ein Rechtsklick senkt immer, ein Klick auf einen Reiter wechselt ihn, ein Klick neben das Fenster schließt es. Der Reiter Graphics stellt Fenster, randlos oder Vollbild, die Skalierung (ganze Pixel oder stufenlos) und die Ränder (unscharf oder schwarz) ein, sofort wirksam und in `gruntz.ini` gemerkt. Solange es offen ist, zeigt das Spiel den Zeiger des Systems statt des eigenen (`Session::game_cursor`). Test: `menu_mouse` in `tests/test_internal_menu.cpp`.

## Tests

`gruntz_test` läuft auf dem Mac ohne die Fälle, die Win32 selbst prüfen: `test_display`, `test_hotkeys` (Fensternachrichten), `test_launcher`, `test_setup`, `test_showcase` und der Vergleich mit den Aufnahmen des Originals (`test_original*`, die Aufnahmen gibt es nur auf dem Windows-Rechner).

## Offen

- Kein App-Bundle, kein Icon, keine Signatur (eigene Folgekarte). Start über das Terminal.
- Kein Launcher und kein Setup (beide Win32).
- Nicht geprüft: das sichtbare Fenster, Maus, Option+Enter, die Klangfarbe der Musik. Das ist beim ersten Start von Hand zu prüfen.
- Fehlende Plattformtests für Fenster (Fenstermodi, Mausfang) unter macOS.
- Spielstände und Einstellungen liegen neben dem Programm statt in `~/Library/Application Support`.
- Gamepad, VSync.
