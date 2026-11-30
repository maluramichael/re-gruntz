# XP-Build: eigene Engine für Gruntz

Karte #3254 (Board "RE Gruntz"). Auftrag von Projektinhaber (30.11.2026): für Gruntz (Monolith Productions, 1999) dasselbe wie bei re-nfsu, eine eigenständige Engine in C++ für Windows XP, die die Original-Spieldaten liest. Kein Code aus `Gruntz.exe`, keine Hooks, keine Original-DLLs (`MSS32.DLL`, `SMACKW32.DLL` bleiben unbenutzt).

## Ziel

`gruntz.exe` startet auf XP-Testrechner (XP SP3) aus dem Spielverzeichnis oder mit `-data <pfad>`, lädt `GRUNTZ.REZ` (dazu `GRUNTZ.ZZZ` und `GRUNTZ.VRZ`, wenn vorhanden) und spielt am Ende ein Level vom Menü bis zum Ausgang. Anspruch wie bei re-nfsu: klare Module mit festen Grenzen, RAII, Fehler als Ausnahmen mit lesbarer Meldung, jede Formatannahme mit Herkunft im Kommentar, belegt und vermutet getrennt.

## Wissensquellen

Alle Klone liegen unter `<projekte>/_extern/`, nur gelesen, nichts ausgeführt, nichts kopiert.

| Quelle | Klon, Stand | Lizenz | Wofür |
|---|---|---|---|
| Dizgruntled (TypeScript-Nachbau von Gruntz, spielbar im Browser) | `gruntz-dizgruntled`, `301536c` | MIT | REZ, PID, ANI, WWD in Gruntz-Form (`client/src/rez/`), Objektlogik (`client/src/logic`, `controllers/`), Kacheltypen (`client/src/data/TileTypes.ts`, `TileTraits.ts`), Grunt-Werte (`data/GruntInfo.ts`), Teamfarben (`rez/Resources.ts`, `getColorMapRez`) |
| OpenClaw libwap (C++-Nachbau von Captain Claw, gleiche WAP32-Engine) | `openclaw`, `5ee5740` | GPL-3.0 | Feldnamen und -größen von WWD-Kopf, Ebene, Objekt (`libwap/libwap.h`), PID, ANI, PAL, REZ (`libwap/*.cpp`). Wegen GPL nur das Formatwissen übernommen, kein Code |
| tomalla5120x/gruntz (Quelltext-Rekonstruktion aus `Gruntz.exe` 1.0.1.77) | `gruntz-tomalla`, `87f2c5e` | keine | Hintergrund: MFC, DirectDraw, Miles, Smacker, WAP32 von Brian Goble; Klassennamen aus RTTI (`CGruntzMgr`). Stammt aus der Original-Exe, deshalb nur zum Verstehen gelesen, nichts übernommen |
| gruntz-unityverse (Unity-Nachbau) | `gruntz-unityverse`, `ec4294d` | MIT | Spielregeln und Werte als zweite Meinung zu Dizgruntled |
| Formatbeschreibung von kijanek6 im GooRoos-Forum | https://gooroosgruntz.proboards.com/thread/2046 (in Dizgruntled `getImageRez.ts` zitiert) | | PID-Format, noch nicht selbst gelesen |

Die Vermutung der Karte stimmt: Gruntz nutzt die WAP32-Engine wie Captain Claw (REZ "RezMgr Version 1", WWD mit 1524-Byte-Kopf, PID, ANI, PAL), belegt am echten Archiv.

## Spieldaten

| Ort | Inhalt |
|---|---|
| Server `/pfad/Gruntz (1999)/Installed/Gruntz` | Fassung 1.01 (Patch `GRUNTZ.ZZZ` mit 7 Leveln), `GRUNTZ.REZ` 77.280.710 Byte, `GRUNTZ.VRZ` 90.809.128 Byte |
| `.local/game/` | Kopie davon (gitignored), holen mit `pwsh -File tools/fetch-game.ps1` |
| XP-Testrechner `C:/Games/Gruntz` | installierte Fassung 1.00 (`GRUNTZ.REZ` 73,7 MB, ohne `GRUNTZ.ZZZ`), dort läuft die Abnahme |
| ISO auf Server | 292 MB, enthält vermutlich Smacker-Filme und CD-Audio, noch nicht ausgewertet |

Inhalt von `GRUNTZ.REZ` (gezählt): 19.953 PID, 660 ANI, 523 WAV, 54 WWD, 37 XMI, 36 PAL, 35 PCX. Gebiete `AREA1` bis `AREA8` mit je `TILEZ/ACTION` (Kacheln `001.PID` ...), `IMAGEZ`, `ANIZ`, `SOUNDZ`, `MIDIZ`, `SCREENZ`, `WORLDZ`; dazu `GAME/` (gemeinsame Bilder, Mehrspieler-Level in `MULTI` und `BATTLEZ`), `GRUNTZ/` (Grunt-Bilder und -Animationen je Werkzeug, Teampaletten `PALETTEZ/<FARBE>TOOL.PAL`), `STATEZ/` (Menü, Abspann, Titelbilder, Bootybildschirm).

## Technik

- C++17, CMake, Visual Studio 2022 mit Toolset v141_xp, Win32, statische Runtime, Windows SDK 7.1A, Mindestversion 5.01. Bauen: `pwsh -File tools/build.ps1`.
- Grafik: Software-Renderer in 32 Bit (`gfx/surface`), Ausgabe per GDI `StretchDIBits`. Begründung: Gruntz ist 2D in 640x480, fast jedes Bild trägt eine eigene 256-Farben-Palette, das Original mischt über DirectDraw in 8 Bit. In RGB zu mischen spart die Palettenverwaltung, GDI gibt es auf jedem XP ohne Geräteverlust. Direct3D 9 nur, falls Skalierung oder VSync später nötig werden.
- Entpacken: eigenes Inflate nach RFC 1950/1951 (`core/inflate`), kein zlib.
- Archive per Speicherabbild (`core/file` `MappedFile`), nichts wird vorab ganz gelesen.
- Ton (Meilenstein 5): DirectSound oder `waveOut` für WAV, Musik XMI nach MIDI über `midiOut`.
- Keine API ab Vista, keine neueren CRT-DLLs. Prüfen mit `dumpbin /imports`.

### Aufbau

Abhängigkeiten nur von oben nach unten: `app` → `scene` → `gfx`, `platform` → `assets` → `core`. `assets` kennt kein Windows-Grafik-API, `gfx` liest keine Dateien (bekommt fertige `PidImage`).

| Ort | Inhalt |
|---|---|
| `engine/core/` | `bytes.h` (ByteView, ByteReader), `file` (Datei lesen/schreiben, MappedFile), `inflate` (Deflate, zlib-Rahmen), `log` |
| `engine/assets/` | `rez_archive` (REZ-Verzeichnis, `GameData` mit REZ + Patch ZZZ + Sprache VRZ), `image` (PID, PAL, Schlüsselfarbe), `animation` (ANI), `world` (WWD: Kopf, Ebenen, Kacheln, Objekte, Bildverweise) |
| `engine/gfx/` | `surface` (Bildspeicher, Sprite aus PID mit Palette und Farbtausch, Blit mit Spiegeln, BMP speichern) |
| `engine/platform/` | `window` (Win32-Fenster, Tasten, Maus, Ausgabe per GDI) |
| `engine/scene/` | `sprite_cache` (PID einmal dekodieren), `level_view` (Kachelebenen mit Parallaxe und Umbruch, Objekte nach z und y) |
| `app/main.cpp` | gruntz.exe: `-data`, `-level 1` oder Archivpfad, `-res`, `-scale`, `-cam x y`, `-quit s`, `-shot datei.bmp`, `-shot-at s` |
| `tests/test_assets.cpp` | gruntz_test.exe: alle Leser gegen alle Dateien der echten Archive |

### Formatbefunde (belegt am Archiv)

- REZ: Kopftext 127 Byte, `0x7f` Version 1, `0x83`/`0x87` Offset und Größe des Wurzelverzeichnisses, das am Dateiende liegt. Dateieinträge tragen die Endung als u32 mit umgekehrter Zeichenfolge (`DIP\0`). Kacheln heißen mindestens dreistellig (`001.PID`), die Nummer steht auch im id-Feld.
- PID: Kopf 32 Byte, erstes Wort immer 10. Flags: 128 eigene Palette (19.793 von 19.953 Bildern), 32 Lauflängen mit übersprungenen Pixeln, 1 "durchsichtig". Durchsichtig sind übersprungene Pixel und die Schlüsselfarbe Magenta `ff0084` (oder `fc0284`) an beliebigem Palettenindex: die Bäume in AREA1 (Flags 129, ohne Lauflängen) haben Schwarz an Index 0 und Magenta an anderer Stelle. Die übrigen Flagbits (4, 64, 256, 512) sind unbekannt.
- WWD: 54 Level in `GRUNTZ.REZ`, 7 ersetzte im Patch. 22 der 61 haben vor der Hauptebene eine Ebene "Back" (Flags 12 = Umbruch in x und y, Kachelsatz `BACK`), die übrigen nur "Action". Hauptblock zlib-gepackt (Flag 2). Kachel -1 ist leer. Objektbilder über Präfix: `LEVEL_X` → `AREAn/IMAGEZ/X`, `GAME_X_Y` → `GAME/IMAGEZ/X/Y`; Bildersätze enthalten `FRAMEnnn.PID`.
- Editor-Objekte (Auslöser, Wegpunkte, Startpunkte) zeigen Bilder aus `GAME/IMAGEZ/WAPWORLDONLY` und werden im Spiel nicht gezeichnet (vermutet, passt zu den Bildern im Original).

## Meilensteine

Jeder Meilenstein endet mit einem Lauf auf XP-Testrechner (`pwsh -File tools/run-XP-Testrechner.ps1`) und Bildern unter `<bilder>/re-gruntz/3254/`.

| Nr | Inhalt | Fertig, wenn |
|---|---|---|
| 1 | Archive und Bilder: REZ, PID, PAL, ANI, WWD, Inflate, Testrahmen gegen alle Dateien | alle 19.953 Bilder, 660 Animationen, 61 Level lesbar |
| 2 | Level zeichnen: Kachelebenen mit Hintergrund, Objekte als Standbild, Scrollen | Level 1 steht auf XP-Testrechner im Fenster |
| 3 | Einheiten und Animationen: ANI abspielen, Grunts an den Startpunkten mit Teamfarbe, animierte Objekte (Wasser, Fahnen, Kugeln) | Level 1 bewegt sich, Grunts stehen an ihren Plätzen |
| 4 | Steuerung und Spiellogik: Auswahl per Maus, Laufen auf dem Kachelraster mit Wegsuche, Kacheltypen (Wand, Wasser, Tod), Werkzeuge aufnehmen, Schalter und Brücken, Ausgang | Level 1 lässt sich von Hand durchspielen |
| 5 | Ton: WAV über DirectSound, Sprachausgabe aus VRZ, Musik XMI über MIDI | Schritte, Stimmen und Musik in Level 1 |
| 6 | Menü: Titelbilder (PCX), Hauptmenü aus `STATEZ/MENU`, Schriften (`*.FNT`), Levelwahl, Ladebildschirm, Bootybildschirm | vom Menü ins Level und zurück |

## Stand

| Nr | Stand |
|---|---|
| 1 | erledigt (30.11.2026): `gruntz_test.exe` besteht auf Build-Rechner, alle Dateien aller drei Archive lesbar, eigenes Inflate gegen Testvektor und alle 61 Level |
| 2 | erledigt (30.11.2026): Level 1, 13 (mit Hintergrundebene) und 29 (aus dem Patch) auf Build-Rechner, Level 1 auf XP-Testrechner aus `C:/Games/Gruntz` (Fassung 1.00), Bilder `Build-Rechner-level1.png`, `Build-Rechner-level13.png`, `Build-Rechner-level29.png`, `XP-Testrechner-20261130-164102-*.png`. Noch offen: Objekte ohne Animation, Sortierung nur nach z und y, Logikobjekte ohne eigenes Bild (z. B. Brickz in Reihen) zeigen nur ihr Grundbild |
| 3 bis 6 | parallel in Worktrees, siehe Abschnitt "Parallele Arbeit" |

## Parallele Arbeit

Wie bei re-nfsu: ab dem Gerüst arbeiten Agenten in eigenen Worktrees (`.claude/worktrees/`, gitignored) an getrennten Modulen, ein Integrations-Agent führt zusammen. Regeln für alle Pakete:

- Neues Modul in eigenem Ordner unter `engine/` (Glob in `engine/CMakeLists.txt`, keine gemeinsame Dateiliste), Tests als eigene `tests/test_<modul>.cpp`.
- Bestehende Dateien nur ändern, wo es nicht anders geht, und das in der Moduldoku `docs/module-<modul>.md` unter "Integration" nennen.
- `tools/build.ps1` findet die Spieldaten aus Worktrees über den Hauptarbeitsbaum.
- XP-Testrechner nur mit Lock `private-re-gruntz` und nur über `tools/run-XP-Testrechner.ps1`.
