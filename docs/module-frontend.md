# Modul frontend (Meilenstein 6: Menü)

Ordner `engine/frontend/`: PCX-Leser, Schriften (`*.FNT`), Menü mit allen Zwischenbildschirmen als Zustandsautomat. Zeichnet nur in einen `Surface`, spielt keinen Ton selbst, sondern meldet Tonpfade. Kein Code aus `Gruntz.exe`, nichts aus der Exe disassembliert; alle Formatbefunde stammen aus den Dateien selbst.

## Dateien

| Datei | Inhalt |
|---|---|
| `engine/frontend/pcx.h/.cpp` | `PcxImage::decode` (ZSoft PCX, 8 Bit, 1 oder 3 Ebenen), `to_sprite()` |
| `engine/frontend/font.h/.cpp` | `BitmapFont` (FNT lesen, Breite messen, Text mit Deckkraft zeichnen, Schatten, zentriert) |
| `engine/frontend/frontend.h/.cpp` | `Frontend`: Titelbilder, Menüseiten, Hilfe, Abspann, Ladebildschirm, Bootybildschirm |
| `tests/test_frontend.cpp` | alle 35 PCX, alle 4 FNT, Menüablauf per simulierter Maus bis "Level starten" |
| `app/main.cpp` | Option `-menu [ziel[:KNOPF]]` |
| `engine/platform/window.h` | `Window::set_escape_closes(bool)`, siehe Integration |

## API

```cpp
#include "frontend/frontend.h"

Frontend frontend(game_data, sprite_cache);       // Schriften neben GRUNTZ.REZ, fehlende Schrift = kein Text (Log)
FrontendInput in;                                 // Maus in Surface-Pixeln, Tasten als Zustand (keine Flanken)
in.mouse_x = ...; in.mouse_y = ...; in.mouse_left = ...; in.escape = ...;
FrontendResult r = frontend.update(ms, in);       // r.action: None, StartLevel (r.level_path), Quit
frontend.draw(screen);                            // 640x480 mittig im Surface
for (auto& wav : frontend.take_sounds()) ...      // Tonereignisse als Archivpfade
frontend.music();                                 // Musik des Zustands (WAV-Schleife oder XMI), leer = keine
frontend.show_booty(BootyStats{...});             // nach dem Level
frontend.show_menu();                             // zurück zur Levelwahl des letzten Gebiets
frontend.jump_to("area3");                        // Sprungziel für Bildbelege und Tests
frontend.buttons(); frontend.button_center("STAGE2", x, y);  // Knöpfe der aktuellen Seite
```

- Ist der Ladebalken voll, wartet das Frontend auf Maustaste, Esc oder `FrontendInput::key`; `set_loading_auto_ms` (>= 0) geht von selbst weiter (unbeaufsichtigte Läufe).
- `open_over_level(help)` zeigt Optionz bzw. Hilfe über einem laufenden Level, `over_level()` wird nach "Back", Esc bzw. Klick wieder false.
- `StartLevel` kommt genau einmal, danach bleibt der Ladebildschirm stehen, bis der Aufrufer `show_booty` oder `show_menu` ruft. So kann der Aufrufer während des Ladens weiter `draw` aufrufen.
- Pfeil hoch und runter wandern über die wählbaren Knöpfe (mit Umlauf, vermutet), Enter löst aus (Spielhilfe "Menu Navigation", Karte 3456). Eine ruhende Maus nimmt die Wahl nicht zurück.
- Klicks lösen beim Loslassen über demselben Knopf aus, auf dem gedrückt wurde. Tasten, die beim Start schon gedrückt sind, lösen nichts aus.
- Esc führt eine Seite zurück, im Hauptmenü meldet es `Quit`. Auf Titelbild, Hilfe, Abspann und Booty wirkt Esc wie ein Klick.
- `BootyStats`: `level_path`, `won`, the numbers (`BootyCounts`: time, survivors, deaths, tools, toys, powerups, coins and secrets, the last five each with its total), `world` (sums of the area, set when its fourth stage is won), `letters`/`letters_total`, `stage` and `warp_letters`.
- Sprungziele: `attract`, `main`, `single`, `questz`, `training`, `area1` bis `area8`, `multi`, `host`, `join`, `moviez`, `help`, `credits`, `loading` (Level 1), `booty` (Vorführwerte, keine Spielergebnisse).

## Formatbefunde

### PCX (belegt am Archiv)

Aufbau nach der öffentlichen ZSoft-Beschreibung (Kopf 128 Byte, Lauflängen mit den oberen zwei Bits als Kennung, Palette mit Kennbyte `0x0c` am Dateiende). Am Archiv geprüft (eigenes Lesewerkzeug in Python, danach die C++-Fassung gegen alle Dateien im Test):

- 35 PCX in `GRUNTZ.REZ`, alle Hersteller 10, Version 5, Kodierung 1, 8 Bit je Ebene, Fenster 0/0 bis 639/479, 640 Byte je Zeile und Ebene.
- 34 davon mit 3 Ebenen (24 Bit RGB, je Zeile erst Rot, dann Grün, dann Blau, keine Palette): `ATTRACT/TITLE1` bis `TITLE14`, `AREAn/SCREENZ/AREAn`, `CUSTOMLEVEL` (je Gebiet), `TRAINING`, `BOOTY/BG`, `BOOTY/MULTI`, `HELP/HELP`.
- Nur `STATEZ/CREDITZ/SCREENZ/CREDITS.PCX` hat eine Ebene mit Palette am Ende.
- Der Strom wird am Stück entpackt, Läufe über Zeilen- oder Ebenengrenzen würden also nicht stören.
- Bilder gesichtet (als PNG): Titelbilder zeigen das Gruntz-Logo mit wechselnden Grunts; `AREAn.PCX` ist ein Bild im Rahmen auf weißem Grund mit Platz unten (Ladebildschirm); `BOOTY/BG.PCX` ist eine braune Fläche mit einem Loch oben rechts; `HELP.PCX` ist die Tastenübersicht; `CREDITS.PCX` ein Totenkopf auf Leder.

### FNT (belegt an den vier Dateien)

`LARGE.FNT`, `MEDIUM.FNT`, `SMALL.FNT`, `TINY.FNT` liegen im Spielverzeichnis, nicht im Archiv.

```
0x00  u32  Anzahl Zeichen (in allen vier Dateien 256, Index = Zeichencode)
je Zeichen:
      u32  Breite
      u32  Höhe
      Breite * Höhe Byte, zeilenweise von oben
```

Beleg: die Summe geht in allen vier Dateien genau bis zum letzten Byte auf (LARGE 184.772, MEDIUM 81.180, SMALL 47.748, TINY 32.692 Byte), alle Größen plausibel, Zeichen als Text ausgegeben ergeben lesbare Buchstaben ("A", "g").

| Schrift | Zeichen vorhanden | Höhe | Breiten | Pixelwerte |
|---|---|---|---|---|
| LARGE | 106 (Codes 21 bis 126) | 64 | 0 bis 46 | 0, 64, 72, 128, 136, 192, 200, 255 |
| MEDIUM | 106 (Codes 21 bis 126) | 42 | 0 bis 30 | wie LARGE |
| SMALL | 106 (Codes 21 bis 126) | 32 | 0 bis 23 | 0, 128, 160, 192, 255 |
| TINY | 256 | 16 | 2 bis 14 | 0, 255 |

- Fehlende Zeichen haben Breite und Höhe 0. Alle vorhandenen Zeichen einer Schrift sind gleich hoch, die Buchstaben nutzen davon etwa zwei Drittel (Rest leer unten).
- Die Breite enthält den Zeichenabstand (leere Spalten links und rechts).
- Platzhalter: In LARGE, MEDIUM und SMALL sind die Codes 21 bis 31 und `$ % ( ) / < > @ [ \ ] ^ _ { | } ~` byteweise gleich einem leeren Kästchen. In TINY sind 0 bis 31, 127 bis 129, 141 bis 144, 157, 158 dieses Kästchen. Deshalb schreibt der Bootybildschirm "20 of 20" statt "20/20". Es gibt keine Umlaute in den drei großen Schriften.
- Vermutet: die Pixelwerte sind Deckkraft (0 leer, 255 voll); Zwischenwerte liegen nur an den Strichkanten (geglättete Kanten). Die Farbe gibt das Spiel vor. Die Engine mischt die Schriftfarbe mit dieser Deckkraft in den Hintergrund. Belegt ist nur die Lage der Werte, nicht wie das Original sie nutzt.
- Hinweis zur Herkunft: tomalla5120x/gruntz `gruntz/font.cpp` (aus der Original-Exe rekonstruiert) beschreibt denselben Aufbau. Gelesen, nichts übernommen; der Befund oben wurde an den Dateien selbst nachvollzogen (Python-Lesewerkzeug im Arbeitsordner, Ergebnis im Test `frontend_fonts`).

### Menübilder (belegt)

Unter `STATEZ/MENU/IMAGEZ` liegt je Menüseite ein Ordner mit `TITLE` (Überschrift mit Unterstrich) und je Eintrag ein Bildersatz. Bei allen gilt (gesichtet als PNG): `FRAME001` normal (blau), `FRAME002` hervorgehoben (gelb/rot), `FRAME003` gesperrt (grau), wo vorhanden. Alle Flags 129 (eigene Palette, durchsichtig), Versatz 0.

| Seite | Einträge |
|---|---|
| `MAINMENU` | SINGLEPLAYER, MULTIPLAYER, OPTIONZ, MOVIEZ, HELP, QUIT |
| `SINGLEPLAYER` | QUICKSTART, QUESTZ, LOADGAME, CUSTOMLEVELZ, BATTLEZ, BACK |
| `QUESTZ` | TRAINING, AREA1 bis AREA8 (Gebietsnamen), BACK |
| `AREAS` | AREA1TITLE bis AREA8TITLE, TRAININGTITLE, STAGE1 bis STAGE4, BACK |
| `MULTIPLAYER` | HOST, JOIN, BACK |
| `MOVIEZ` | INTRO, FINAL, CREDITZ, LOGO, BACK |

Weiteres: `CURSOR` (15 Bilder, eine sich drehende Goldmünze klein in 132x132), `ANIZ/CURSOR.ANI` (Bilder 1 bis 19, 800 ms für das erste, sonst 100 ms; nennt "GAME_IMAGES_CURSOR"), `SOUNDZ/SELECT.WAV`, `ACTIVATE.WAV`, `MENU.WAV` (1,4 MB). Ladebalken `GAME/IMAGEZ/LOADINGBAR`: `FRAME001` leere Rinne 272x21, `FRAME002`/`FRAME003` rote Füllstücke 40x21. Booty: `PERFECT/PERFECT.PID`, `MISSED`, sich drehende Buchstaben `DIMSECRETW/A/R/P` (W, A, R, P), Töne `FANFARE`, `PERFECT`, `LOOP` u. a.

Levelzuordnung (belegt an den Verzeichnissen): `AREA1/WORLDZ/TRAINING1` bis `4`, Gebiet n hat `LEVEL(4n-3)` bis `LEVEL(4n)`. Das Gebietsbild zum Laden heißt `AREAn/SCREENZ/AREAn.PCX`, für Training `AREA1/SCREENZ/TRAINING.PCX`.

## Menüaufbau

Zustände: `Attract` (Titelbilder) → `Menu` (Seiten) → `Loading` → Ergebnis `StartLevel` an den Aufrufer; nach dem Level `Booty` → Levelwahl des Gebiets. Dazu `Help` (HELP.PCX) und `Credits` (Abspann).

| Zustand/Seite | Verhalten |
|---|---|
| Attract | TITLE1 bis TITLE14 wechseln alle 5 s, Klick oder Esc: Hauptmenü |
| Hauptmenü | Single Player, Multiplayer, Optionz, Moviez, Help, Quit aktiv; unten links auf allen Menüseiten "Gruntz v1.01" (Versionsressource der `Gruntz.exe`, `TINY.FNT`) |
| Single Player | Quick Start, Questz, Battlez, Load Game (mit Spielstand), Custom Levelz, Back (Reihenfolge wie im Original) |
| Multiplayer | HOST, JOIN, BACK (Karte 3440). HOST: Feld Name und die Karten aus `GAME/MULTI`; JOIN: Felder Name und Adresse, CONNECT, darunter die Liste offener Spiele (`join_page.cpp`); Lobby: Karte, vier Plätze, MaxGruntz, START. Die drei Seiten sind eigene Gestaltung (das Original nutzt Dialoge), Sprungziele `host` und `join`; Näheres in `docs/module-netz.md` |
| Optionz | Sound Effectz, Voicez und Music 0 bis 10, Scroll Speed 1 bis 5, je mit "-" und "+", fünfte Zeile "Skip Intro Movies" ON/OFF (Karte 3424); jede Änderung gilt sofort (Ton über `SoundSink::set_levels` und `set_voice_level`, Scrollen über `LevelPlay::set_scroll_speed`) und steht in `gruntz.ini` neben der Exe (dort 0 bis 100, eine Stufe ist 10) (`core/game_options.h`) |
| Custom Levelz | Questz-Level aus `<Spielordner>/Custom/*.wwd` als Schriftknöpfe mit dem Dateinamen; bei mehr als 8 je Seite 7 und `MORE LEVELZ` (nach der letzten Seite wieder die erste; eigene Wahl, wie das Original viele Level zeigt, ist nicht belegt), höchstens 512 Dateien. Klick startet über den Ladebildschirm; Esc und Booty führen zurück auf diese Seite |
| Questz | Training und 8 Gebiete |
| Gebiet | Stage 1 bis 4 (gesperrt, wenn das Level fehlt), darunter der Levelname des gewählten Stage |
| Moviez | Creditz (Abspann aus `STATEZ/CREDITZ/CREDITZ.TXT` über `CREDITS.PCX`); Intro, Final, Logo spielen die Smacker-Filme, wenn `MOVIEZ/GRUNTZ.FEC` im Spielordner liegt, sonst gesperrt (`docs/module-movies.md`); Final erst nach dem Sieg in Level 32 (`completed` in `progress.ini`, Karte 3456) |
| Loading | Gebietsbild, oben Gebietsname und "Stage n", unten Levelname, Ladebalken (1,5 s), "Loading..."; danach auf halbe Helligkeit mit "Click a mouse button or press any key to continue...", Maus oder Taste ergibt `StartLevel`. Lagen und Schriften pixelgenau am Original gemessen (Karte 3465); die Überschriften für Training, eigene Level und Battlez sind vermutet |
| Booty | See [Booty screen](#booty-screen) |

Töne: `SELECT.WAV` beim Wechsel auf einen anderen Knopf, `ACTIVATE.WAV` beim Auslösen, beim Bootybildschirm `WARP.WAV`, `BOOM.WAV` und `PERFECT.WAV`, nach einer Niederlage `FANFARE.WAV`. Musik (`music()`): Titel `ATTRACT/SOUNDZ/TITLE.WAV`, Menü `MENU/SOUNDZ/MENU.WAV`, Abspann `CREDITZ/MIDIZ/PLAY.XMI`, Booty `BOOTY/SOUNDZ/LOOP.WAV`.

### Belegt und vermutet

Belegt: Bildinhalte und Frame-Bedeutung (gesichtet), Levelpfade, Gebietsbilder, Bilderreihenfolge in `CURSOR.ANI`, `BOOTY/SOUNDZ/LOOP` am Levelende (Dizgruntled `client/src/controllers/FortController.ts` spielt ihn bei "end").

Vermutet (nicht aus dem Original belegt, Dizgruntled baut das Originalmenü nicht nach, gruntz-unityverse nutzt Textknöpfe):

- Hintergrund: abgedunkeltes Titelbild (35 % Helligkeit). Der Unity-Nachbau zeigt TITLE1 als Menühintergrund (`Scenez/Menuz/MainMenu.unity`, Bild `MenuBackground_01.png`). Im Archiv gibt es kein eigenes Menühintergrundbild.
- Lage eigener Seiten (Optionz, Custom, Battlez): Überschrift oben mittig, Knöpfe als Spalte mittig. Die Seiten des Originals sind gemessen: Überschrift bei y 8, erster Knopf 20 darunter, dann je 10 Abstand (Höhen auf gerade Zahlen abgerundet). Reihenfolge auf Moviez vermutet.
- Münze aus `CURSOR` als Markierung links neben dem gewählten Knopf. `CURSOR.ANI` nennt Bilder bis 19, es gibt 15: die Nummer wird umgebrochen.
- Gedrückt: kein eigenes Bild, der hervorgehobene Knopf rückt um 2 Pixel.
- Gesperrt ohne `FRAME003`: `FRAME001` auf 45 % abgedunkelt.
- Ladebalken: Lage gemessen, die Schrittweite der überlappenden Füllstücke und die Dauer von 1,5 s sind vermutet (das Original lädt, so lange es dauert).
- Punktweiser Übergang zwischen Menübildschirmen (`gfx/dissolve.h`, 300 ms): im Original gesehen, Dauer und Pixelreihenfolge eigene Wahl; nur im bedienten Fenster, Aufnahmen bleiben unberührt.
- Abspann: Zeilen ohne Einrückung als Überschrift (MEDIUM, gelb), eingerückte als Namen (SMALL, weiß), 40 Pixel je Sekunde.
- Töne und Musik je Zustand wie oben.
- Optionz und Custom Levelz: das Original öffnete dafür Windows-Dialoge der Exe (Ressourcen in `Gruntz.exe` 1.01: "Sound Effectz", "Music", "Scroll Speed", "Disable Sound Effectz", "Disable Music", "Load Custom Level"; Zeichenketten "\custom\*.wwd", "Custom Questz Level: "). Gewünscht waren (06.12.2026) Menüseiten im Stil des Spiels; Anordnung, Wertebereiche und die Geschwindigkeiten 200, 300, 400, 550, 700 Pixel je Sekunde sind eigene Wahl. Titel ist jeweils das Knopfbild, das zur Seite führt (`MAINMENU/OPTIONZ`, `SINGLEPLAYER/CUSTOMLEVELZ`). "<", ">" und "%" zeichnen die Spielschriften als leere Kästchen, deshalb "-", "+" und Zahlen ohne Prozent. Battlez-Karten erkennt die Liste am Namen im Kopf ("Gruntz - Battlez n", vermutet, alle Beispielkarten des Editors heißen so) und lässt sie weg (Karte 3406). Ein eigenes Level schaltet nichts frei; Musik: erste Stufe seines Gebiets.
- Levelnamen: die WWD-Köpfe tragen nur "Gruntz - Level Set n" (alle 37 Questlevel in `GRUNTZ.REZ` und die 7 im Patch, Feld bei 0x10), die Schlachtfelder "Gruntz - Battlez n". Die angezeigten Namen ("the giant rock" ...) stehen in der Stringtabelle von `Gruntz.exe` (33143 bis 33178); die Liste aus Dizgruntled `client/src/ui/Menu.tsx` (MIT) ist nur noch der Ersatz ohne Exe.

## Booty screen

Code: `engine/frontend/frontend_booty.cpp`, `booty_counts.h`. Tests: `feature_menu_booty`, `feature_booty_letters`, `feature_booty_glitter`, `feature_booty_world`, `hilfe_quest_stats`, `hilfe_area_statistics`.

### Proven

Read in Gruntz.exe 1.01 (class `CBootyState`, setup 0x00418840, step 0x0041c220, at least 33 ms a step), not seen in a running original. Places are pixels in 640x480.

- **Background:** always `STATEZ/BOOTY/SCREENZ/BG.PCX`, for custom levels too. `CUSTOMLEVEL.PCX` belongs to the loading screen. The program names neither `MISSED`, `FANFARE` nor `GLITTER1`, so these files are unused.
- **Warpstone and glitter** (0x00419550, 0x004196d0): the pieces lie at (472,101), (525,98), (474,146) and (525,144), pictures 2 to 5 of `GAME/IMAGEZ/STATUSBAR/TABZ/GAMETAB/WARPSTONE`. Those of the earlier stages are there from the start. The new one flies in on a spiral: angle 225 degrees plus 5 per step, radius 200 in the first step, then 350 minus 3.5 per step, landed after 100 steps (3.3 s). The golden glitter `GAME/IMAGEZ/GLITTERGOLD` (all pictures, 100 ms each) is drawn over it, flies along and stays on the newest piece. Training 1 to 4 brings pieces 1 to 4, a custom level piece 1. Sounds: `WARP` at the start, `BOOM` on landing.
- **Rows** (0x0041a050, 0x0041a710, numbers 0x0041af80): Time, Survivorz, Deathz, Toolz, Toyz, Powerupz, Coinz, Secretz, each with a moving icon. Time as `m:ss`, Survivorz and Deathz as a number, the rest as "found of total", found never above the total.
- **What counts** (totals 0x004d6600, found 0x00465d50): pickups lying in the open, under a tile and under a giant rock. Pickup numbers 1 to 22 are toolz, but not the warpstone (20), 23 to 32 toyz, 54 to 60 powerupz, 80 coinz. A megaphone counts as the tool or toy it calls out. What comes out of the grunt machine afterwards does not count again.
- **Letters** (0x0041b460, 0x0041b6a0), questz only: one place per stage at x 420, 475, 530 and 585, y 220. A grunt holds up a found letter, without one it stands there idle. Stages still to come show the turning letter `DIMSECRET`.
- **Perfect** (0x004fcea0, 0x0041c100): letter found and toolz, toyz, powerupz, coinz and secretz all complete. The picture crosses the screen once from the left at y 240, 10 pixels a step, with its own sound.
- **Area statistics** (0x0041ce70, 0x004fcc00, 0x004fd050 to 0x004fd410): when all four levels of the area are won, a click changes the same screen to "World Completed!". The eight rows then hold the sums over the four levels, all four pieces and letter places are shown, a voice speaks (`GRUNTZ/SOUNDZ/WANDGRUNT/WANDZGRUNTI3A`). The last win of a level counts, it replaces the one before (0x004fd460). This also happens when a level of a finished area is won again.
- **Clicks** (0x0041ce70): during the show a click jumps to its end. Then come the area statistics, the cheat page and the next level.
- **Texts at the right:** "Keep finding those WARP letterz!" with the letter of the level, "Collect all four WARP letterz to receive secret bonus!" without it; after the area "WARP letterz recovered! Prepare to receive your cheat codez!" or "WARP letterz not recovered! No cheatz for you."; in the training "You are closer to achieving mastery! Keep training!".
- **Cheat page** (0x00418f10), only with all four letters of the area: title "Secret Bonus Acquired:" on `MULTI.PCX`, below it the name and the description of one to three cheats. One with less than half of the coinz of the area, two with at least half, three with all. `[BootyCheatz]` names the three per area. When all 32 levels are perfect (0x004fce20) a further page follows, "The Secret of Secretz:", with one more cheat.

### Different in the engine

- No cheat codes and no cheat page. The two sentences that promise them read "All four WARP letterz of this world found!" and "Collect all four WARP letterz of this world!".
- After the last click comes the level choice of the area, as before, not the next level.
- The rows, letters and texts appear together when the piece lands (see [open points](#offene-punkte)).
- The numbers per level are in `progress.ini` (`statsN`, see [module-flow.md](module-flow.md)). A file from an older version has none: the sums then count the levels won since, and the area statistics come once the fourth stage has been won again.
- After a defeat the screen comes only by the key S of the dialog ([module-flow.md](module-flow.md#after-a-defeat)) and at the end of a Battlez map. It shows the numbers at once, without warpstone, texts and "Perfect".

## Beweisbilder

Auf Entwicklungsrechner mit `.local/bin/gruntz.exe -data .local/game -menu <ziel[:KNOPF]> -shot <datei>.bmp -shot-at 2`, umgewandelt nach PNG unter dem Bilderordner (`screenshots` in `.local/machine.json`):

Tests `feature_menu_options`, `feature_menu_custom_levels`, `feature_menu_custom_levels_pages` (`tests/test_menu_options.cpp`).

`frontend-attract.png`, `frontend-main.png` (Single Player hervorgehoben), `frontend-single.png`, `frontend-questz.png`, `frontend-area3.png`, `frontend-area6.png`, `frontend-training.png`, `frontend-moviez.png`, `frontend-help.png`, `frontend-credits.png`, `frontend-loading.png`, `frontend-booty.png`.

## Offene Punkte

- Battlez: siehe docs/module-battlez.md (Kartenliste, Setup, Statz-Seite). Optionen ohne "High Detail" und Videoauflösung (die steht beim Launcher bzw. in `gruntz.ini`).
- Booty screen: the entrance of the original is not implemented (go-karts and bomb gruntz that bring the rows, gruntz that walk in with the letters, eight gruntz that cross the screen during the flight, their voices). The engine shows the end state of these scenes at once.
- After a lost level the original has one way to this screen, the key S of its dialog (0x00486100), and crashed there in the one run tried. The engine shows the screen with the title "Booty!".
- Ob die FNT-Pixelwerte Deckkraft oder Palettenindizes sind, ist offen.
- Lauf auf dem XP-Testrechner steht aus (dieses Paket lief nur auf dem Entwicklungsrechner).

## Integration

- Geänderte Bestandsdateien:
  - `engine/platform/window.h`: neuer Schalter `set_escape_closes(bool)` (Vorgabe `true`, Verhalten unverändert). Das Menü braucht Esc als "zurück", deshalb schaltet `-menu` ihn ab.
  - `app/main.cpp`: Option `-menu [ziel[:KNOPF]]` und Funktion `run_menu`. `StartLevel` wird dort nur geloggt, danach `show_menu()`. Bei Bildaufnahmen (`-shot`) steht die Maus auf `KNOPF`, sonst nirgends.
- Für den Spielablauf: `Frontend` neben der Levelansicht halten; Hauptschleife zeichnet entweder `frontend.draw` oder das Level. Bei `StartLevel` den Ladebildschirm weiter zeigen, das Level laden (`WwdLevel::decode(data.load(r.level_path))`), dann ins Spiel. Am Levelende `show_booty(...)` mit Werten aus der Spiellogik, dann wieder Frontend. Esc im Spiel muss die Integration selbst behandeln (Window schließt sonst).
- Mauskoordinaten auf den Surface umrechnen: `x * surface_breite / window.width()` (siehe `run_menu`).
- Ton: `take_sounds()` je Bild abholen und an das Audio-Paket geben, `music()` bei Zustandswechsel vergleichen und die Schleife wechseln.
- Das Frontend nutzt den gemeinsamen `SpriteCache` für alle PID-Bilder; PCX hält es selbst (je Bild 1,2 MB, nur bei Bedarf geladen).

### Stand nach der Integration (engine/flow, `docs/module-flow.md`)

- Dieses Paket ist unverändert. `run_menu` ist aus `app/main.cpp` entfernt; das Frontend läuft in `Session` (ohne Optionen ab den Titelbildern, mit `-menu ziel[:KNOPF]` am Sprungziel). "Level starten" spielt jetzt das Level: der Ladebildschirm bleibt bis zum Ende des Ladens stehen, am Levelende kommt `show_booty` mit Werten aus der Logik (Zeit, Münzen von allen sichtbaren und verdeckten, Geheimbuchstaben, eigene Tode), Esc im Level führt über `show_menu` zur Levelwahl.
- Esc ist im ganzen Spiel `set_escape_closes(false)`. Nach jedem Wechsel Level/Menü gibt die Session Maus und Esc erst nach dem Loslassen weiter; das Frontend sperrt selbst nur beim Start.
- Skriptbefehl `button ID` klickt auf `button_center` (versetzt um die Lage der 640x480-Fläche im Bild).
- XP-Testrechner (30.11.2026) lief mit `-level 1`; der Menüablauf ist auf dem Entwicklungsrechner belegt (`integration-attract.png`, `integration-menu-area1.png`, `integration-loading.png`, `integration-esc-menu.png`, `integration-win-4-booty.png`).
