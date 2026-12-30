# Durchspielen mit Spielerbefehlen (Karte 3544)

Ein Test spielt die Kampagne so, wie es ein Spieler könnte: Hauptmenü, Einzelspieler, Training 1 bis 4, Level 1 bis 32 über Bootybildschirm und Gebietsseiten, nach Level 32 der Abspann. Kopflos, ohne Ton, in festen Zeitschritten, mit den Original-Spieldaten. Der Weg je Level steht in [loesungsweg.md](loesungsweg.md).

Niemand schummelt: Der Läufer liest den Spielzustand und ändert ihn nur über Mausklicks in den Menüs, die Befehle eines Spielers im Level und die Knöpfe Save Game und Load Game. Der Test `playthrough_uses_only_player_commands` durchsucht `tests/test_playthrough.cpp` und `engine/flow/route.h` nach verbotenen Aufrufen (`place_grunt`, `give_tool`, `set_tile`, `teleport`, Wiederherstellen und andere) und läuft auch ohne Spieldaten.

Der Routen-Autopilot ist `flow_autopilot_campaign`. Der Test `flow_load_all_levels` zählt nicht: Er schenkt einem Grunt den Warpstein und setzt ihn ans Fort. Er ist eine Ladeprüfung.

## Gezielt anspielen

`uv run --no-project python -I tools/try.py [name]` startet gruntz.exe direkt an einer Stelle (Level, Autopilot-Etappe), ohne Menü und Intro (auf dem Mac den Bau aus `tools/build-mac.sh` mit dessen Spieldaten-Ordner); die Stellen stehen in `tools/try.txt`, neues Merkmal gebaut heißt eine Zeile dazu. Mit `--shot` läuft es unsichtbar und legt ein Bild nach `.local/shots` (mit `--card <Nr>` zusätzlich unter `~/.claude/screenshots/re-gruntz/<Nr>/`), `alle` startet alle Stellen.

Hintergrund- und Testläufe liegen außerhalb aller Bildschirme. Ein Klick auf ihr Taskleistensymbol holt das Fenster auf den Hauptbildschirm (Test `display_background_reveal`), Schließen schickt es wieder weg und der Lauf geht weiter. Von selbst kommt es nie hervor.

## Aufruf

```
uv run --no-project python -I tools/build.py --no-test
$env:GRUNTZ_BACKGROUND='1'
.local/bin/gruntz_test.exe .local/game flow_autopilot_campaign
```

| Variable | Wirkung |
|---|---|
| `GRUNTZ_PLAY_FROM`, `GRUNTZ_PLAY_TO` | Teilstrecke, Werte `T1` bis `T4` und `1` bis `32`. Ein Teillauf meldet keine Fortschrittszahl |
| `GRUNTZ_PLAY_ROUTES` | Routen aus einem anderen Ordner lesen |
| `GRUNTZ_FINGERPRINTS` | `write` records the pinned states again, see [Pinned states](#pinned-states) |

## Ablauf

- Je Level eine Datei `routes/NN_name.route`, zur Laufzeit gelesen. Eine Änderung braucht keinen Neubau. Die Befehle stehen am Anfang von `engine/flow/route.h`, der Fahrer in `engine/flow/campaign_player.h`.
- Befehle gehen über dieselben Funktionen, die ein Klick im Spiel aufruft. Werkzeug und Spielzeug nur dort, wo der Mauszeiger es anbietet (`Game::can_act`). Chips der Grunt-Maschine erst, wenn sie auf ihrem Platz liegen.
- Hilfebücher halten das Spiel an, der Läufer klickt sie weg.
- Vor dem letzten Befehl eines Levels wird gespeichert und sofort geladen. Stimmen Levelzeit und Prüfsumme nicht, ist das Level durchgefallen. Ein Spielstand ist Level plus Befehlsliste, die gleiche Prüfsumme belegt also auch, dass nichts außer den Befehlen den Zustand geändert hat. Nach dem Sieg gibt es kein Level mehr zu speichern; den Fortschritt (freigeschaltete Level) schreibt das Spiel dann selbst.
- Hängt eine Route, gibt der Läufer Gruntz, Gegenstände, Grunt-Maschine, Brunnen und Fort aus.
- Fehlt eine Route oder scheitert sie, beginnt das nächste Level direkt (wie `-level`). Dort ist die Kette ab dem Hauptmenü unterbrochen, der Läufer sagt es je Level. Ein Level mit Route, das nicht gewonnen wird, lässt den Test fehlschlagen; ein Level ohne Route nicht.

## Pinned states

`flow_autopilot_campaign` reads the checksum of the rules (`Game::checksum`) and the level time before the last order of each route and compares them with `tests/data/campaign_fingerprints.txt`. A line is `<route file> <checksum> <time_ms> <system>`, `system` is `windows` or `posix` (macOS and Linux). A level that differs fails the test, so a change that shifts the order of random draws no longer passes just because the level is still won. A system without any line reports `not recorded` and does not fail. A partial run compares the levels it plays.

After an intended change of rules (or of a route) record the list again with `GRUNTZ_FINGERPRINTS=write` and a run of the case, on each system that has lines. A write keeps the lines of the other system and of levels the run did not play. The same commit raises `kProtocolVersion` in `engine/net/protocol.h`, because old and new programs would go out of sync in a network game. A changed route alone needs no new protocol version.

Windows (MSVC, x86) and Linux (clang, x86-64) give the same state in all 36 levels (2026-12-30), so no level is known to differ between systems. macOS (arm64) was not run; it compares the `posix` lines recorded on Linux.

The case `rules_battlez_fingerprint` (`tests/test_battlez.cpp`) pins a Battlez match against three computer players the same way, with constants in the test. Windows and Linux give the same values; macOS was not run and reports `not recorded`.

## Zahl

`autopilot_levels` = Level, die in diesem Lauf mit Spielerbefehlen von ihrer Startlage bis zum Sieg gewonnen wurden, direkt gestartete eingeschlossen.

## Wegsucher

Die Routen bis Level 6 hat `tools/route/search.cpp` gefunden, die von Level 5 und 11 sind nach einer veröffentlichten Komplettlösung zu Ende gebaut, die von Level 7 bis 10, 12 bis 17 und 19 nach Komplettlösungen von Hand mit `-play` (in Level 8 ein Stück aus der Suche; Quelle in der ersten Zeile der Routendatei). Die Suche probiert die Befehle eines Spielers durch, auf Kopien des Spielstands, wie jemand, der speichert, probiert und neu lädt. Heraus kommt eine Befehlsliste ab dem Levelstart. Ob sie gilt, entscheidet allein der Läufer, der keine Kopien kennt. Der Wegsucher ist nicht Teil des normalen Builds:

```
cmake -S tools/route -B .local/build-route -A x64
cmake --build .local/build-route --config Release
.local/build-route/Release/route_search.exe .local/game 5 -out .local/routes/5.route -seconds 150
.local/build-route/Release/route_dump.exe .local/game 5 -text          # Karte, Schalter und was jeder schaltet, Hilfetexte
.local/build-route/Release/route_search.exe .local/game 5 -explain routes/09_level05.route
.local/build-route/Release/route_search.exe .local/game 7 -play .local/work/7.txt -out .local/work/7.route
```

Mit `-play` schreibt man eine Route nach einer Komplettlösung von Hand: Zeile für Zeile fahren, dazwischen `show` (Gruntz, Gegenstände, Maschine), `map X0 Y0 X1 Y1` (Kacheln im jetzigen Zustand), `path G X Y` und `trace 1`. `cross G X Y` führt über taktgesteuerte Brücken (mit Rast auf festen Kacheln, Wartezeiten in 500-ms-Schritten, feiner mit `crossstep MS`), `reach G X Y` sucht Kachel für Kachel mit Warten einen Weg (Pyramiden im Takt, Pfeile, Löcher); beide stehen in der Ausgabedatei als gewöhnliche Befehle. Ein Lauf dauert unter einer Sekunde.

`cross` and `reach` share one search over place and time (`timed_search`). Besides steps and short waits it knows `until walkable X Y` for every clocked neighbour that is closed, so it can rest on a firm tile for a whole wave (up to 25 s). `cross` only uses firm and clocked tiles and is the faster one for bridges, `reach` also takes arrows and traps. An arrival counts when the grunt survives another second on the goal, so the goal may be a trap on a clock; if there is no such arrival within 6 s of the first one, the first one is taken. The automatic search (without `-play`, `-serve`) keeps the older, cheaper `cross`: a fixed shortest path with waits up to 8 s per tile. Checks: configure with `-DGRUNTZ_GAME_DIR=<game data>`, then `ctest --test-dir .local/build-route`. On macOS the tool builds without `-A`.

Das belegt "gewinnbar", nicht "so spielt man es": Die Wege enthalten Umwege und unnötige Befehle. Nach Änderungen an Regeln, KI oder Zeiten kann eine Route brechen, dann neu suchen.

Bricht eine Route nach einer Regeländerung, schreibt `-repair` sie um: Schnappschuss vor jeder Zeile, dann kurz vor der Bruchstelle (oder vor dem Tod des genannten Grunts) Wartezeiten, Zusatzangriffe, Ausweichschritte, andere Grunt-Nummern und höchstens drei Streichungen probieren und das Weiteste weiterverfolgen. Aufruf: `route_search .local/game 6 -repair routes/10_level06.route -out neu.route [-seconds 300] [-window 40]`. Ein Zwischenstand liegt in `neu.route.part`. Bauen: `cmake -S tools/route -B .local/build-route -A Win32`, dann `cmake --build .local/build-route --config Release`. Mit `-health n` zählt bei der Auswahl jeder Lebenspunkt der eigenen Gruntz zusätzlich n (zum Vergleich: eine Zeile zählt 10000).

`-serve` hält Level und Schnappschüsse im Speicher und beantwortet Aufträge auf der Standardeingabe: `L n` mit n Zeilen setzt die Grundroute, `J a b n` mit n Zeilen fährt sie mit den Zeilen [a, b) durch die neuen ersetzt und meldet, wie weit sie kommt. So probiert ein Skript Tausende Änderungen ohne Neustart. In `reach` und `-play` darf hinter dem Ziel stehen, was danach noch gelingen muss: `reach 15 38 22 ;fire 15 39 21;wait 3900` zählt eine Ankunft nur, wenn auch das Graben überlebt wird.

Pfeilfelder neben einer Kugelbahn taugen als Unterstand: Ein `walk` auf den Pfeil läuft, während der Pfeil den Grunt zurückschiebt, und die Kugel trifft ihn dort nicht.

## Befunde an der Engine

- Behoben (aus Level 8 der Komplettlösung): Verzögerung und Dauer eines Auslösers wirkten bei jedem Schalter. Im Original gelten sie nur für Zeit- und geheime Schalter; Tritt-, Halte-, Mehrfach-, Einmal-, orange und Kontrollpunktschalter schalten den Auslöser sofort und bleibend. Statisch in `Gruntz.exe` 1.01 gelesen: `FUN_0046c000` ruft für diese Schalterarten (Kachelattribute 51 bis 59 und 65) die Umschaltmethode direkt auf, nur für 61 (geheim) und 63 (Zeit) `FUN_005129b0`, das den Auslöser in die Zeitliste hängt (`FUN_00512aa0`). Betroffen sind Level 8 (Todesbrücken am blauen Schalter mit Dauer 2500), 12 und 19. Mit der alten Regel kam der zweite Grunt in Level 8 nicht über die Brücken. Test `feature_switch_ignores_duration`.
- Behoben (aus Level 8 der Komplettlösung): Starb ein Grunt auf einem Halteschalter, blieb der Schalter für immer gedrückt. Belege: Spielhilfe "Green Hold Switchez" (zurück, wenn der Grunt nicht mehr darauf steht); in den Leveln 4, 8, 9, 16, 18, 22, 23, 24, 28, 29 und 30 startet ein Gegner auf einem gedrückten Schalter; in Level 8 zeigt der Doppelpfeil (29,6) erst nach seinem Tod auf (34,6) nach Osten, sonst führt kein Weg zu den Pfützen. Test `feature_hold_switch_death`.
- Behoben: Jeder Schnappschuss (Kontrollpunkt) kopierte die Liste aller WAV-Pfade der Archive. Sie ist nach dem Laden unveränderlich und wird jetzt geteilt; Kopien sind rund dreimal schneller und viel kleiner.
- Offen, am Code gelesen und nicht im Spiel nachgestellt: Das Hilfebuch in Level 29 bei (77,64) sagt, ein Grunt auf einem Pfeil werde vom Schwammball trotzdem zurückgestoßen. `Game::Impl::slide` stößt nur Gruntz, die sich nicht bewegen (`!e.moving`), und wer auf einem Pfeil steht, wird gerade geschoben.

- Offen, Verdacht aus Level 13: Die Komplettlösung bekehrt mit dem Konvertierungs-Powerup drei Verfolger und danach noch den Toob-Wächter. Bei uns reicht das Leben nur für die drei. Der Takt von 500 ms stimmt mit ATTRIBUTEZ `ConversionTime` überein, die Höhe des Abzugs je Takt (bei uns 1 von 20) steht dort nicht und ist unbelegt. Für den Sieg wird der Wächter nicht gebraucht.
- Offen, Verdacht aus Level 10 und 14: Einzelne Kämpfe, die die Komplettlösung vorsieht, überlebt unser Grunt nicht (Boxhandschuh-Verteidiger, zwei Gunhats). Nachladezeiten, Reichweite und Flugdauer des Geschosses von Gunhat und Boxhandschuhen stimmen mit ATTRIBUTEZ überein; Schadenswerte stehen dort nicht und sind unbelegt. Die Routen gehen daran vorbei.
- Unbelegt, aus Level 13: Die Flugzeit der Wingz (20 Stufen zu 500 ms über Gefahren) steht nicht in ATTRIBUTEZ. Der Flug der Komplettlösung passt nur knapp hinein, über den Wegpunkt (14,38).

- Geklärt für Level 21 und 22: Die dort verlorenen Kämpfe lagen nicht an den Schadenswerten, sondern an der Reihenfolge der Befehle. Mit den unveränderten Werten gewinnt in Level 21 die Gruppe gegen beide Gauntletz-Verteidiger (Quietschtier auf den zweiten), in Level 22 überleben Keule und Strohhalm den Schwert-Objektwächter (Anlocken, dann zuschlagen, während er nachlädt). ATTRIBUTEZ hat für Werkzeugschaden keinen Schlüssel; die Werte in `engine/game/items.cpp` bleiben unbelegt, die Exe wurde dafür nicht gelesen. Level 18 (Schritt 8) wurde nicht neu geprüft.
- Behoben (#3904, Level 29): Der Bomber bemerkt einen Gegner im Kreis `dx² + dy² < (Alarmweite + 1 + ToolAA)²`, nicht im Quadrat bis Alarmweite + 2. Belegt (statisch in Gruntz.exe): `FUN_004679d0` prüft streng kleiner; Alarmweite + 1 legt `FUN_0044d6d0` bei Grunt `+0x2DC` ab, `ToolAA` kommt aus ATTRIBUTEZ (Nahkampf 1, Fernwaffe = Reichweite); der Bomber (`FUN_004ec7a0`) misst von seiner eigenen Kachel. Vermutet: wie der Bomber sein Ziel auswählt (nächster Gegner, `FUN_00477cc0` nicht gelesen). Dieselbe Prüfung nutzen DumbChaser, Brick und Gauntletz. Ebenso HitAndRun, seit seine Flucht der Exe entspricht (#3975). SmartChaser, Defender, PostGuard, ObjectGuard und Goober nutzen andere Routinen. Tests `ai_bomber`, `ai_dumbchaser`, `ai_gauntletz`.
- Behoben (#3907): Rollkugeln treffen je Achse bis 14 Pixel statt im Kreis (`FUN_00475b30`).
- Behoben (#3916, #3840): Die Regenwolke trifft im Kasten (42 Pixel je Achse) statt im Kreis mit Radius 32 (`FUN_004b43e0`; die Bildgröße als Maß ist gedeutet und in Level 25 am Original bestätigt).
- Fixed (card 5740): the kitchen slime hits 14 pixels per axis instead of a circle of 10 (`KitchenSlime::Update` 0x004b2c90; none of the 73 slimes in levels 21 to 24 has a hit area of its own). Four routes grazed it and lost: 21 to 24 are repaired with `-repair`, the last corridor of 22 with `reach`.
- Behoben (#3912, #3976): Ein eigener Grunt läuft einem Gegner nach dem ersten Angriff nicht mehr nach, der Bumerang-Werfer fängt damit auch. `Gruntz.exe` verfolgt nur bis zur ersten Reichweite (`FUN_0044b290` setzt den Befehl, `FUN_0045f1e0` sucht den Weg neu, `FUN_0046d9b0` löscht ihn).
- Behoben (#3974): Ein Pfeil schiebt nicht mehr zerquetschend auf einen Grunt, der selbst auf einem Pfeil oder einer Kreuzung steht (`FUN_0044c040`).
- Behoben (#3554): Ein im Level gesetzter Warpstein-Träger lief mit 600 statt 800 ms je Kachel (aufgehoben stimmte der Takt).
- Neu (#3553): Easy Mode des Originals (Schalter im internen Menü und im Launcher, ab Werk aus). Die Wirkungen stehen in `module-game.md`. Der Autopilot spielt ohne.
- Behoben (#3899): Stacheln kosten einen unverwundbaren Grunt nichts mehr. Schaden und Takt stimmen mit `Gruntz.exe` (`FUN_0045D0E0`: 10 von 100 je Sekunde, bei uns 2 von 20, der erste beim Betreten), der Tod am Warteplatz in Level 28 ist also Original.
- Behoben (#3848): Nach dem Spielen mit einem Spielzeug sind die Wingz wieder voll, wie in `Gruntz.exe` (`FUN_0044DC20` legt das gemerkte Werkzeug neu an und setzt `+0x3F8` auf 100; die Tipz nennen das einen Fehler des Originals). Zap Cola erneuert die Flugzeit in der Exe nicht.
- Geprüft, kein Fehler (#3909): Auch `Gruntz.exe` springt mit Springz auf Todeskacheln. Die Wegsuche (`FUN_0049ECC0`) kennt nur acht Nachbarn, gesprungen wird im Schritt (`FUN_0044C040`); die Landung prüft nur die Maske des Grunts, Todeskacheln (Attribut 4, Flag `0x2`) sind darin nicht gesperrt.
- Behoben (#3900): Die Flucht des HitAndRun meidet Pfeilkacheln. `Gruntz.exe` plant Gegnerwege mit der Maske `0x1C000D83` (Pfeil `0x80` gesperrt), Menschen mit `0x4000901`.
- Behoben (#3975, entschieden: wie im Original): HitAndRun flieht wie in `Gruntz.exe` (`FUN_004EDB20`, Zustand 5): solange die Ausdauer lädt, ein zufälliges Ziel -2..+1 um sich selbst, verworfen im 5x5-Feld um den Gegner. Steht der Gegner westlich oder nördlich daneben, bleibt er stehen. Test `ai_hitandrun`.
- Geprüft, kein Fehler (#3604): Der Kampfschaden steht in `Gruntz.exe` als Tabelle 23×23 bei `0x5E9788` (Werkzeug des Getroffenen mal Werkzeug des Angreifers, `FUN_00459670`, Leben 0 bis 100). Alle Werte samt Halbierung durch Shield (Nahkampf) und Gunhat (Fernwaffen) stimmen mit dem Nachbau überein (dort 0 bis 20), Boxhandschuh 5, Gunhat 50. Die Flugzeit ist Restenergie mal 100 ms (`FUN_00468750`), volle Flügel 10 s. Der Abzug der Bekehrung (5 je `ConversionTime` 500 ms) war schon belegt.
- Geprüft, kein Fehler (#3686, Zap Cola): `Gruntz.exe` spielt beim Aufheben nur Animation und Stimme (`FUN_00465d50`), danach addiert `FUN_0044dc20` die Werte `Powerupz/Health1..3` (25, 50, 100 von 100), auch bei vollem Leben ist die Dose weg. So macht es der Nachbau.
- Behoben (#3906): Wingz überfliegen auch den Wasserrand. Belegt in `Gruntz.exe` (statisch): `FUN_00477660` gibt Kacheln mit WWD-Attribut 36 (alle WATER-Randformen) das Merkmal 0x800, die Flugmaske 0xD02 der Wingz (`FUN_0044dc20`) enthält es. Vermutet: wer dort ohne Restflugzeit landet, explodiert wie auf jeder gesperrten Kachel. Test `hilfe_wingz_wasserrand`.
- Behoben (#3901): Computer-Gruntz heben in Questz nur noch Spielzeugkisten auf. Gelesen in `Gruntz.exe` (`FUN_004996E0` bricht für fremde Teams ab, `FUN_004985D0` lässt dort nur Art 0x55 zu, die Spielzeugkiste), nicht auf XP gemessen. Vorher nahm in Level 21 der Boxhandschuh-Gegner das Megaphon (10,6) mit. Die Routen 6, 13, 23, 24 und 26 sind danach angepasst. Battlez ist unverändert und nicht untersucht.
- Behoben (#3648): In die Megaphon-Liste kommt unter Kachel oder Fels nur, was selbst ein Megaphon ist (`Gruntz.exe` `FUN_004D5400`), wie schon bei offen liegenden. In Level 1 bis 32 ändert das nichts: keines der 624 verdeckten Objekte trägt `points`.
- Offen, beim Fahren beobachtet: Der Laufbefehl führt eigene Gruntz auch über Todeskacheln und Löcher, wenn das der kürzeste Weg ist (`Game::Impl::passable` sperrt sie nur für Computer-Gruntz), etwa Level 18 bei (47,22) oder Level 19 bei (18,21). Ob das Original so läuft, ist nicht geprüft. Die Routen setzen deshalb Zwischenziele.
- Offen, einmal beobachtet und nicht untersucht: In Level 21 verschwand ein eigener Grunt auf (42,53), als ein zweiter über die Pfeile dorthin geschoben wurde.
- Geprüft: Die Unverwundbarkeit hält 20 s wie `InvulnerabilityTime` in ATTRIBUTEZ, `struck_for_damage` lässt den Schaden dabei aus.
- Behoben (Karte 3584): `Game::Impl::slide` stieß nur stehende Gruntz. Jetzt trifft ein Stoß jeden Grunt auch mitten im Schritt, ausgehend von der Zielkachel des Schritts. Beleg: statisch in Gruntz.exe (`FUN_00459670`: der Zweig ab `0x45A0F1` prüft nur Werkzeug 8 und den Rutschzustand, `+17C/+180` ist beim Schrittbeginn schon die Zielkachel). Passt zum Hilfebuch Level 29 bei (77,64): wer auf den Pfeil bei (75,61) zugeht, wird darüber hinweg gestoßen. Nicht belegt ist, ob ein Schuss auf die verlassene Kachel einen Grunt noch trifft und ob der Grunt danach zum alten Ziel weiterläuft (die Exe leert die Wegliste, behält aber das Ziel; im Nachbau läuft er weiter). Test `tool_nerfgun_knocks_moving_grunt`.
- Offen, beobachtet und nicht am Original geprüft: Steht ein Grunt auf einem Zeitschalter, der wieder aufgesprungen ist, und bekommt er dann einen Laufbefehl, wird der Schalter im selben Augenblick erneut ausgelöst, ohne dass er ihn neu betritt.
- Wegsucher: `-play` kennt auf dem Agenten-Branch `worktree-agent-af545e3f4a968b8f1` (3742273) das Verb `try LO HI STEP ... endtry` (probiert Wartezeiten durch, nützlich für Kugeltakte); nicht übernommen.
- Fahrer: `walk` meldet auch Erfolg, wenn gegen Einbahn-Pfeile kein Weg besteht (der Grunt steht dann einfach); die Routen setzen Zwischenziele.

## Stand je Level

36 von 36 Leveln haben eine Route, die sie gewinnt, und der Autopilot spielt alle in einem Lauf vom Hauptmenü bis zum Ende der Kampagne (14.12.2026, `flow_autopilot_campaign`). Keine Abkürzung, nur Befehle, die ein Spieler geben kann. Am 14.12.2026 wurden die Routen an die Treffer- und Gegnerregeln aus `Gruntz.exe` angepasst (#3840, #3904, #3975, #3976): eigene Gruntz setzen nach dem ersten Schlag nicht mehr nach, deshalb klickt der Befehl `storm` in Schlachten immer wieder nach, wie es ein Spieler täte.

Die Routen klicken genauer und öfter als ein Mensch (Nachklicken im Abstand von 400 ms, Wartezeiten auf 100 ms) und nutzen an einzelnen Stellen Verhalten, das gegen das Original nicht belegt ist (siehe [loesungsweg.md](loesungsweg.md)). Das ist ein Nachweis, dass jedes Level im Nachbau gewinnbar ist, nicht dass ein Mensch es genau so spielen würde.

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
| Level 19 | gewonnen | `23_level19.route` |
| Level 20 | gewonnen | `24_level20.route` |
| Level 21 | gewonnen | `25_level21.route` |
| Level 22 | gewonnen (der Digger fällt per Schwammpistole ins Loch) | `26_level22.route` |
| Level 23 | gewonnen | `27_level23.route` |
| Level 24 | gewonnen | `28_level24.route` |
| Level 25 | gewonnen, auch direkt gestartet geprüft (Gravity Bootz auf der Bröckelkachel (2,32), #3897) | `29_level25.route` |
| Level 26 | gewonnen (Gauntletz-Gegner 18 lebt, bricht die Pilze zum Fort auf) | `30_level26.route` |
| Level 27 | gewonnen | `31_level27.route` |
| Level 28 | gewonnen, auch direkt gestartet geprüft (der Warpstein liegt auf der einzigen Brücke zum König: aufheben und weitergehen) | `32_level28.route` |
| Level 29 | gewonnen (Levelzeit 32 min, [Level 29 bis 32](loesungsweg/level-29-32.md)) | `33_level29.route` |
| Level 30 | gewonnen (Levelzeit 26 min, [Level 29 bis 32](loesungsweg/level-29-32.md)) | `34_level30.route` |
| Level 31 | gewonnen, auch direkt gestartet geprüft (Levelzeit 33 min, [Level 29 bis 32](loesungsweg/level-29-32.md)) | `35_level31.route` |
| Level 32 | gewonnen, auch direkt gestartet geprüft (Levelzeit 56 min) | `36_level32.route` |

## Schaufenster (`-showcase`, Handbuch 31)

`gruntz.exe -showcase` spielt dieselben Routen sichtbar in einem Fenster, vom Vorspann über Training 1 bis Level 32 zum Abspann. Es ist der Fahrer aus `engine/flow/campaign_player.h`, kein zweiter Weg: Die Schleife blockiert, `app/showcase.cpp` hängt sich nach jedem Schritt der Session ein (zeichnen, Tempotasten, warten, Esc). Regeln ohne Fenster (Tempostufen, Pause, Einblendung) stehen in `engine/flow/showcase.h` und sind in `tests/test_showcase.cpp` geprüft, ebenso das Verhalten der Kachel.

| Schalter | Wirkung |
|---|---|
| `-showcase` | Lauf starten. gruntz.ini, options.ini, progress.ini und savegame.txt werden weder gelesen noch geschrieben, das interne Menü öffnet nie |
| `-showcase-window x,y,b,h` | Außenmaß in echten Pixeln (Rahmen eingerechnet), Fenster genau auf der Kachel, ohne Fokus (`WS_EX_NOACTIVATE`), nicht oben, nie Vollbild, Alt+Enter wirkungslos, Maus nie gefangen. Ohne Angabe: Startgröße bei (80,80) |
| `-showcase-speed n` | Ein Tempo für Fenster und Video. Fenster: 1 bis 128 oder `max`; Video: Spielzeit je Videozeit ab 1, auch 6,5. Im Fenster verdoppeln `+` und `-` (auch Ziffernblock) und halbieren in Stufen, darüber `max`. Bis 2x wird jeder Schritt gezeichnet, darüber nach einer Pause von mindestens 7 ms und der doppelten Zeichenzeit (ab dem Ende des Zeichnens) |
| `-showcase-sound` | Ton an, dann nur Originaltempo und keine Tempotasten |
| `-showcase-nomusic` | Ohne Musik in Menüs, Leveln, Abspann und Filmen, im Fenster und im Video; Geräusche und Stimmen bleiben. Filme laufen stumm, weil Musik und Sprache dort eine Tonspur sind (`engine/flow/no_music_sink.h`). Videos für YouTube entstehen immer damit |
| `-autopilot-from X`, `-autopilot-to Y` | Nur die Teilstrecke X bis Y spielen (`T1` bis `T4`, `1` bis `32`, leer: Anfang bzw. Ende), im Fenster und im Video. Ab einem Level hinter dem Anfang entfällt der Vorspann; bietet das Spiel das erste Level nicht über die Menüs an, beginnt es direkt und zählt als Hilfe. Ein unbekannter Name oder von hinter bis vor bricht mit Meldung ab |
| `-showcase-hold` | Fenster am Ende offen lassen; sonst steht "done, helps: n" etwa 10 Sekunden |
| `-showcase-record datei.mp4` | derselbe Lauf ohne Fenster als Video in 1920x1080 (ffmpeg im PATH, geschrieben von `re::VideoRecorder` aus anvil: BT.709, AAC 192k; der Ton wird nicht in der Lautheit nachgeregelt), Ansicht wie ein Fenster dieser Größe, oben rechts zusätzlich der Schritt der Route. Der Ton kommt aus einem eigenen Mischer, die Level-Musik (XMI) aus einem eigenen kleinen Synthesizer mit den Klängen der `gm.dls` von Windows (`engine/audio/dls.h`). Logo und Vorspann nur mit `-intro` |

- Ein Klick ins Fenster holt den Fokus (für Esc und die Tempotasten), von selbst nimmt es ihn nie. Esc und Schließen beenden.
- Logo und Vorspann laufen ohne Ton mindestens mit 16x.
- Einblendung oben rechts: Level, Zahl der Hilfen, Tempo. Mit `-shot datei.bmp -shot-at s` speichert der Lauf das Bild samt Einblendung einmal (Beleg für Berichte). Als Hilfe zählt ein direkt gestartetes Level (die Kette über die Menüs ist dann unterbrochen). Level ohne Route zeigt das Fenster 1,5 Sekunden als "no route yet, skipped" (die Einblendungen sind englisch wie das Spiel), der Schlusstext nennt dann die Zahl der gewonnenen Level.
- Die Routen liest die Exe aus `routes/` neben sich (`tools/build.py` kopiert sie dorthin).
- Der Launcher hat dafür keine Felder, die Schalter gibt man an der Kommandozeile an ([launcher.md](launcher.md)). Tests starten es nur außerhalb des Bildschirms (`-showcase-window -32000,-32000,660,520`), nie sichtbar.
