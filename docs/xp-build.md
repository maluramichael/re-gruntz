# XP-Build: eigene Engine für Gruntz

Ziel: für Gruntz (Monolith Productions, 1999) eine eigenständige Engine in C++ für Windows XP, die die Original-Spieldaten liest. Kein Code aus `Gruntz.exe`, keine Hooks, keine Original-DLLs (`MSS32.DLL`, `SMACKW32.DLL` bleiben unbenutzt).

## Ziel

`gruntz.exe` startet auf dem XP-Testrechner (XP SP3) aus dem Spielverzeichnis oder mit `-data <pfad>` (ohne beides, wenn dort keine `GRUNTZ.REZ` liegt, nimmt er den Ordner aus `launcher.ini` neben der Exe, sonst `GruntzDir` aus dem Apps-Eintrag des Setups), lädt `GRUNTZ.REZ` (dazu `GRUNTZ.ZZZ` und `GRUNTZ.VRZ`, wenn vorhanden) und spielt am Ende ein Level vom Menü bis zum Ausgang. Anspruch wie bei re-nfsu: klare Module mit festen Grenzen, RAII, Fehler als Ausnahmen mit lesbarer Meldung, jede Formatannahme mit Herkunft im Kommentar, belegt und vermutet getrennt.

## Wissensquellen

Alle Klone liegen unter `_extern/`, nur gelesen, nichts ausgeführt, nichts kopiert.

| Quelle | Klon, Stand | Lizenz | Wofür |
|---|---|---|---|
| Dizgruntled (TypeScript-Nachbau von Gruntz, spielbar im Browser) | `gruntz-dizgruntled`, `301536c` | MIT | REZ, PID, ANI, WWD in Gruntz-Form (`client/src/rez/`), Objektlogik (`client/src/logic`, `controllers/`), Kacheltypen (`client/src/data/TileTypes.ts`, `TileTraits.ts`), Grunt-Werte (`data/GruntInfo.ts`), Teamfarben (`rez/Resources.ts`, `getColorMapRez`) |
| OpenClaw libwap (C++-Nachbau von Captain Claw, gleiche WAP32-Engine) | `openclaw`, `5ee5740` | GPL-3.0 | Feldnamen und -größen von WWD-Kopf, Ebene, Objekt (`libwap/libwap.h`), PID, ANI, PAL, REZ (`libwap/*.cpp`). Wegen GPL nur das Formatwissen übernommen, kein Code |
| tomalla5120x/gruntz (Quelltext-Rekonstruktion aus `Gruntz.exe` 1.0.1.77) | `gruntz-tomalla`, `87f2c5e` | keine | Hintergrund: MFC, DirectDraw, Miles, Smacker, WAP32 von Brian Goble; Klassennamen aus RTTI (`CGruntzMgr`). Stammt aus der Original-Exe, deshalb nur zum Verstehen gelesen, nichts übernommen |
| gruntz-unityverse (Unity-Nachbau) | `gruntz-unityverse`, `ec4294d` | MIT | Spielregeln und Werte als zweite Meinung zu Dizgruntled |
| Formatbeschreibung von kijanek6 im GooRoos-Forum | https://gooroosgruntz.proboards.com/thread/2046 (in Dizgruntled `getImageRez.ts` zitiert) | | PID-Format, noch nicht selbst gelesen |

Die Vermutung stimmt: Gruntz nutzt die WAP32-Engine wie Captain Claw (REZ "RezMgr Version 1", WWD mit 1524-Byte-Kopf, PID, ANI, PAL), belegt am echten Archiv.

## Spieldaten

| Ort | Inhalt |
|---|---|
| Installierte Fassung | Fassung 1.01 (Patch `GRUNTZ.ZZZ` mit 7 Leveln), `GRUNTZ.REZ` 77.280.710 Byte, `GRUNTZ.VRZ` 90.809.128 Byte |
| `.local/game/` | Kopie der eigenen Installation (gitignored): `GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ`, `*.FNT` |
| XP-Testrechner `C:/Games/Gruntz` | installierte Fassung 1.00 (`GRUNTZ.REZ` 73,7 MB, ohne `GRUNTZ.ZZZ`), dort läuft die Abnahme |
| CD-Image | 292 MB, enthält vermutlich Smacker-Filme und CD-Audio, noch nicht ausgewertet |

Inhalt von `GRUNTZ.REZ` (gezählt): 19.953 PID, 660 ANI, 523 WAV, 54 WWD, 37 XMI, 36 PAL, 35 PCX. Gebiete `AREA1` bis `AREA8` mit je `TILEZ/ACTION` (Kacheln `001.PID` ...), `IMAGEZ`, `ANIZ`, `SOUNDZ`, `MIDIZ`, `SCREENZ`, `WORLDZ`; dazu `GAME/` (gemeinsame Bilder, Mehrspieler-Level in `MULTI` und `BATTLEZ`), `GRUNTZ/` (Grunt-Bilder und -Animationen je Werkzeug, Teampaletten `PALETTEZ/<FARBE>TOOL.PAL`), `STATEZ/` (Menü, Abspann, Titelbilder, Bootybildschirm).

## Technik

- C++17, CMake, Visual Studio 2022 mit Toolset v141_xp, Win32, statische Runtime, Windows SDK 7.1A, Mindestversion 5.01. Bauen: `uv run --no-project python -I tools/build.py`.
- Grafik: Software-Renderer in 32 Bit (`gfx/surface`), Ausgabe per GDI `StretchDIBits`. Begründung: Gruntz ist 2D in 640x480, fast jedes Bild trägt eine eigene 256-Farben-Palette, das Original mischt über DirectDraw in 8 Bit. In RGB zu mischen spart die Palettenverwaltung, GDI gibt es auf jedem XP ohne Geräteverlust. Direct3D 9 nur, falls Skalierung oder VSync später nötig werden.
- Entpacken: eigenes Inflate nach RFC 1950/1951 (`core/inflate`), kein zlib.
- Archive per Speicherabbild (`core/file` `MappedFile`), nichts wird vorab ganz gelesen.
- Ton (Meilenstein 5): eigener Software-Mischer (32 Töne, 16 Bit Stereo 22050 Hz) über DirectSound 8 (`dsound.dll`, Ringpuffer 500 ms, eigener Faden), WAV aus REZ und Stimmen aus VRZ; Musik XMI nach Standard-MIDI gewandelt und über `midiOut` (winmm, MIDI-Mapper) mit eigenem Taktgeber gespielt. Kein Miles. Ohne Soundkarte oder MIDI-Gerät läuft alles still weiter. Einzelheiten `docs/module-audio.md`.
- Keine API ab Vista, keine neueren CRT-DLLs. Prüfen mit `dumpbin /imports`.

### Aufbau

Abhängigkeiten nur von oben nach unten: `app` → `flow` → `frontend`, `scene`, `game`, `audio` → `anim`, `gfx`, `platform` → `assets` → `core`. `assets` kennt kein Windows-Grafik-API, `gfx` liest keine Dateien (bekommt fertige `PidImage`), `game` und `flow` brauchen keine Windows-Header (ohne Fenster und Tongerät testbar), Fenster, DirectSound und MIDI kennt nur `app` (und `platform`, `audio`).

| Ort | Inhalt |
|---|---|
| `engine/core/` | `bytes.h` (ByteView, ByteReader), `file` (Datei lesen/schreiben, MappedFile), `inflate` (Deflate, zlib-Rahmen), `log` |
| `engine/assets/` | `rez_archive` (REZ-Verzeichnis, `GameData` mit REZ + Patch ZZZ + Sprache VRZ), `image` (PID, PAL, Schlüsselfarbe), `animation` (ANI), `world` (WWD: Kopf, Ebenen, Kacheln, Objekte, Bildverweise) |
| `engine/gfx/` | `surface` (Bildspeicher, Sprite aus PID mit Palette und Farbtausch, Blit mit Spiegeln, BMP speichern) |
| `engine/platform/` | `window` (Win32-Fenster, Tasten, Maus, Ausgabe per GDI) |
| `engine/anim/` | ANI-Bildwahl nach Zeit, Teamfarben, Grunt-Animation je Werkzeug/Aktion/Richtung, Darstellung der Levelobjekte (`docs/module-anim.md`) |
| `engine/scene/` | `sprite_cache` (PID einmal dekodieren, je Teamfarbe, Bildfolgen), `level_view` (Kachelebenen mit Parallaxe und Umbruch, Eigenbewegung der Ebene "Back" in `back_scroll`, animierte Objekte, Grunts, Kachel- und Objektwechsel, Effekte), `grunt_view`, `draw_list` |
| `engine/game/` | Spiellogik ohne Grafik: Kachelregeln, Levelzustand, Grunts, Wegsuche, Werkzeuge, Schalter, Tod, Ausgang, Ereignisse; Vertrag `grunt_pose.h` (`docs/module-game.md`) |
| `engine/audio/` | WAV, Mischer, DirectSound, XMI nach MIDI, Sequenzer, `midiOut`, Tontabellen (`docs/module-audio.md`) |
| `engine/frontend/` | PCX, FNT-Schriften, Titelbilder, Menüseiten, Ladebildschirm, Bootybildschirm, Abspann (`docs/module-frontend.md`) |
| `engine/flow/` | Zusammenspiel: `Session` (Menü, Laden, Level, Booty), `LevelPlay` (Logik + Ansicht + Ton), Maus, Testskript (`docs/module-flow.md`) |
| `app/` | gruntz.exe: `main.cpp` (Fenster, Hauptschleife), `options.cpp`, `audio_sink` (DirectSound und MIDI hinter `SoundSink`), `preview.cpp` (Prüfoptionen ohne Spiellogik). Optionen: `-data`, `-level 1` oder Archivpfad, `-menu [ziel[:KNOPF]]`, `-res`, `-scale`, `-cam x y`, `-quit s`, `-shot datei.bmp`, `-shot-at s`, `-script "..."`, `-grunts`, `-grunt-gallery`, `-music xmi`, `-sound wav` |
| `tests/` | gruntz_test.exe: `test_assets` (alle Leser gegen alle Dateien), `test_anim`, `test_game`, `test_audio`, `test_frontend`, `test_integration`. `main()` steckt sich zuerst in ein Job Object mit Speichergrenze je Prozess (`tests/mem_limit.h`, Vorgabe 4096 MB, im 32-Bit-Build praktisch der ganze Adressraum; `GRUNTZ_TEST_MEM_MB`, 0 schaltet ab), das gilt auch für Launcher, Setup und Engine, die der Test startet. Agent-Läufe mit `GRUNTZ_TEST_MEM_MB=1024`: voller Lauf am 06.12.2026 bestanden, Spitze rund 170 MB. |

### Formatbefunde (belegt am Archiv)

- REZ: Kopftext 127 Byte, `0x7f` Version 1, `0x83`/`0x87` Offset und Größe des Wurzelverzeichnisses, das am Dateiende liegt. Dateieinträge tragen die Endung als u32 mit umgekehrter Zeichenfolge (`DIP\0`). Kacheln heißen mindestens dreistellig (`001.PID`), die Nummer steht auch im id-Feld.
- PID: Kopf 32 Byte, erstes Wort immer 10. Flags: 128 eigene Palette (19.793 von 19.953 Bildern), 32 Lauflängen mit übersprungenen Pixeln, 1 "durchsichtig". Durchsichtig sind übersprungene Pixel und die Schlüsselfarbe Magenta `ff0084` (oder `fc0284`) an beliebigem Palettenindex: die Bäume in AREA1 (Flags 129, ohne Lauflängen) haben Schwarz an Index 0 und Magenta an anderer Stelle. Die übrigen Flagbits (4, 64, 256, 512) sind unbekannt.
- WWD: 54 Level in `GRUNTZ.REZ`, 7 ersetzte im Patch. 22 der 61 haben vor der Hauptebene eine Ebene "Back" (Flags 12 = Umbruch in x und y, Kachelsatz `BACK`), die übrigen nur "Action". Hauptblock zlib-gepackt (Flag 2). Kachel -1 ist leer. Objektbilder über Präfix: `LEVEL_X` → `AREAn/IMAGEZ/X`, `GAME_X_Y` → `GAME/IMAGEZ/X/Y`; Bildersätze enthalten `FRAMEnnn.PID`.
- Editor-Objekte (Auslöser, Wegpunkte, Startpunkte) zeigen Bilder aus `GAME/IMAGEZ/WAPWORLDONLY` und werden im Spiel nicht gezeichnet (vermutet, passt zu den Bildern im Original).

## Meilensteine

Jeder Meilenstein endet mit einem Lauf auf dem XP-Testrechner.

| Nr | Inhalt | Fertig, wenn |
|---|---|---|
| 1 | Archive und Bilder: REZ, PID, PAL, ANI, WWD, Inflate, Testrahmen gegen alle Dateien | alle 19.953 Bilder, 660 Animationen, 61 Level lesbar |
| 2 | Level zeichnen: Kachelebenen mit Hintergrund, Objekte als Standbild, Scrollen | Level 1 steht auf dem XP-Testrechner im Fenster |
| 3 | Einheiten und Animationen: ANI abspielen, Grunts an den Startpunkten mit Teamfarbe, animierte Objekte (Wasser, Fahnen, Kugeln) | Level 1 bewegt sich, Grunts stehen an ihren Plätzen |
| 4 | Steuerung und Spiellogik: Auswahl per Maus, Laufen auf dem Kachelraster mit Wegsuche, Kacheltypen (Wand, Wasser, Tod), Werkzeuge aufnehmen, Schalter und Brücken, Ausgang | Level 1 lässt sich von Hand durchspielen |
| 5 | Ton: WAV über DirectSound, Sprachausgabe aus VRZ, Musik XMI über MIDI | Schritte, Stimmen und Musik in Level 1 |
| 6 | Menü: Titelbilder (PCX), Hauptmenü aus `STATEZ/MENU`, Schriften (`*.FNT`), Levelwahl, Ladebildschirm, Bootybildschirm | vom Menü ins Level und zurück |

## Stand

| Nr | Stand |
|---|---|
| 1 | erledigt (30.11.2026): `gruntz_test.exe` besteht auf dem Entwicklungsrechner, alle Dateien aller drei Archive lesbar, eigenes Inflate gegen Testvektor und alle 61 Level |
| 2 | erledigt (30.11.2026): Level 1, 13 (mit Hintergrundebene) und 29 (aus dem Patch) auf dem Entwicklungsrechner, Level 1 auf dem XP-Testrechner aus `C:/Games/Gruntz` (Fassung 1.00), Bilder `dev-level1.png`, `dev-level13.png`, `dev-level29.png`, `xp-20261130-164102-*.png`. Noch offen: Objekte ohne Animation, Sortierung nur nach z und y, Logikobjekte ohne eigenes Bild (z. B. Brickz in Reihen) zeigen nur ihr Grundbild |
| 3 | erledigt (30.11.2026): Paket anim, Objekte animiert (7.620 Objektbilder über alle Level), Grunts mit Teamfarbe, Auswahl und Lebensbalken; im Spiel aus `Game::poses()`. Bilder `anim-*.png`, `integration-level1.png`, XP-Testrechner `xp-20261130-173650-engine.png`. Test `anim_*` 60 Prüfungen |
| 4 | erledigt (30.11.2026): Paket game, Maus im Spiel (Auswahl, Rahmen, Werkzeug, Laufen). Level 1 per Skript über die echte Eingabe durchgespielt (geschafft nach 116 s Spielzeit), Bilder `integration-win-1-gauntletz.png` bis `integration-win-5-menu.png`, `integration-walk.png`, `integration-walk-arrived.png`; XP-Testrechner `xp-20261130-173650-ri-walk.png`, `-ri-arrived.png` (Laufbefehl per Skript). Tests `game_*`/`tile_rules_*` 87, `integration_*` 70 Prüfungen. Von Hand mit der Maus auf dem XP-Testrechner noch nicht gespielt |
| 5 | technisch erledigt (30.11.2026): Paket audio, im Spiel Levelmusik, Menümusik, Stimmen, Werkzeug-, Tod- und Aufhebetöne, ANI-Ereignistöne, Ambient. DirectSound und MIDI öffnen auf Entwicklungsrechner und XP-Testrechner ohne Fehler, 0 Aussetzer im Log. Test `audio_*` 47 Prüfungen. Angehört wurde noch nichts (Hörprobe auf dem XP-Testrechner offen) |
| 6 | erledigt (30.11.2026): Paket frontend, vom Titelbild über Hauptmenü, Questz, Gebiet, Stage ins Level und über Esc oder Booty zurück. Bilder `frontend-*.png`, `integration-attract.png`, `integration-menu-area1.png`, `integration-loading.png`, `integration-menu-level1.png`, `integration-esc-menu.png`, `integration-win-4-booty.png`. Test `frontend_*` 35 Prüfungen |

Tests gesamt (Entwicklungsrechner, 30.11.2026): 42 Fälle, 321 Prüfungen, 0 Fehler (`uv run --no-project python -I tools/build.py`). `dumpbin /imports`: GDI32, USER32, KERNEL32, DSOUND (nach Ordinalzahl), WINMM (`midiOut*`, `timeBeginPeriod`/`timeEndPeriod`), nichts ab Vista.

Abnahme XP-Testrechner (XP SP3, Gruntz 1.00 ohne Patch, 30.11.2026): `-level 1 -script t=7500:grunt,1;+300:rtile,19,15;+700:shot,ri-walk.bmp;+2500:shot,ri-arrived.bmp"`. Level 1 lädt aus `C:/Games/Gruntz`, Ton und MIDI offen, der Grunt wird gewählt und läuft nach (19,15). Das Bildschirmfoto vom XP-Testrechner selbst schlug fehl (`BitBlt fehlgeschlagen`, vermutlich gesperrter Bildschirm), die Bilder der Engine kamen an.

## Offene Punkte (gesammelt aus den Paketen)

Stand der ersten Pakete vom Dezember 2026, überholt: Die Listen zu game, frontend und Integration sind umgesetzt (Autopilot 36 von 36, Menüs, Optionen, Seitenleiste, Hilfetexte, Pause). Aktuelle Lücken stehen in den Moduldokus unter "Offene Punkte" und im Board.

- anim: Pfützen ohne Durchsichtigkeit, FLYUP.ANI mit mehr Bildern als der Ordner, SPRINGGRUNT/ITEM fällt auf den Leerlauf zurück, Warlords der Gegner ohne Teamfarbe, z-Reihenfolge über Grunts vermutet.
- game: Werkzeuge außer Gauntletz und Schaufel und alle Spielzeuge nur tragbar, nicht anwendbar; Kampf und KI vereinfacht (keine Fernwaffen, Teleporter, Rollkugeln, Fallen, UFOs, Schleim); schwarze und goldene Ziegel, Pfützen, Goober, Megafon, Zeitstopp, Kontrollpunkt speichern fehlen; Warpstein unter Fels immer Stufe 1; Toob ohne Ein- und Aussteigezeit.
- audio: Hörprobe auf dem XP-Testrechner; Instrumente (TIMB, DLS) nicht ausgewertet; Pause zwischen Thema-Wiederholungen offen; Zuordnung der Menü- und Abspannmusik nach Namen vermutet.
- frontend: Optionen, Laden/Speichern, eigene Level, Battlez, Mehrspieler, Filme (Smacker) gesperrt; kein Freischalten; Bootybildschirm ohne Geheimbuchstaben-Bilder und Glitzern; FNT-Werte als Deckkraft vermutet.
- Integration: Tonlage nach Kamera eigene Festlegung; ANI-Ereignistöne nur für Grunts, nicht für Levelobjekte; kein Spiel-Mauszeiger, keine Seitenleiste, keine Hilfetexte, keine Pause; nach Niederlage kein "Nochmal"; Spielerfarbe ORANGE und viele Werte nach Dizgruntled, nicht am Original gesehen.

## Parallele Arbeit

Wie bei re-nfsu: ab dem Gerüst arbeiten Agenten in eigenen Worktrees (`.claude/worktrees/`, gitignored) an getrennten Modulen, ein Integrations-Agent führt zusammen. Regeln für alle Pakete:

- Neues Modul in eigenem Ordner unter `engine/` (Glob in `engine/CMakeLists.txt`, keine gemeinsame Dateiliste), Tests als eigene `tests/test_<modul>.cpp`.
- Bestehende Dateien nur ändern, wo es nicht anders geht, und das in der Moduldoku `docs/module-<modul>.md` unter "Integration" nennen.
- `tools/build.py` findet die Spieldaten aus Worktrees über den Hauptarbeitsbaum.
