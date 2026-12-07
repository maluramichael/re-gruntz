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
| `engine/platform/window.h/.cpp` | `Window::set_escape_closes(bool)`, siehe Integration |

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
- `BootyStats`: `level_path`, `level_name` (leer = aus der Namensliste), `time_ms`, `survivors`, `deaths`, `tools`, `toys`, `powerups`, `coins`/`coins_total`, `secrets`/`secrets_total` (geheimer Schalter und geheimer Teleporter), `letters`/`letters_total`, `stage` und `warp_letters` (WARP-Zeile).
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
| Multiplayer | HOST, JOIN, BACK (Karte 3440). HOST: Feld Name und die Karten aus `GAME/MULTI`; JOIN: Felder Name und Adresse, CONNECT; Lobby: Karte, vier Plätze, MaxGruntz, START. Die drei Seiten sind eigene Gestaltung (das Original nutzt Dialoge), Sprungziele `host` und `join`; Näheres in `docs/module-netz.md` |
| Optionz | Sound Effectz, Voicez und Music 0 bis 10, Scroll Speed 1 bis 5, je mit "-" und "+", fünfte Zeile "Skip Intro Movies" ON/OFF (Karte 3424); jede Änderung gilt sofort (Ton über `SoundSink::set_levels` und `set_voice_level`, Scrollen über `LevelPlay::set_scroll_speed`) und steht in `options.ini` neben der Exe (`core/game_options.h`) |
| Custom Levelz | Questz-Level aus `<Spielordner>/Custom/*.wwd` als Schriftknöpfe mit dem Dateinamen (höchstens 8), Klick startet über den Ladebildschirm; Esc und Booty führen zurück auf diese Seite, Booty mit `CUSTOMLEVEL.PCX` |
| Questz | Training und 8 Gebiete |
| Gebiet | Stage 1 bis 4 (gesperrt, wenn das Level fehlt), darunter der Levelname des gewählten Stage |
| Moviez | Creditz (Abspann aus `STATEZ/CREDITZ/CREDITZ.TXT` über `CREDITS.PCX`); Intro, Final, Logo spielen die Smacker-Filme, wenn `MOVIEZ/GRUNTZ.FEC` im Spielordner liegt, sonst gesperrt (`docs/module-movies.md`); Final erst nach dem Sieg in Level 32 (`completed` in `progress.ini`, Karte 3456) |
| Loading | Gebietsbild, oben Gebietsname und "Stage n", unten Levelname, Ladebalken (1,5 s), "Loading..."; danach auf halbe Helligkeit mit "Click a mouse button or press any key to continue...", Maus oder Taste ergibt `StartLevel`. Lagen und Schriften pixelgenau am Original gemessen (Karte 3465); die Überschriften für Training, eigene Level und Battlez sind vermutet |
| Booty | `BG.PCX`, "Booty!", Levelname, die acht Zahlen der Spielhilfe in zwei Spalten (Time, Survivorz, Deathz, Toolz, Toyz, Powerupz, Coinz, Secretz), in Questz-Leveln die WARP-Buchstaben des Gebiets (gefundene drehen sich, verpasste Stufen mit `MISSED`), "PERFECT!" bei allen Münzen, Secretz und dem Buchstaben, Münze im Loch |

Töne: `SELECT.WAV` beim Wechsel auf einen anderen Knopf, `ACTIVATE.WAV` beim Auslösen, `PERFECT.WAV` oder `FANFARE.WAV` beim Bootybildschirm. Musik (`music()`): Titel `ATTRACT/SOUNDZ/TITLE.WAV`, Menü `MENU/SOUNDZ/MENU.WAV`, Abspann `CREDITZ/MIDIZ/PLAY.XMI`, Booty `BOOTY/SOUNDZ/LOOP.WAV`.

### Belegt und vermutet

Belegt: Bildinhalte und Frame-Bedeutung (gesichtet), Levelpfade, Gebietsbilder, Bilderreihenfolge in `CURSOR.ANI`, `BOOTY/SOUNDZ/LOOP` am Levelende (Dizgruntled `client/src/controllers/FortController.ts` spielt ihn bei "end").

Vermutet (nicht aus dem Original belegt, Dizgruntled baut das Originalmenü nicht nach, gruntz-unityverse nutzt Textknöpfe):

- Hintergrund: abgedunkeltes Titelbild (35 % Helligkeit). Der Unity-Nachbau zeigt TITLE1 als Menühintergrund (`Scenez/Menuz/MainMenu.unity`, Bild `MenuBackground_01.png`). Im Archiv gibt es kein eigenes Menühintergrundbild.
- Lage eigener Seiten (Optionz, Custom, Battlez): Überschrift oben mittig, Knöpfe als Spalte mittig. Die Seiten des Originals sind gemessen: Überschrift bei y 8, erster Knopf 20 darunter, dann je 10 Abstand (Höhen auf gerade Zahlen abgerundet). Reihenfolge auf Moviez vermutet.
- Münze aus `CURSOR` als Markierung links neben dem gewählten Knopf und im Loch des Bootybildschirms. `CURSOR.ANI` nennt Bilder bis 19, es gibt 15: die Nummer wird umgebrochen.
- Gedrückt: kein eigenes Bild, der hervorgehobene Knopf rückt um 2 Pixel.
- Gesperrt ohne `FRAME003`: `FRAME001` auf 45 % abgedunkelt.
- Ladebalken: Lage gemessen, die Schrittweite der überlappenden Füllstücke und die Dauer von 1,5 s sind vermutet (das Original lädt, so lange es dauert).
- Punktweiser Übergang zwischen Menübildschirmen (`gfx/dissolve.h`, 300 ms): im Original gesehen, Dauer und Pixelreihenfolge eigene Wahl; nur im bedienten Fenster, Aufnahmen bleiben unberührt.
- Bootybildschirm: Anordnung und Beschriftung (englisch wie das Spiel, die Schriften haben keine Umlaute); Anordnung nicht am Original gesehen.
- Abspann: Zeilen ohne Einrückung als Überschrift (MEDIUM, gelb), eingerückte als Namen (SMALL, weiß), 40 Pixel je Sekunde.
- Töne und Musik je Zustand wie oben.
- Optionz und Custom Levelz: das Original öffnete dafür Windows-Dialoge der Exe (Ressourcen in `Gruntz.exe` 1.01: "Sound Effectz", "Music", "Scroll Speed", "Disable Sound Effectz", "Disable Music", "Load Custom Level"; Zeichenketten "\custom\*.wwd", "Custom Questz Level: "). Projektinhaber wollte am 06.12.2026 Menüseiten im Stil des Spiels; Anordnung, Wertebereiche und die Geschwindigkeiten 200, 300, 400, 550, 700 Pixel je Sekunde sind eigene Wahl. Titel ist jeweils das Knopfbild, das zur Seite führt (`MAINMENU/OPTIONZ`, `SINGLEPLAYER/CUSTOMLEVELZ`). "<", ">" und "%" zeichnen die Spielschriften als leere Kästchen, deshalb "-", "+" und Zahlen ohne Prozent. Battlez-Karten erkennt die Liste am Namen im Kopf ("Gruntz - Battlez n", vermutet, alle Beispielkarten des Editors heißen so) und lässt sie weg (Karte 3406). Ein eigenes Level schaltet nichts frei; Musik: erste Stufe seines Gebiets.
- Levelnamen: die WWD-Köpfe tragen nur "Gruntz - Level Set n" (alle 37 Questlevel in `GRUNTZ.REZ` und die 7 im Patch, Feld bei 0x10), die Schlachtfelder "Gruntz - Battlez n". Die angezeigten Namen ("the giant rock" ...) stehen in der Stringtabelle von `Gruntz.exe` (33143 bis 33178); die Liste aus Dizgruntled `client/src/ui/Menu.tsx` (MIT) ist nur noch der Ersatz ohne Exe.

## Beweisbilder

Auf Entwicklungsrechner mit `.local/bin/gruntz.exe -data .local/game -menu <ziel[:KNOPF]> -shot <datei>.bmp -shot-at 2`, umgewandelt nach PNG unter dem Bilderordner (`screenshots` in `.local/machine.json`):

Karte 3264 unter `<bilder>/re-gruntz/3264/`: `optionen.png`, `eigene-level.png`, `hauptmenue.png`. Tests `feature_menu_options`, `feature_menu_custom_levels` (`tests/test_menu_options.cpp`).

`frontend-attract.png`, `frontend-main.png` (Single Player hervorgehoben), `frontend-single.png`, `frontend-questz.png`, `frontend-area3.png`, `frontend-area6.png`, `frontend-training.png`, `frontend-moviez.png`, `frontend-help.png`, `frontend-credits.png`, `frontend-loading.png`, `frontend-booty.png`.

## Offene Punkte

- Battlez: siehe docs/module-battlez.md (Kartenliste, Setup, Statz-Seite). Optionen ohne "High Detail", "Easy Mode" (Wirkung nicht belegt) und Videoauflösung (die steht beim Launcher bzw. in `gruntz.ini`). Mehr als 8 eigene Level werden nicht geblättert.
- Bootybildschirm ohne Glitzern (`GLITTER1.ANI`) und ohne Weltstatistik nach der vierten Stufe.
- Sind alle vier WARP-Buchstaben eines Gebiets da, gibt das Original nach der vierten Stufe Cheatcodes aus (`[BootyCheatz]` in ATTRIBUTEZ nennt je Gebiet drei Einträge). Die Engine hat keine Cheats und zeigt nur eine Meldung.
- `STATEZ/BOOTY/SCREENZ/MULTI.PCX` und `CUSTOMLEVEL.PCX` werden noch nicht genutzt.
- Ob die FNT-Pixelwerte Deckkraft oder Palettenindizes sind, ist offen.
- Lauf auf dem XP-Testrechner steht aus (dieses Paket lief nur auf dem Entwicklungsrechner).

## Integration

- Geänderte Bestandsdateien:
  - `engine/platform/window.h/.cpp`: neuer Schalter `set_escape_closes(bool)` (Vorgabe `true`, Verhalten unverändert). Das Menü braucht Esc als "zurück", deshalb schaltet `-menu` ihn ab.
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
