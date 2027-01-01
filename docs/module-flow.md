# Modul flow: Zusammenspiel der Pakete (Integration)

Ordner `engine/flow/`, Test `tests/test_integration.cpp`. Führt die vier Pakete anim/scene, game, audio und frontend zu einem Spiel zusammen: Titelbilder, Menü, Levelwahl, Ladebildschirm, Level mit Maus, Bootybildschirm, zurück ins Menü. Kennt kein Fenster und kein Tongerät; `gruntz.exe` (`app/`) gibt Eingaben in Bildpixeln hinein, zeichnet in einen `Surface` und reicht Töne an DirectSound und MIDI weiter. So läuft der ganze Ablauf auch im Test ohne Fenster.

## Dateien

| Datei | Inhalt |
|---|---|
| `flow/pointer.h/.cpp` | `fit_view` (Bildgröße und Lage im Fenster: gleichmäßig skaliert, `-res` ist die Mindestfläche, das Fenster zeigt mehr Welt statt zu verzerren; ganzzahlig nach der 10-%-Regel aus re-sacredgold, gebrochen, wenn der ganze Faktor das Bild um mehr als ein Viertel verkleinern würde), `window_to_surface` (über dasselbe Rechteck zurück), `surface_to_world`, `PointerTracker` (Klick, Rahmen, Rechtsklick aus dem Tastenzustand je Bild) |
| `flow/script.h/.cpp` | `parse_script`, `ScriptPlayer`: Testskript für `-script` |
| `flow/sound_sink.h` | `SoundSink`: Schnittstelle für Töne und Musik |
| `flow/level_totals.h/.cpp` | Toolz, Toyz, Powerupz, Münzen und WARP-Buchstaben eines Levels für den Bootybildschirm |
| `flow/level_play.h/.cpp` | `LevelPlay`: Game + LevelView + Ton für ein Level, Kamera, Ereignisse, Speichern. Weitere Teile derselben Klasse: `level_keys.cpp` (Tasten, Gruppen), `level_pointer.cpp` (Maus, Action Optionz), `level_overlays.cpp` (Flüche, Zeiger, Meldungen, Rückfrage, Hilfe), `level_minimap.cpp`, `level_sound.cpp` (ANI-Ereignistöne, Ambient) |
| `flow/lost_dialog.h/.cpp` | `LostDialog`: "Mission Failed!" with the reason and the choices, see [After a defeat](#after-a-defeat) |
| `flow/side_bar.h/.cpp` | `SideBar`: Seitenleiste im Level mit fünf Reitern (Karte 3263) |
| `flow/minimap_colors.h/.cpp` | Teamfarben der Übersichtskarte (Karte 3465) |
| `assets/exe_minimap.h/.cpp`, `assets/exe_minimap_table.inc` | Kachelfarben der Übersichtskarte aus der `Gruntz.exe` des Spielers: Positionstabelle und Leser (Karte 3493) |
| `flow/session.h/.cpp` | `Session`: Frontend und Level im Wechsel, Musik, Esc, Sieg und Niederlage; `find_level_path` |
| `flow/session_net.cpp` | Netzspiel in der `Session`: HOST, JOIN, Lobby, Start, laufende Partie, Ende (Karte 3440) |
| `flow/session_online.cpp`, `flow/online_lobby.*` | List of open games: own game on the lobby server, JOIN page (GRU-7082, `docs/module-netz.md`) |
| `flow/chat.h/.cpp`, `flow/session_chat.cpp` | Chat of a network game: line, list and drawing; keys in lobby and level (GRU-7631, `docs/module-netz.md`) |
| `flow/net_game.h/.cpp` | Befehle zwischen Spiel und Netz, Spiel als `net::Simulation`, Prüfung der Karte |
| `app/main.cpp` | Fenster, Hauptschleife, Optionen an die Session, Skript, Bildaufnahmen |
| `app/options.cpp`, `app/app.h` | Befehlszeile, Uhr |
| `app/audio_sink.h/.cpp` | `DeviceSink`: `SoundSink` über `AudioDevice` und `MusicPlayer` |
| `app/preview.cpp` | Prüfoptionen ohne Spiellogik (`-grunts`, `-grunt-gallery`, `-music`, `-sound`), wie vor der Integration |

Abhängigkeiten: `flow` nutzt `game`, `scene`, `anim`, `frontend`, `audio/sound_table` und `assets`, keine Windows-Header. Nur `app/` kennt Fenster, DirectSound und MIDI.

## Ablauf

| Zustand | Weiter mit |
|---|---|
| Frontend (Titel, Menü, Hilfe, Abspann) | `Frontend::update` mit Maus und Esc; `StartLevel` setzt das Level als ausstehend |
| Freischalten | Level 1 bis `unlocked` wählbar, ein Gebiet ab seinem ersten Level, Training immer; Sieg in Level N schaltet N + 1 frei, Schnellstart nimmt das höchste freie Level. `gruntz.exe` liest und schreibt `progress.ini` neben der Exe (`unlocked = N`, `warpN` = in Level N gefundene WARP-Buchstaben als Bits W A R P, `statsN` = numbers of the last win in level N for the area statistics: time in ms, survivors, deaths, then found and total of tools, toys, powerups, coins and secrets; geschrieben nach jedem Sieg in einem Questz-Level, Karte 3456), im Hintergrundmodus ist alles frei (Karte 3262, Test `flow_unlock_levels`) |
| Pause | P oder "Pause Game" im Reiter Game hält das Level an und lässt es weiterlaufen; in der Pause steht gelb "Game Paused" über dem Spielfeld und der Knopf heißt "Resume Game" (wie im Original, Karte 3465). Die Taste P ist vermutet (Tests `flow_pause`, `ui_side_bar_game_tab`) |
| Kontrollpunkt und Neustart | Beim Ereignis `Checkpoint` sichert `LevelPlay` Spiel (`Game::snapshot`, Kopie des ganzen Zustands wie Dizgruntled `saveLevel`), Ansicht, Kamera und Tode; `Session::restart_from_checkpoint` setzt alles zurück, `Session::restart_level` lädt das Level neu. Vorläufig auf den Tasten C und R, bis das Spielmenü (Karte 3263) Knöpfe hat; was nach einer Niederlage kommt, steht unter [After a defeat](#after-a-defeat) (Tests `flow_restart_from_checkpoint`, `flow_restart_level`) |
| Speichern und Laden | Seitenleiste "Save Game" schreibt `savegame.txt` neben der Exe (`flow/save_game.h`): Level, Levelzeit, Kamera und alle Befehle des Spielers mit Levelzeit (`GameCommand`: Auswahl, Rahmen, Laufen, Werkzeug, Spielzeug, Chip, Abwurf). "Load Game" und Einzelspieler LOADGAME laden das Level neu und spielen die Befehle stumm zu ihren Zeiten nach (`LevelPlay::restore_from`); das geht, weil die Logik in festen Schritten mit eigenem Zufallsgenerator läuft. Auch die Auswahl gehört dazu, sie zieht über die Stimmen Zufallszahlen. Belegt im Test: ganzer Lauf durch Level 1 nachgespielt ergibt denselben Sieg zur selben Zeit (`game_win_level1`), Laden stellt Grunts, Zeit und Münzen wie beim Speichern her (`flow_save_load_game`). Ein Platz, eigenes Textformat (nicht `Slot1.sav` des Originals); Laden dauert so lange wie das Nachrechnen (Level 1: unter 1 s) |
| Geheimlevel | Jedes der 32 Level hat einen `SecretLevelTrigger`; `powerup` ist eine Werkzeugnummer, `damage` die Pickup-Nummer eines Spielzeugs (gelesen an allen Leveln: Gebiet 1 nur Jo-Jo, Gebiet 2 Schwert, Gebiet 3 Spy mit Babywalker, Gebiet 4 Timebomb ...). Ein eigener Grunt mit beidem auf der Kachel löst `GameEventKind::SecretLevel` aus, die Session lädt dann `AREA<n>/WORLDZ/LEVEL<100+n>.WWD`, wenn es im Archiv liegt. Belegt im Archiv ist nur `AREA1/WORLDZ/LEVEL101.WWD`; Fanseiten (gooroosgruntz.info/secret_level.html, Forum gooroosgruntz.proboards.com Thread 2749) sagen, dass nur dieses eine Geheimlevel ins Spiel kam und dass die WARP-Buchstaben nicht dorthin führen, sondern Schummelcodes freischalten. Ziel nach Gebiet und Bedingung sind vermutet, die Zeile "Secret levels via warp letters" in `progress/features.txt` trägt den alten Namen (Liste eingefroren). Test `flow_secret_level` |
| Laden | Der Ladebildschirm zeigt Gebiet und Stage, Levelname, Balken und "Loading...". Ist der Balken voll (1,5 s), wird er abgedunkelt und wartet mit "Click a mouse button or press any key to continue..." auf Maus oder Taste (Texte aus `Gruntz.exe`); erst danach lädt `LevelPlay`. Unbeaufsichtigt (`-script`, `-shot`, `-headless`, Hintergrundmodus) geht es nach 2 s von selbst weiter (`Frontend::set_loading_auto_ms`). `-level`, `-replay`, Neustart, Laden eines Stands und Geheimlevel haben keinen Ladebildschirm |
| Level | `LevelPlay::update`. Esc schließt erst Hilfetext, Action Optionz oder Vormerkung, sonst fragt "Quit, are you sure?" (`STATUSBAR/TABZ/DIALOG`): Yes führt zur Levelwahl, No zurück. Solange steht das Spiel, Leiste und Spielfeld sind gesperrt (so im Original). Esc als No ist vermutet; "Quit" im Reiter Game fragt nicht (am Original nicht geprüft). `Won`: sofort `show_booty` (die Logik meldet Won erst nach der Abgangsanimation); `Lost`: siehe [After a defeat](#after-a-defeat) |
| Booty | A click ends the flight of the warpstone, after a finished area the next one shows the area statistics (`Session::area_statistics`), dann: Levelwahl des Gebiets, nach Battlez die Kartenliste (Test `flow_battlez_booty`), nach einem eigenen Level die Seite Custom, nach einem Netzspiel die Mehrspieler-Seite |
| Netzspiel | Das Spiel rechnet nur mit den Zügen des Hosts und läuft auch bei offener Rückfrage, Optionz oder Hilfe weiter. Yes in der Rückfrage verlässt die Partie, das eigene Team gibt auf. Pause, Speichern, Laden und Neustart sind aus (`docs/module-netz.md`) |

- `-level N` beginnt gleich im Level, danach geht es wie gewohnt über den Bootybildschirm ins Menü. `-menu ziel` beginnt das Frontend an einem Sprungziel; "Level starten" spielt jetzt das Level.
- Nach jedem Wechsel zwischen Level und Menü zählen Maus und Esc erst nach dem Loslassen. Sonst würde das Esc, das das Level verlässt, im Menü gleich noch eine Seite zurückgehen (das Frontend selbst sperrt nur beim Start).
- `Window::set_escape_closes(false)` gilt im ganzen Spiel; das Fenster schließt nur über den Rahmen oder "Quit" im Hauptmenü.

## Maus im Level

- Fensterpixel auf Bildpixel: `x * bild_breite / fenster_breite` (wie `run_menu` im Frontend-Paket), stimmt bei `-scale 2` und bei vergrößertem Fenster. Bildpixel auf Weltpixel: `kamera + x` (Hauptebene, ohne Parallaxe), wie in `docs/module-game.md`.
- Linksklick (Loslassen mit höchstens 4 Pixeln Bewegung): ein eigener Grunt wird gewählt (`select_at`), sonst siehe "Linksklick und Mauszeiger". Ziehen mit links: `select_rect`, der Rahmen wird weiß gezeichnet. Umschalt fügt zur Auswahl hinzu. Rechtsklick (beim Drücken): `command_move` (läuft, auf einem Gegner greift er an). Die Schwelle von 4 Pixeln ist eigene Festlegung.
- Action Optionz (Karte 3258), belegt durch die Hilfetexte in `Gruntz.exe` ("RIGHT-CLICK on your Grunt to bring up the action optionz, LEFT-CLICK on the squeak toy icon, and then LEFT-CLICK on the ground", "pressing the 'T' key ... and the 'Y' key"): Rechtsklick auf einen eigenen Grunt wählt ihn und öffnet über ihm `GAME/IMAGEZ/ACTIONOPTIONZMENUBAR` (72x47, Felder für Werkzeug bei (12,14) und Spielzeug bei (40,14), je 24x24, ausgemessen) mit den Chips `NORMCHIPZ` bzw. unter der Maus `HIGHCHIPZ`. Linksklick auf einen Chip merkt Werkzeug oder Spielzeug vor, der nächste Linksklick auf eine brauchbare Stelle ist `command_use` bzw. `command_toy` (auf den Grunt selbst: er spielt selbst). Zauberstab (`command_cast`, Hilfe "Magic Wandz") und Schriftrolle wirken gleich beim Klick auf ihren Chip. T und Y tun dasselbe für genau einen gewählten Grunt, nochmal drücken hebt die Vormerkung auf. Rechtsklick oder Esc heben sie auf, ebenso eine andere Auswahl. Lage des Kastens über dem Grunt ist vermutet. Test `ui_action_optionz`.
- Seitenleiste (Session-Vorgabe an, `Session::set_side_bar`; `LevelPlay` ohne sie für die übrigen Tests): 160 Pixel, rechts, links oder eingeklappt (siehe "Side Tabz, Grunt-Kamera, Lage der Leiste"). Das Spielfeld (`play_x`, `play_w`) ist so viel schmaler, die Kamera (`cam_x` = linke Kante des Spielfelds) begrenzt und zentriert danach. Maus über der Leiste geht nicht ans Spielfeld (Tasten dort gelten als losgelassen). `bar_input` läuft jedes Bild vor der Pause, damit "Pause Game" sie auch wieder aufhebt. Ist das Bild höher als 480, bleibt die Leiste unten schwarz.
- Mauszeiger: im Level zeichnet `LevelPlay` ihn selbst über Spielfeld und Leiste, der Windows-Zeiger ist dort über `WM_SETCURSOR` aus (`Window::set_system_cursor`, wie re-nfsu), im Menü an. Die PIDs sind 32x32 ohne Versatz; Klickpunkt links oben ist vermutet. Welches Bild wann, steht unter "Linksklick und Mauszeiger".
- Scrollen: Pfeiltasten oder Maus am Bildrand (WASD scrollt seit Karte 3442 nicht mehr: A, S, D wählen die Seiten der Leiste wie im Original) bzw. Maus am Bildrand (8 Pixel, 400 Pixel je Sekunde, vermutet), Mausrand nur mit echter Maus und Fenster im Vordergrund.

## Linksklick und Mauszeiger (Karte 3454)

Nach der Hilfe ("Using the Mouse", "Dynamic Mouse Pointer", "Toolz", "Toyz"). Zeiger und Klick fragen dieselbe Funktion, `Game::can_act(grunt, kachel, art)`; die Kachelbedingungen der Werkzeuge stehen nur einmal (`tool_fits`), auch für die Spiellogik.

Ohne Vormerkung (`Aim::Pointer`), nur bei genau einem gewählten Grunt:

| Werkzeug | Symbol und Werkzeugbefehl bei Linksklick |
|---|---|
| Gauntletz | brechbare Kachel |
| Schaufel | Loch oder Erdhügel |
| Goober | Grunt-Pfütze, die niemand aussaugt |
| Ziegel | Ziegelboden mit weniger als drei Ziegeln |
| Spion | Ziegel, Brechbares, Loch oder Erdhügel, Spielzeugkiste |
| jedes außer Zauberstab und Warpstein | Gegner (vermutet) |

Sonst steht die Hand (`CURSORZ/POINTER`, erstes Bild), und der Linksklick ist ein Laufbefehl. Die Hilfe nennt fürs Laufen nur die rechte Taste; ob das Original beim Linksklick mit der Hand gar nichts tut, ist am Original nicht geprüft.

Vorgemerkt (`Aim::Tool`, `Aim::Toy`) steht immer das Symbol des Werkzeugs bzw. Spielzeugs. Kann der Grunt es dort benutzen, läuft es durch seine Bilder und der Klick gilt; sonst steht es still, der Klick tut nichts und die Vormerkung bleibt. Fernwaffen: nur in Reichweite, Wingz nur auf Gegner. Bombe: jede andere Kachel. Zeitbombe: begehbarer Boden. Feder: Zielkachel, auf der er stehen kann. Spion: jede Kachel (vermutet). Nahkampfwerkzeuge: Gegner. Spielzeug: Gegner, freie Kachel für die Kiste, der Grunt selbst. Ausdauer und ob ein Weg dorthin führt, prüft der Zeiger nicht (vermutet). Bildwechsel alle 100 ms (vermutet).

Reichweitenlinie ("Weapon Range Line"): bei vorgemerkter Fernwaffe vom Grunt zum Zeiger, rot, wenn er dorthin schießen kann, sonst dunkelgrau. Farbwerte und Breite sind vermutet.

Spielzeug an einen Gegner: der Grunt geht neben ihn, auch mit Fernwaffe oder Bombe (das gilt auch für die Toyer der Computergegner). Zauberstab und Warpstein greifen nicht an: die Gruntz des Spielers stellen sich nur neben den Gegner und wehren sich nicht. Computergegner mit Zauberstab schlagen weiter zu (Schaden 0, Dizgruntled), am Original nicht geprüft.

Grunt aus dem Ofen ("The Gruntz Page"): Drücken auf einen vollen Ofen nimmt ihn an den Zeiger (`CURSORZ/FLAILINGGRUNT`, Dizgruntled `dragGrunt`). Mit gedrückter Taste ins Spielfeld gezogen setzt das Loslassen ihn auf einen eigenen Erschaffungspunkt oder legt ihn zurück; in der Leiste losgelassen bleibt er am Zeiger, der nächste Klick auf den Punkt setzt ihn ab, Rechtsklick oder Esc legen ihn zurück. Doppelklick auf einen Erschaffungspunkt ("Hot Keyz") setzt ebenfalls ab (500 ms, vermutet); solange ein Grunt gebacken ist, schickt der Linksklick deshalb niemanden auf den Punkt (vermutet). Der Befehl `DropGrunt` merkt sich den Ofen. Ob das Original über einem vollen Ofen den Zeiger `CURSORZ/OVENMIT` zeigt, ist offen und nicht umgesetzt, ebenso das Blinken der Punkte.

Schredder ("The Shredderz"): einen Chip der Maschine ziehen und über dem Schredder loslassen (`Game::discard_slot`). Die Bilder des Schredders laufen noch nicht.

Prüfung: `tests/test_mouse.cpp`.

## Tastenbelegung im Level (Karte 3442)

Nach der Hilfe (Thema "Hot Keyz", `GRUNTZ.HLP`). Tasten kommen als Flanken in `LevelInput::keys` (`flow/keys.h`, Windows-Tastencodes), Tests lösen sie ohne echte Tastatur aus (`tests/test_hotkeys.cpp`).

| Taste | Wirkung |
|---|---|
| A, S, D, F, G | Seiten der Leiste: Gruntz, Resource, Statz, Battlez (nur in Battlez), Game |
| Strg+Ziffer, Ziffer | Gruppe 1 bis 9 zuweisen bzw. wählen; nochmal dieselbe Ziffer zentriert auf die Gruppe |
| C, Strg+C | auf die Auswahl zentrieren; Strg+C schaltet bei genau einem gewählten Grunt die Grunt-Kamera ein (Karte 3512) |
| [, ], -, + | Leiste nach links, nach rechts, einklappen, zurückholen auf die alte Seite (Ziffernblock - und + ebenso) |
| Strg+Linksklick | Grunt an- oder abwählen |
| Z | die gewählten Gruntz bleiben stehen (ein begonnener Schritt wird beendet) |
| H, Tab, Umschalt+Tab | Heimatfort, Forts vor- und rückwärts |
| Strg+Leertaste, Leertaste, Umschalt+Leertaste, Rückschritt | Kartenpunkt setzen, durch die Punkte vor und zurück, aktuellen entfernen |
| Ziffernblock 1, 4, 7, NumLock | Werkzeug 1 bis 4 aus der Grunt-Maschine greifen (der nächste Klick gibt ihn dem Grunt) |
| Ziffernblock 2, 5, 8, / | Spielzeug 1 bis 4 greifen |
| Ziffernblock 3, 6, 9, * | Ziegel 1 bis 4 greifen |
| Ziffernblock Komma, 0 | gegriffenen Gegenstand schreddern; gebackenen Grunt greifen (Klick auf ein eigenes Pad; Rechtsklick oder Esc legen zurück) |
| F2, F5, F3, F8 | speichern, Schnellspeichern, laden, Schnellladen (ein Stand, `savegame.txt`) |
| Strg+M, Strg+S, Strg+V | Musik, Geräusche bzw. Stimmen aus und an |
| T, Y, Esc | Werkzeug bzw. Spielzeug vormerken, Aktion abbrechen bzw. Rückfrage zum Verlassen |

Eigene Tasten ohne Entsprechung: P Pause, R Level neu, F9 zurück zum Kontrollpunkt. F1 zeigt die Hilfeseite über dem Level, Alt+F4 schließt das Fenster (Windows). Enter opens the chat line, only in a network game ([module-netz.md](module-netz.md#chat-gru-7631)); while it is open none of these keys reaches the level.

Diese vier gehen wie im Original nach dem getippten Zeichen (`WM_CHAR`, `FUN_004cbb20`: `[`, `]`, `-`, `+` und `=`), egal auf welcher Taste es liegt; Haupttastatur und Ziffernblock gelten gleich. `Window::take_keys` macht daraus die Codes aus `flow/keys.h`, die auch Skripte (`key 219`) benutzen. Auf deutscher Tastatur liegen `[` und `]` auf AltGr+8 und AltGr+9: solange AltGr (Strg+Alt) unten ist, kommen nur Zeichen an, keine Ziffern und kein Strg, also wird keine Gruppe zugewiesen (Tests `display_typed_bar_keys`, `ui_hotkeys_altgr_brackets`).

## Seitenleiste

Bilder aus `GAME/IMAGEZ/STATUSBAR`, Lage nach Dizgruntled `client/src/draw/SideBar.ts` (Mitte der Leiste 80 Pixel rechts der linken Kante, 240 von oben; Bilder um ihren Anker gezeichnet). Teile mit Teamfarbe in ORANGE.

| Reiter | Inhalt |
|---|---|
| Gruntz | Fünf Öfen (`GRUNTOVEN` Bild 26 voll, 1 leer, `Game::oven`, fünf wie in der Logik), Brunnen mit Goo (`Game::goo`; Dizgruntled schneidet das obere Goo-Bild auf 45 Pixel je Pfütze zu, hier wird es ganz, nur höher gezeichnet, eigene Vereinfachung), Schildchen "Ovenz" und "Well". Lagen am Original gemessen (Karte 3465) |
| Resource | Grunt-Maschine: `MACHINE` Bild 1 (Grunt am Rad, 64x51) und Bild 43 (Glas mit Fächer, 116x56; Dizgruntled zeichnet es nicht, am Original zu sehen). Das Fenster im Glas (ausgemessen: Pixel 30 bis 53 x 16 bis 39) liegt über `WINDOWBACKGROUND` und dem nächsten Megaphon-Gegenstand in Grau (`GREYCHIPZ`, `Game::next_megaphone_item`) bei (4, -12). Die 12 Plätze aus `Game::machine_slots` als `INGAMEICONZ/NORMCHIPZ/FRAME<Pickup-Nummer>`; ein neuer Chip fällt in 1000 ms linear von y = 38 auf seinen Platz (`Game::machine_slot_time`, Dizgruntled tween). Ein liegender Chip lässt sich auf einen eigenen, ruhenden Grunt ziehen (`Game::give_slot`, Dizgruntled `InputController.pickupChip`), er hängt dabei am Zeiger, über dem Schredder losgelassen ist er weg. Die Animationen von Rad (Bilder 1 bis 42) und Glas (43 bis 68) laufen noch nicht |
| Statz | 15 feste Zeilen wie im Original, links je ein Pfeil (`ARROW` Bild 4), vier Plätze zu 20 Pixeln: Kopf auf grünem, gelbem oder rotem Grund (`SMALLICONZ` 36 bis 38; ab 16 von 20 Lebenspunkten grün, ab 8 gelb, sonst rot, entsprechend 80 und 40 von 100 in `FUN_004e9980`), Totenkopf (39) bei Tod, Werkzeug (Bild 1 bis 22 in der Reihenfolge von `Pickup.ts`), Spielzeug (23 bis 32), Gruppe (Ziffer 41 bis 49, Stern 50 bei mehreren, `SideBar::set_group_mask`), roter pulsierender Rahmen (`SELECTEDBAR`, 10 Bilder je 100 ms) bei Auswahl. Ein neuer Grunt bekommt die erste freie Zeile, die beim Start vorhandenen stehen in absteigender Nummer (an Level 1 mit zwei Gruntz gesehen, die Regel ist vermutet). Linksklick auf die Zeile wählt den Grunt und zentriert auf ihn, Doppelklick schaltet die Grunt-Kamera ein, der Pfeil öffnet den Side Tab (Karten 3441, 3512) |
| Multiplayer | Im Einzelspiel grau (Bild 4) und nicht wählbar, nach Projektinhabers Aufnahme des Originals. In Battlez die Battlez-Seite (Hilfe: "Battlez Page"): vier Warlord-Köpfe (`MULTIPLAYERTAB/HEAD1` bis `HEAD4`, 2 x 2) wählen das Team, darunter dessen Gruntz (60 x 18, drei Plätze, ohne Gruppe und Auswahl) |
| Game | Startseite jedes Levels. Warpsteine (Stufe im Gebiet - 1, auch im Training; Lage der Teile 1 bis 3 am Original gemessen, Teil 4 ungeprüft) oben anstelle der Übersichtskarte, "Pause Game" bzw. "Resume Game", "Save Game", "Load Game", "Optionz" (Bildersatz `SETTINGS`), "Help", "Quit" (Bild 2 unter der Maus), "Destruct". Optionz und Help öffnen die Seiten des Menüs über dem stehenden Level (das Original nutzte für Optionz vermutlich einen Dialog, nicht geprüft). Save und Load siehe Ablauf (Karte 3262). Destruct (nur Questz, Karte 3456): ein Linksklick, alle eigenen Gruntz sprengen sich, der König spielt `WARLORDZ/KING/DEATH.ANI`, danach ist das Level verloren; in der Pause ohne Wirkung |

Im Original liegen unter `STATUSBAR/TABZ/GAMETAB` auch `AUDIO`, `DISPLAY`, `SETTINGS`, `REPLAYLEVEL`, `QUITTOMAINMENU`, `RESUME`, `MISSIONSTATUS`, `PLAYNEXTLEVEL` und unter `TABZ/DIALOG` ein Ja/Nein-Dialog (`AREYOUSURE`, `YES`, `NO`, `REASON`, `STATZ`). `REPLAYLEVEL`, `QUITTOMAINMENU`, `MISSIONSTATUS`, `REASON` und `STATZ` kommen nach einer Niederlage ([After a defeat](#after-a-defeat)); `AUDIO`, `DISPLAY` und den Dialog nach einem Sieg (`PLAYNEXTLEVEL`) nutzt die Engine noch nicht. Hilfebücher: `smarts` des `InGameText` ist die Nummer eines Eintrags der Stringtabelle von `Gruntz.exe` (Dizgruntled `data/HelpText.ts` führt dieselben Nummern ab 32771). `assets/exe_strings.h` liest die Tabelle zur Laufzeit aus der Exe im Spielordner (nur die Datei, nach der PE/COFF-Beschreibung), der Text kommt also nicht ins Repo. 1160 ms nach dem Aufheben (HELP_DELAY) steht er gelb in `SMALL.FNT` über dem halb abgedunkelten Spielfeld, das Spiel hält an, ein Klick oder Esc schließt ihn (Dizgruntled pausiert ebenso). Kasten, Schrift und Farbe sind eigene Gestaltung, das Aussehen im Original ist nicht geprüft.

Übersichtskarte (Karte 3465): im dunklen Fenster oben in `MAINBAR`, auf allen Reitern außer Game. Maßstab und Lage wie im Original (`FUN_004a3810`): ganze Pixel je Kachel, höchstens 3, mittig im Rechteck x 500 bis 620, y 5 bis 125. Jede Kachel steht wie im Original in einer festen Farbe je Gebiet und Kachelnummer (folgt Kachelwechseln). Die Farben stehen nicht im Repo: `assets/exe_minimap` liest sie beim ersten Zeichnen eines Levels an festen Stellen der `Gruntz.exe` 1.01 im Spielordner, nichts davon wird ausgeführt (`docs/entscheidungen.md`, Karte 3493). Fehlt die Datei oder passt der Prüfwert über die acht Farbfunktionen nicht (1.00 von der CD), steht jede Kachel in der mittleren Farbe ihres Bilds und das Log nennt es. Tests: `tests/test_minimap_colors.cpp`. Außerdem: die Fläche 3 x 3 unter einem Fort ist schwarz, Gruntz sind eine Kachel in der Teamfarbe (heller bei Auswahl, vermutet), der weiße Rahmen umfasst alle angeschnittenen Kacheln. Drücken oder Ziehen auf der Karte setzt den Ausschnitt. Das Blinken des Originals und die rote Zahl oben rechts sind nicht nachgebaut.

## After a defeat

The level stays on the screen, a dialog comes over it. Read in `Gruntz.exe` 1.01 and, where the table says so, seen in the running original (level 1 of Questz, lost with the Destruct button, 640x480).

| What | Original | Proof |
|---|---|---|
| Reason | "Lost all Gruntz" (3), "Time expired" (4), "Fortress overtaken" (5), "Lost Warpstone" (6). The number is the picture of `DIALOG/REASON` and the argument of 0x0047c2a0; 1 and 2 are the two wins | 3 seen, others read |
| Delay | The king dies too (0x00445510). When he is gone, 1000 ms pass (0x00444de0). Without a king it is 3000 ms | read |
| Side bar | Unfolds, shows the Game page, "Mission Failed!" in place of the buttons (0x004d6470, 0x005016b0) | seen, except for unfolding |
| Dialog | In the middle of the playfield, the game stands still. "Mission Failed!", the reason, "Replay Level" and "Quit", yellow under the mouse (0x0050a470) | seen |
| Replay Level, key R | The same level from the start, with its loading screen (0x00489f1a) | button seen, key read |
| Quit, key Q | Main menu (0x0048994b) | button seen, key read |
| Key S | Changes to the booty state although nothing was stored (0x00486100). No button names this key | the program crashed (one run) |
| Esc | Nothing | seen |
| Battlez | "Statz" in place of the two buttons, and "Observe" while two or more teams are left | read |
| Sound | `TABHIGHLIGHT1` with every choice (0x004fea40), no music and no sound of its own for the defeat | read |

The engine does the same: `Game::lost_reason` and `Game::lost_dialog_delay` say why and when, `LevelPlay::open_lost_dialog` opens `LostDialog`, `Session::step_lost_dialog` carries out the choice. Dialog and side bar match the original pixel for pixel in the run named above. Different, on purpose or still open:

- "Replay Level" starts at once, without the loading screen, like the key R in the level.
- "Quit" leads to the level choice, like "Yes" in the question of Esc.
- S shows the booty screen with the numbers of the lost level instead of a crash.
- F9 goes back to the checkpoint, before the dialog and in it. The original offers no checkpoint here.
- Battlez has only "Statz", never "Observe". The time until the dialog there (2 s after the defeat is certain) is assumed.
- A network game goes on to the statistics without the dialog.

Tests: `integration_lost_*` (`tests/test_lost.cpp`), `item_warpstone_lost`, `item_time_up_lost`.

## Side Tabz, Grunt-Kamera, Lage der Leiste (Karte 3512)

Nach der Hilfe ("Statz Page", "Side Tab Arrowz", "Side Tabz", "Hot Keyz"). Lagen und Verhalten sind an `Gruntz.exe` statisch gelesen (nichts ausgeführt), die Bilder kommen aus dem Archiv. Alles ist reine Anzeige auf dem eigenen Rechner; der einzige Befehl ans Spiel ist die Auswahl, im Netzspiel läuft sie wie jede Auswahl über den Host.

| Thema | Verhalten | Beleg |
|---|---|---|
| Side Tab | je Statz-Zeile ein Reiter von 28 x 17 Pixeln außen an der Leiste zum Spielfeld hin, Höhe wie die Zeile (200 + 18 i): `STATZTAB/TABONLEFT` bei Leiste rechts, `TABONRIGHT` bei Leiste links, darauf nur der Kopf (grün, gelb, rot, Totenkopf), 1 Pixel zur Leiste hin | `FUN_005051a0`, `FUN_004e9730`, `FUN_004e9980`, `FUN_004e9af0` |
| Öffnen, schließen | Pfeil der Zeile (`ARROW` Bild 4 zu und 1 offen bei Leiste rechts, links umgekehrt), Doppelklick auf den eigenen Grunt, Rechtsklick auf den Reiter; geht mit dem Grunt zu. Ton `GAME/SOUNDZ/STATZTABTOGGLE` nur auf der Statz-Seite | `FUN_004ea220`, `FUN_004ea2a0`, `FUN_00507bd0`, `FUN_004ce690`, `FUN_004ceb10`, `FUN_00504f90` |
| Klick | Linksklick auf Side Tab oder Statz-Zeile wählt den Grunt und zentriert, Doppelklick dazu die Grunt-Kamera. In der Pause wird nur zentriert (eigene Wahl). Die Zeilen der Battlez-Seite zentrieren nur | `FUN_00505930` (ruft die Auswahl auf, `FUN_0046bea0`), `FUN_004cdb40`, `FUN_004ff980` |
| Grunt-Kamera | der Hauptschirm folgt dem Grunt, unten rechts im Spielfeld steht `GAME/IMAGEZ/CAMERASPRITE` (640x480: bei Leiste rechts um (440, 440), sonst um (600, 440)). Aus durch Zentrieren, Rechtsklick auf einen Side Tab, andere Auswahl, Tod; auch durch Scrollen (vermutet) | `FUN_004787a0`, `FUN_00478830`, `FUN_004d5f30`, `FUN_00478300`, `FUN_00478130` |
| Leiste verschieben | `[` `]` oder die Pfeile neben der Überschrift (Felder 12 x 12 ab (124, 173) und (138, 173) in der Leiste) | `FUN_004fff10`, `FUN_004fe590`, `FUN_004fe650`, Spielfeld `FUN_004d8c90` |
| Einklappen | `-` oder der Knopf darunter (ab (131, 187), Höhe am Bild abgelesen). Das Spielfeld geht über das ganze Bild, Karte und Side Tabz sind weg, `GAME/IMAGEZ/STATUSBARSPRITE` steht um (571, 432). Zurück mit `+` oder Doppelklick darauf, auf die vorige Seite | `FUN_004fe730`, `FUN_00504f00`, `FUN_004ce690`, `FUN_004fe7a0` |

Abweichungen und Offenes:

- Die Seite der Leiste gilt über Level hinweg, aber nicht über Programmstarts (das Original schreibt "StatusBar Position" in die Registry).
- Das eingeklappte Bild lässt sich im Original ziehen (`FUN_004cdb40`), hier nicht.
- Die Pfeile der Statz-Seite wechseln ohne Zwischenbilder (das Original spielt `ARROW` 4 bis 1 durch).
- Ein Side Tab kann im Code auch das Werkzeug- oder Spielzeugsymbol statt des Kopfs zeigen (`FUN_004e9980`, Zustände 2 und 3). Wann, ist nicht gefunden, deshalb nicht gebaut.
- Offene Side Tabz stehen nicht im Spielstand.
- Doppelklickzeit 500 ms (Vorgabe von Windows) und die Mitte als Bezugspunkt von `STATUSBARSPRITE` sind vermutet. Am laufenden Original ist nichts davon beobachtet.

Prüfung: `tests/test_status_bar.cpp` (`ui_side_tabs`, `ui_grunt_cam`, `ui_status_bar_move`, `ui_status_bar_minimize`).

Prüfung: `tests/test_side_bar.cpp` (`ui_side_bar_game_tab`: Reiter, Pause an und aus, Spielzeit, Ziehen über der Leiste, Quit; `ui_side_bar_machine_icons`: Chip der Schaufel nach dem Megaphon; `ui_side_bar_chip_drag`: fallender Chip noch nicht greifbar, Greifen und Ablegen; `ui_tool_cursor`: Zeigerwahl und Zeichnen über der Leiste; `ui_help_book`: Stringtabelle, Hilfetext nach 1160 ms, Spiel steht, Klick schließt; `ui_minimap`: keine Karte auf Game, Lage, Farben, Rahmen, Klick setzt den Ausschnitt). `tests/test_minimap_colors.cpp`: Interpreter an eigenem Code (`x86_mini_own_code`), Suche und Rückfälle an einer erfundenen Exe (`exe_minimap_made_exe`), beides ohne Spieldaten; `ui_minimap_exe_colors` mit der echten Exe, Wert für Wert nur mit der lokalen Datei `.local/minimap-ref.txt` (an 1.01: 4000 Werte, keine Abweichung). Gegen eine Aufnahme des Originals stimmt die Karte von Level 1 bis auf die 16-Bit-Rundung (höchstens 6 Stufen je Anteil); Gebiet 2 bis 8 sind nicht mit Aufnahmen verglichen. Bilder: `<bilder>/re-gruntz/3263/`, Vergleich mit dem Original `<bilder>/re-gruntz/3465/`.

## Darstellung

- `Game::tick` mit der Bildzeit (höchstens 100 ms je Schritt), danach `take_tile_changes` an `LevelView::set_tile`, `take_object_changes` an `set_object_hidden` (WWD-Objekt) bzw. `add_item`/`remove_item` (freigelegte Gegenstände), Ereignis `Animation` an `add_effect`, dann `poses()` an `LevelView::draw` mit `Game::time_ms` als Levelzeit.
- Spielerfarbe: die Logik setzt sie selbst (Team 0 ohne KI `COLORS[0]` = ORANGE, Dizgruntled-Deutung, `docs/module-game.md`), die Integration reicht `GruntPose::color` nur durch.
- Aufheben: `grunt_animation_candidates` sucht für `Item` die ANI `GRUNTZ/ANIZ/PICKUPS/<tool>`. Den Gegenstand kennt nur das Ereignis `Pickup`/`Help` (`animation` = `GRUNTZ/ANIZ/PICKUPS/COIN` ...). `LevelPlay` setzt deshalb für die Dauer des Aufhebens `pose.tool` auf diesen Namen (COIN, GAUNTLETZ, HELPBOX, W ...), wie Dizgruntled `views/GruntView.ts` (Fall Pickup). Der Vertrag `grunt_pose.h` bleibt unverändert. Belegt im Test: Münze aufheben zeigt `PICKUPS/COIN.ANI` ohne Rückfall.
- Werkzeug: `UseItem` nimmt schon im anim-Paket `ITEM.ANI` vor `USE-ITEM.ANI`; belegt im Test für GAUNTLETZGRUNT und SHOVELGRUNT.

## Ton

- `AudioDevice` und `MusicPlayer` werden einmal angelegt (`DeviceSink`). Musik: XMI über MIDI (Level: `level_music_for_path`, Intro dann Thema; Abspann), WAV als Tonschleife (Titel, Menü, Booty aus `Frontend::music`). Frontend-Töne aus `take_sounds`.
- Spielereignisse: `Sound` an der Stelle, `Voice` höchstens eine je Grunt (neue ersetzt alte), eigene Grunts mindestens halb laut.
- Lautstärke und Balance nach Lage zur Kamera (eigene Festlegung, nicht am Original geprüft): im Bild voll, außerhalb bis zu einer halben Bildbreite Abstand linear leiser, Balance bis 0,7.
- ANI-Ereignistöne der Grunts: beim Wechsel auf ein Bild mit Ereignis einer der genannten Töne (`animation_event_sounds`, mehrere Namen: zufällig einer). Belegt im Log: `ENTRANCEZ/ONE.ANI` Bild 17 (Aufprall), `GAUNTLETZGRUNT/ITEM.ANI` Bild 1 (Schwung), `SHOVELGRUNT/ITEM.ANI` (Graben), `GOOBERGRUNT/ATTACK1.ANI` Bild 4, `EXITZ/ONE.ANI` Bild 22. Laufen hat in NORMALGRUNT kein Ereignis, Schritte sind also still.
- Derselbe Ton höchstens einmal je Schritt. Die Logik meldete Schwung (`USEGAUNTLETSWING`) und Graben (`SHOVELGRUNTUI1`) zusätzlich selbst, rund 150 ms vor dem ANI-Ereignis; diese beiden Aufrufe sind in `game.cpp` entfernt (siehe `docs/module-game.md`, Integration).
- Ambient (`GlobalAmbientSound`): Dauerschleifen ohne Rechteck laufen ab dem Levelstart, solche mit Rechteck nur, solange die Mitte des Spielfelds darin liegt (am laufenden Original gemessen, [original-vergleich.md](original-vergleich.md)); die übrigen nach Spiel- und Pausenzeit (Dizgruntled `SoundController.ts`, `SoundView.ts`). Lautstärke nach Lage der Mitte des Spielfelds im Rechteck des Objekts (Dizgruntled `SoundManager.flush`). `AREA6LOOP` bleibt stumm wie im Original.

## Testskript (-script)

Schreibweise in `engine/flow/script.h`. Zeiten zählen in Ablaufzeit: Summe der Schritte an die Session, je Bild höchstens 100 ms. Damit liegen Skriptzeiten fest zur Spielzeit, auch wenn das Laden dauert. Zielbefehle (`button`, `grunt`, `tile`, `rtile`) suchen ihr Ziel erst, wenn sie an der Reihe sind. Ein Klick braucht drei Bilder (hinfahren, drücken, loslassen). Mit Skript wird die echte Maus und Tastatur nicht gelesen. `,` trennt wie ein Leerzeichen, für Aufrufe ohne Anführungszeichen (XP-Testrechner startet über `cmd.exe`).

Beispiele (Entwicklungsrechner):

```
gruntz.exe -level 1 -script "t=7500:shot l1.bmp; +100:grunt 1; +300:rtile 19 15; +600:shot lauf.bmp; +2500:shot da.bmp; +100:quit"
gruntz.exe -script "t=1000:shot titel.bmp; t=1200:click 320 240; +500:button SINGLEPLAYER; +500:button QUESTZ; +300:button AREA1; +200:shot gebiet.bmp; +100:button STAGE1; +700:shot laden.bmp; +1300:shot warten.bmp; +100:click 320 240; +9000:shot level.bmp; +100:esc; +300:shot rueckfrage.bmp; +100:button YES; +800:shot menu.bmp; +100:quit"
```

Level 1 ganz per Skript (nach der Reihenfolge von `game_win_level1`): `integration-win-*.png`, geschafft nach 116 s Spielzeit, Bootybildschirm mit echten Werten (Zeit 0:01:56, Münzen 0 von 3, Geheimnisse 0 von 1, Tode 0), Klick zurück zur Levelwahl.

## Prüfung

`tests/test_integration.cpp`, 7 Fälle, 70 Prüfungen: Mausumrechnung und Klick/Rahmen/Rechtsklick, Skript lesen und abspielen (auch Fehler), Tonlage, Kachelwechsel, Effekt, Münze aufheben (Pose, Ansicht, Booty-Zähler), ganzer Ablauf Titel -> Menü -> Quick Start -> Level 1 -> Auswahl -> Laufen -> Esc (mit aufgezeichneten Tönen und Musik), Niederlage -> Dialog -> Replay Level, Quit, Tasten R, Q, S und F9, Statz in Battlez (`integration_lost_*`, `tests/test_lost.cpp`), Werkzeuge Gauntletz und Schaufel mit Effekt, Ton und Kachel.

## Offene Punkte

- Ton nur nach Lage zur Kamera, Werte eigene Festlegung. Hörprobe auf dem XP-Testrechner steht aus (dort lief der Ton, angehört wurde nichts).
- Open points about the mouse: see "Linksklick und Mauszeiger".
- Laden blockiert die Schleife, ist aber kurz: `LevelPlay` samt erstem Bild braucht für das langsamste der 54 Level (AREA8 LEVEL32) 23 ms unter Windows 11 (gemessen 06.12.2026, Karte 3268). Der Ladebalken füllt sich vorher zeitgesteuert über 1500 ms; geladen wird erst nach dem Klick, das Original lädt davor. Ein Lade-Thread lohnt sich daher nicht; unter Windows XP ist die Zeit nicht gemessen.

## Speed-Modus zum Prüfen (Karte 3447)

Entwicklerhilfen, im normalen Start alle aus. Der Launcher hat dafür die Gruppe "Developer" (Tempo, Startlevel, Autopilot), die Felder werden nicht gespeichert.

| Schalter | Wirkung |
|---|---|
| `-speed N` | N Logikschritte je gezeichnetem Bild. Skriptzeiten und `-shot-at` zählen in Logikschritten, das Bild an einem Tick ist bei jedem Tempo bytegleich |
| `-headless` | Hintergrundmodus, gezeichnet wird nur für Aufnahmen. Braucht `-script`, `-shot`, `-quit` oder `-solve` |
| `-solve` | Autopilot (`engine/flow/autopilot`): wartet 12 s auf die Gruntz, gibt dem ersten den Warpstein, setzt ihn ans Fort. Log "Autopilot: gewonnen", kopflos ohne weiteren Schalter Exitcode 0 oder 2 |
| `-script @datei` | Schritte aus einer Datei, Zeilen mit `#` sind Kommentare. Neue Befehle `teleport TX TY` und `give WERKZEUG`, dazu `key CODE` für Tasten im Level (`flow/script.h`) |
| `-record datei` | Befehlsstand des Levels (Format `flow/save_game.h`) beim Verlassen des Levels und beim Programmende schreiben |
| `-replay datei` | Level starten und den Befehlsstand sofort nachrechnen, danach weiterspielen |

Ohne Bildbremse laufen alle unbeaufsichtigten Läufe (`-headless`, `-shot`, `-script`): feste Schritte von 20 ms ohne Pause. Nur mit Netz (Partie oder Liste der offenen Spiele) hält `app/main.cpp` sie auf der Uhr, weil deren Fristen in Update-ms zählen.

Mit `-headless` oder `-speed` zählt `-quit` in Ablaufzeit statt in Uhrzeit. Sonst zählt es in Uhrzeit, und ein gezeichneter Lauf mit `-shot` oder `-script` kommt bis dahin weiter als die Uhr; Bilder und Skripte zählen in Schritten und bleiben gleich.

Grenzen:

- Dieser Prüf-Autopilot löst keine Rätsel. Er ist eine Ladeprüfung: Laden, Logik und Siegweg jedes Levels (Test `flow_load_all_levels`, alle 36 Level in wenigen Sekunden). Kein Level gilt dadurch als gelöst; welche mit Spielerbefehlen gewonnen werden, steht in [durchspielen.md](durchspielen.md).
- Die Aufnahme enthält nur Spielerbefehle (`GameCommand`). `teleport`, `give` und `-solve` stehen nicht darin.
- Ein laufender Grunt lässt sich nicht versetzen, `teleport` meldet das im Log.

## Zeitquelle und Sprünge (Karte 3470)

Eine Zeitquelle: `app/main.cpp` zählt mit `re::Timeline` (`re/timeline.h` aus anvil) ganze Millisekunden und gibt sie an `Session::update`. Spiel, Animationen und Menü rechnen nur damit. Eigene Positionen führen nur zwei Dinge:

- **Filmton:** Er läuft am Stück. Solange er läuft, richtet sich das Filmbild nach der hörbaren Stelle (`SoundSink::position_ms`), auch wenn die Schleife hing und Zeit verloren ging.
- **Umgebungsgeräusche:** Nach jedem Sprung (Laden, Kontrollpunkt) startet `LevelPlay::start_ambient` die Dauerschleifen neu und plant die übrigen ab der neuen Levelzeit. Vorher blieben die Schleifen nach dem Kontrollpunkt stumm.

Im Zeitraffer (`-speed` über 1) gibt es kein Tongerät, das Spiel ist stumm.

Pflichttests in `tests/test_sync.cpp`: Überspringen, Laden, Szenenwechsel, 50 und 60 Hz, Zeitraffer. Sie brauchen die Spieldaten (Filme und Level), laufen also nicht auf GitHub.

Offen: MIDI-Musik hat einen eigenen Takt (sie ist an kein Bild gekoppelt). Beim Pausieren laufen schon gestartete Geräusche zu Ende.
