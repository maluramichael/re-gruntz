# Durchspielen mit Spielerbefehlen (Karte 3544)

Ein Test spielt die Kampagne so, wie es ein Spieler könnte: Hauptmenü, Einzelspieler, Training 1 bis 4, Level 1 bis 32 über Bootybildschirm und Gebietsseiten, nach Level 32 der Abspann. Kopflos, ohne Ton, in festen Zeitschritten, mit den Original-Spieldaten. Der Weg je Level steht in [loesungsweg.md](loesungsweg.md).

Niemand schummelt: Der Läufer liest den Spielzustand und ändert ihn nur über Mausklicks in den Menüs, die Befehle eines Spielers im Level und die Knöpfe Save Game und Load Game. Der Test `playthrough_uses_only_player_commands` durchsucht `tests/test_playthrough.cpp` und `engine/flow/route.h` nach verbotenen Aufrufen (`place_grunt`, `give_tool`, `set_tile`, `teleport`, Wiederherstellen und andere) und läuft auch ohne Spieldaten.

Der ältere Test `flow_autopilot_campaign` zählt nicht: Er schenkt einem Grunt den Warpstein und setzt ihn ans Fort. Er ist eine Ladeprüfung.

## Aufruf

```
pwsh -File tools/build.ps1 -NoTest
$env:GRUNTZ_BACKGROUND='1'
.local/bin/gruntz_test.exe .local/game playthrough_campaign
```

| Variable | Wirkung |
|---|---|
| `GRUNTZ_PLAY_FROM`, `GRUNTZ_PLAY_TO` | Teilstrecke, Werte `T1` bis `T4` und `1` bis `32`. Ein Teillauf meldet keine Fortschrittszahl |
| `GRUNTZ_PLAY_ROUTES` | Routen aus einem anderen Ordner lesen |

## Ablauf

- Je Level eine Datei `routes/NN_name.route`, zur Laufzeit gelesen. Eine Änderung braucht keinen Neubau. Die Befehle stehen am Anfang von `engine/flow/route.h`, der Fahrer in `engine/flow/campaign_player.h`.
- Befehle gehen über dieselben Funktionen, die ein Klick im Spiel aufruft. Werkzeug und Spielzeug nur dort, wo der Mauszeiger es anbietet (`Game::can_act`). Chips der Grunt-Maschine erst, wenn sie auf ihrem Platz liegen.
- Hilfebücher halten das Spiel an, der Läufer klickt sie weg.
- Vor dem letzten Befehl eines Levels wird gespeichert und sofort geladen. Stimmen Levelzeit und Prüfsumme nicht, ist das Level durchgefallen. Ein Spielstand ist Level plus Befehlsliste, die gleiche Prüfsumme belegt also auch, dass nichts außer den Befehlen den Zustand geändert hat. Nach dem Sieg gibt es kein Level mehr zu speichern; den Fortschritt (freigeschaltete Level) schreibt das Spiel dann selbst.
- Hängt eine Route, gibt der Läufer Gruntz, Gegenstände, Grunt-Maschine, Brunnen und Fort aus.
- Fehlt eine Route oder scheitert sie, beginnt das nächste Level direkt (wie `-level`). Dort ist die Kette ab dem Hauptmenü unterbrochen, der Läufer sagt es je Level. Ein Level mit Route, das nicht gewonnen wird, lässt den Test fehlschlagen; ein Level ohne Route nicht.

## Zahl

`autopilot_levels` = Level, die in diesem Lauf mit Spielerbefehlen von ihrer Startlage bis zum Sieg gewonnen wurden, direkt gestartete eingeschlossen.

## Wegsucher

Die Routen bis Level 6 hat `tools/route/search.cpp` gefunden, die von Level 5 und 11 sind nach einer veröffentlichten Komplettlösung zu Ende gebaut, die von Level 7 bis 10, 12 bis 17 und 19 nach Komplettlösungen von Hand mit `-play` (in Level 8 ein Stück aus der Suche; Quelle in der ersten Zeile der Routendatei). Die Suche probiert die Befehle eines Spielers durch, auf Kopien des Spielstands, wie jemand, der speichert, probiert und neu lädt. Heraus kommt eine Befehlsliste ab dem Levelstart. Ob sie gilt, entscheidet allein der Läufer, der keine Kopien kennt. Der Wegsucher ist nicht Teil des normalen Builds:

```
cmake -S tools/route -B .local/build-route -A x64
cmake --build .local/build-route --config Release
.local/build-route/Release/route_search.exe .local/game 5 -out .local/routes/5.route -seconds 150
.local/build-route/Release/route_dump.exe .local/game 5 -text          # Karte, Schalter, Hilfetexte
.local/build-route/Release/route_search.exe .local/game 5 -explain routes/09_level05.route
.local/build-route/Release/route_search.exe .local/game 7 -play .local/work/7.txt -out .local/work/7.route
```

Mit `-play` schreibt man eine Route nach einer Komplettlösung von Hand: Zeile für Zeile fahren, dazwischen `show` (Gruntz, Gegenstände, Maschine), `map X0 Y0 X1 Y1` (Kacheln im jetzigen Zustand), `path G X Y` und `trace 1`. `cross G X Y` führt über taktgesteuerte Brücken, `reach G X Y` sucht Kachel für Kachel mit Warten einen Weg (Pyramiden im Takt, Pfeile, Löcher); beide stehen in der Ausgabedatei als gewöhnliche Befehle. Ein Lauf dauert unter einer Sekunde.

Das belegt "gewinnbar", nicht "so spielt man es": Die Wege enthalten Umwege und unnötige Befehle. Nach Änderungen an Regeln, KI oder Zeiten kann eine Route brechen, dann neu suchen.

## Befunde an der Engine

- Behoben (aus Level 8 der Komplettlösung): Verzögerung und Dauer eines Auslösers wirkten bei jedem Schalter. Im Original gelten sie nur für Zeit- und geheime Schalter; Tritt-, Halte-, Mehrfach-, Einmal-, orange und Kontrollpunktschalter schalten den Auslöser sofort und bleibend. Statisch in `Gruntz.exe` 1.01 gelesen: `FUN_0046c000` ruft für diese Schalterarten (Kachelattribute 51 bis 59 und 65) die Umschaltmethode direkt auf, nur für 61 (geheim) und 63 (Zeit) `FUN_005129b0`, das den Auslöser in die Zeitliste hängt (`FUN_00512aa0`). Betroffen sind Level 8 (Todesbrücken am blauen Schalter mit Dauer 2500), 12 und 19. Mit der alten Regel kam der zweite Grunt in Level 8 nicht über die Brücken. Test `feature_switch_ignores_duration`.
- Behoben (aus Level 8 der Komplettlösung): Starb ein Grunt auf einem Halteschalter, blieb der Schalter für immer gedrückt. Belege: Spielhilfe "Green Hold Switchez" (zurück, wenn der Grunt nicht mehr darauf steht); in den Leveln 4, 8, 9, 16, 18, 22, 23, 24, 28, 29 und 30 startet ein Gegner auf einem gedrückten Schalter; in Level 8 zeigt der Doppelpfeil (29,6) erst nach seinem Tod auf (34,6) nach Osten, sonst führt kein Weg zu den Pfützen. Test `feature_hold_switch_death`.
- Behoben: Jeder Schnappschuss (Kontrollpunkt) kopierte die Liste aller WAV-Pfade der Archive. Sie ist nach dem Laden unveränderlich und wird jetzt geteilt; Kopien sind rund dreimal schneller und viel kleiner.
- Offen, am Code gelesen und nicht im Spiel nachgestellt: Das Hilfebuch in Level 29 bei (77,64) sagt, ein Grunt auf einem Pfeil werde vom Schwammball trotzdem zurückgestoßen. `Game::Impl::slide` stößt nur Gruntz, die sich nicht bewegen (`!e.moving`), und wer auf einem Pfeil steht, wird gerade geschoben.

- Offen, Verdacht aus Level 13: Die Komplettlösung bekehrt mit dem Konvertierungs-Powerup drei Verfolger und danach noch den Toob-Wächter. Bei uns reicht das Leben nur für die drei. Der Takt von 500 ms stimmt mit ATTRIBUTEZ `ConversionTime` überein, die Höhe des Abzugs je Takt (bei uns 1 von 20) steht dort nicht und ist unbelegt. Für den Sieg wird der Wächter nicht gebraucht.
- Offen, Verdacht aus Level 10 und 14: Einzelne Kämpfe, die die Komplettlösung vorsieht, überlebt unser Grunt nicht (Boxhandschuh-Verteidiger, zwei Gunhats). Nachladezeiten, Reichweite und Flugdauer des Geschosses von Gunhat und Boxhandschuhen stimmen mit ATTRIBUTEZ überein; Schadenswerte stehen dort nicht und sind unbelegt. Die Routen gehen daran vorbei.
- Unbelegt, aus Level 13: Die Flugzeit der Wingz (20 Stufen zu 500 ms über Gefahren) steht nicht in ATTRIBUTEZ. Der Flug der Komplettlösung passt nur knapp hinein, über den Wegpunkt (14,38).

- Geklärt für Level 21 und 22: Die dort verlorenen Kämpfe lagen nicht an den Schadenswerten, sondern an der Reihenfolge der Befehle. Mit den unveränderten Werten gewinnt in Level 21 die Gruppe gegen beide Gauntletz-Verteidiger (Quietschtier auf den zweiten), in Level 22 überleben Keule und Strohhalm den Schwert-Objektwächter (Anlocken, dann zuschlagen, während er nachlädt). ATTRIBUTEZ hat für Werkzeugschaden keinen Schlüssel; die Werte in `engine/game/items.cpp` bleiben unbelegt, die Exe wurde dafür nicht gelesen. Level 18 (Schritt 8) wurde nicht neu geprüft.
- Offen, Verdacht aus Level 21, nicht am Original geprüft: Computer-Gruntz heben Gegenstände auf, über die sie laufen. Der Boxhandschuh-Gegner nahm das Megaphon (10,6) mit, danach kam nichts in die Grunt-Maschine; in einem Anlauf hob der Schwert-Objektwächter den Warpstein (13,22) auf, den er bewacht. Beides kann ein Level unlösbar machen.
- Offen, am Code gelesen, ohne beobachtete Wirkung: Beim Laden zählt jeder verdeckte Gegenstand mit gesetztem `points` zur Megaphon-Liste (`game.cpp`, Zweig `CoveredPowerup`), bei offen liegenden nur Megaphone.
- Offen, beim Fahren beobachtet: Der Laufbefehl führt eigene Gruntz auch über Todeskacheln und Löcher, wenn das der kürzeste Weg ist (`Game::Impl::passable` sperrt sie nur für Computer-Gruntz), etwa Level 18 bei (47,22) oder Level 19 bei (18,21). Ob das Original so läuft, ist nicht geprüft. Die Routen setzen deshalb Zwischenziele.
- Offen, einmal beobachtet und nicht untersucht: In Level 21 verschwand ein eigener Grunt auf (42,53), als ein zweiter über die Pfeile dorthin geschoben wurde.
- Geprüft: Die Unverwundbarkeit hält 20 s wie `InvulnerabilityTime` in ATTRIBUTEZ, `struck_for_damage` lässt den Schaden dabei aus.
- Behoben (Karte 3584): `Game::Impl::slide` stieß nur stehende Gruntz. Jetzt trifft ein Stoß auch mitten im Schritt, bei einem Grunt, den ein Pfeil gerade schiebt, vom Pfeil aus. Beleg: Hilfebuch Level 29 bei (77,64) und die Lage am Start (Pfeil nach unten bei (75,61), der Schuss soll den Grunt darüber hinweg stoßen). Dass auch ein gewöhnlicher Schritt gestoßen wird (von der Zielkachel aus), stützt sich nur auf Dizgruntled. Der Anfang von Level 29 selbst ist nicht nachgefahren. Test `tool_nerfgun_knocks_moving_grunt`.
- Offen, beobachtet und nicht am Original geprüft: Steht ein Grunt auf einem Zeitschalter, der wieder aufgesprungen ist, und bekommt er dann einen Laufbefehl, wird der Schalter im selben Augenblick erneut ausgelöst, ohne dass er ihn neu betritt.
- Wegsucher: `-play` kennt auf dem Agenten-Branch `worktree-agent-af545e3f4a968b8f1` (3742273) das Verb `try LO HI STEP ... endtry` (probiert Wartezeiten durch, nützlich für Kugeltakte); nicht übernommen.
- Fahrer: `walk` meldet auch Erfolg, wenn gegen Einbahn-Pfeile kein Weg besteht (der Grunt steht dann einfach); die Routen setzen Zwischenziele.

## Stand je Level

28 von 36 Leveln haben eine Route, die sie gewinnt (Einzelläufe am 09.12.2026: Level 18, 22 und 26 direkt gestartet; der letzte volle Testlauf am 07.12.2026 zählte 24). Davon 26 am Stück vom Hauptmenü an (voller Lauf am 10.12.2026, Training 1 bis Level 22), Level 26 direkt gestartet. Ein direkter Start ist eine Hilfe im Sinn von Handbuch 30, weil die Level davor fehlen.

Zu keinem offenen Level ist ein Fehler der Engine belegt. Die Level 24, 25 und 27 bis 32 haben noch keine Route. Die Gründe beschreiben, wo der Wegsucher oder die Fahrt nach Komplettlösung stehen blieb; ob dahinter ein Fehler steckt, ist damit nicht ausgeschlossen. Mehr je Level in [loesungsweg.md](loesungsweg.md).

| Level | Stand | Route |
|---|---|---|
| Training 1 | gewonnen | `01_training1.route` |
| Training 2 | gewonnen | `02_training2.route` |
| Training 3 | gewonnen | `03_training3.route` |
| Training 4 | gewonnen | `04_training4.route` |
| Level 1 | gewonnen | `05_level01.route` |
| Level 2 | gewonnen | `06_level02.route` |
| Level 3 | gewonnen | `07_level03.route` |
| Level 4 | gewonnen | `08_level04.route` |
| Level 5 | gewonnen | `09_level05.route` |
| Level 6 | gewonnen | `10_level06.route` |
| Level 7 | gewonnen | `11_level07.route` |
| Level 8 | gewonnen | `12_level08.route` |
| Level 9 | gewonnen | `13_level09.route` |
| Level 10 | gewonnen | `14_level10.route` |
| Level 11 | gewonnen | `15_level11.route` |
| Level 12 | gewonnen | `16_level12.route` |
| Level 13 | gewonnen | `17_level13.route` |
| Level 14 | gewonnen | `18_level14.route` |
| Level 15 | gewonnen | `19_level15.route` |
| Level 16 | gewonnen | `20_level16.route` |
| Level 17 | gewonnen | `21_level17.route` |
| Level 18 | gewonnen (Wingz fliegen einen Umweg über den Kartenrand, siehe [Level 17 bis 20](loesungsweg/level-17-20.md)) | `22_level18.route` |
| Level 19 | gewonnen, direkt gestartet | `23_level19.route` |
| Level 20 | gewonnen | `24_level20.route` |
| Level 21 | gewonnen | `25_level21.route` |
| Level 22 | gewonnen (der Digger fällt per Schwammpistole ins Loch) | `26_level22.route` |
| Level 23 | gewonnen | `27_level23.route` |
| Level 24 | offen: Teilroute bis Levelzeit 819850 ms, Stand in [Level 21 bis 24](loesungsweg/level-21-24.md) | |
| Level 25 | offen: Ein gebackener Grunt mit Dreirad (33,51). | |
| Level 26 | gewonnen (Gauntletz-Gegner 18 lebt, bricht die Pilze zum Fort auf) | `30_level26.route` |
| Level 27 | offen: Zeitpyramidenfeld mit beiden Gruntz geschafft und Rollkugel bis zum schwarzen Schalter (Anfang von Hand). Am Ende überlebt nur ein Grunt bis zum Kontrollpunkt (24,2)/(24,3), der Schwert und Quietschtier gleichzeitig verlangt. | |
| Level 28 | offen: Zwei Gruntz getrennt gestartet, einer mit Gauntletz. 70 Rollkugeln und Gefahren, Zauberstab. Der Wegsucher findet kein Timing. | |
| Level 29 | offen: Start mit Schwammpistole: laut Hilfebuch 77,64 stößt man damit eigene Gruntz weiter (schießen, dann den zweiten Grunt in die Bahn schicken). Dieses Zusammenspiel kennt der Wegsucher nicht. In der Engine nicht geprüft. | |
| Level 30 | offen: Drei Gruntz im Nordosten, einer mit Gauntletz und Lauflernhilfe. | |
| Level 31 | offen: Bis zu fünf Gruntz verteilt, Schwerkraftstiefel und Gauntletz. Karte 80 mal 80. | |
| Level 32 | offen: Start mit fünf Gruntz, nur wenige Zustände: Gefahren im Takt (89). | |

## Schaufenster (`-showcase`, Handbuch 31)

`gruntz.exe -showcase` spielt dieselben Routen sichtbar in einem Fenster, vom Vorspann über Training 1 bis Level 32 zum Abspann. Es ist der Fahrer aus `engine/flow/campaign_player.h`, kein zweiter Weg: Die Schleife blockiert, `app/showcase.cpp` hängt sich nach jedem Schritt der Session ein (zeichnen, Tempotasten, warten, Esc). Regeln ohne Fenster (Tempostufen, Pause, Einblendung) stehen in `engine/flow/showcase.h` und sind in `tests/test_showcase.cpp` geprüft, ebenso das Verhalten der Kachel.

| Schalter | Wirkung |
|---|---|
| `-showcase` | Lauf starten. gruntz.ini, options.ini, progress.ini und savegame.txt werden weder gelesen noch geschrieben, das interne Menü öffnet nie |
| `-showcase-window x,y,b,h` | Außenmaß in echten Pixeln (Rahmen eingerechnet), Fenster genau auf der Kachel, ohne Fokus (`WS_EX_NOACTIVATE`), nicht oben, nie Vollbild, Alt+Enter wirkungslos, Maus nie gefangen. Ohne Angabe: Startgröße bei (80,80) |
| `-showcase-speed n` | 1 bis 128 oder `max`. Im Fenster verdoppeln `+` und `-` (auch Ziffernblock) und halbieren in Stufen, darüber `max`. Bis 2x wird jeder Schritt gezeichnet, darüber nach einer Pause von mindestens 7 ms und der doppelten Zeichenzeit (ab dem Ende des Zeichnens) |
| `-showcase-sound` | Ton an, dann nur Originaltempo und keine Tempotasten |
| `-showcase-hold` | Fenster am Ende offen lassen; sonst steht "fertig, Hilfen: n" etwa 10 Sekunden |

- Ein Klick ins Fenster holt den Fokus (für Esc und die Tempotasten), von selbst nimmt es ihn nie. Esc und Schließen beenden.
- Logo und Vorspann laufen ohne Ton mindestens mit 16x.
- Einblendung oben rechts: Level, Zahl der Hilfen, Tempo. Mit `-shot datei.bmp -shot-at s` speichert der Lauf das Bild samt Einblendung einmal (Beleg für Berichte). Als Hilfe zählt ein direkt gestartetes Level (die Kette über die Menüs ist dann unterbrochen). Level ohne Route zeigt das Fenster 1,5 Sekunden als "noch keine Route, übersprungen", der Schlusstext nennt dann die Zahl der gewonnenen Level.
- Die Routen liest die Exe aus `routes/` neben sich (`tools/build.ps1` kopiert sie dorthin).
- Im Launcher steht alles auf dem Reiter Autopilot. Tests starten es nur außerhalb des Bildschirms (`-showcase-window -32000,-32000,660,520`), nie sichtbar.
