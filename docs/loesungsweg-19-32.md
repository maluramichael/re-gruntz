# Lösungswege Level 19 bis 32 (Karte 3544)

Ergänzung zu [loesungsweg.md](loesungsweg.md) und [durchspielen.md](durchspielen.md), getrennt gehalten, damit beim Zusammenführen nichts kollidiert. Koordinaten sind Kacheln (Spalte, Zeile).

## Stand

| Level | Stand | Route |
|---|---|---|
| 19 | gewonnen (direkt gestartet) | `23_level19.route` |
| 20 | gewonnen | `24_level20.route` |
| 21 | gewonnen, siehe [loesungsweg.md](loesungsweg.md) | `25_level21.route` |
| 22 | gewonnen | `26_level22.route` |
| 23 | gewonnen (Komplettlösung https://gooroosgruntz.info/6Ho3.html) | `27_level23.route` |
| 24 | offen: Teilroute 660 Zeilen bis Levelzeit 819850 ms (`.local/work3544/l24/28_level24_teilroute.route`), siehe unten | |
| 25 | offen | |
| 26 | gewonnen | `30_level26.route` |
| 27 bis 32 | offen | |

## Level 20

Gefahren, nach der Komplettlösung https://gooroosgruntz.info/5HR4.html. Münzen und Geheimnisse ausgelassen.

1. Gelber Halteschalter (11,9) gibt die 8-Kugel frei. Der versteckte Schalter (7,6) aus der Lösung wird nicht gebraucht.
2. Im Takt der roten Pyramiden ins Labyrinth, grüner Halteschalter (7,19), bis die Kugel bei (5,22) vorbei ist.
3. Über (11,19) Gauntletz (11,16) holen, ins blaue Wurmloch (13,18).
4. Gelber Trittschalter (16,6), dann den Zeitschalter (15,6) treten, kurz bevor die Kugel (13,1) erreicht.
5. Fels (18,9) brechen, Sprungfedern (23,6), Sprung (22,10) nach (22,12), Strohhalm (22,16), vier Pfützen.
6. Gelber Halteschalter (24,16), damit die Kugel nicht ins Loch rollt. Neuen Grunt auf (20,14), oranger Schalter (24,13).
7. Beide auf die lila Schalter (14,13) und (16,13) und am Scheinwerfer vorbei. Erst weg, wenn die Kugel an der Pyramide (13,28) zerbrochen ist, sonst rollt sie auf den Einmalschalter (12,28) und schließt das Fort.
8. Durch die Falltüren zum Warpstein (12,27) und zurück zum Fort. Die Falltüren haben feste Takte, die Wartezeiten der Route sind daraus berechnet.

## Level 19

Gewonnen, nach https://gooroosgruntz.info/5HR3.html. Der Befehl `read G` liest eine Schriftrolle so wie der Klick auf ihr Symbol in den Action Optionz. Die Gruntz tragen beim direkten Start nicht zwingend die Nummer 1: in Level 19 ist der Startgrunt Nummer 4.

## Level 18

Gewonnen. Bis Schritt 18 nach https://gooroosgruntz.info/5HR2.html. Münzen und Geheimnisse ausgelassen.

1. Gunhat (16,4) von (20,2) aus und Gunhat (16,8) von (20,4) aus mit dem Schweißgerät, je Schuss und Rückzug nach (24,6).
2. Der Schweißer nimmt die Unverwundbarkeit (21,3) und lockt die drei Bomber bei (17,11) und (14,13), sie sprengen sich an ihm.
3. Gunhat (8,12) von (12,13) aus, Gunhat (6,10) von (10,12) aus, Schuss und Rückzug. Dann Megaphon (5,5) holen (Wingz in die Grunt-Maschine) und die Feder (11,8).
4. Der Strohhalm saugt (14,12) und (3,21). Den gebackenen Grunt auf (1,17) setzen und ihm den Wingz-Chip geben. Alle drei auf die Kontrollpunktschalter (6,19) bis (6,21).
5. Feder und Strohhalm erschlagen den Schweißer (18,22). Die Feder springt über (17,24), erschlägt den Goober (16,29), holt das Megaphon (13,25) (Gauntletz) und springt auf den grünen Schalter (11,26).
6. Die Gauntletz brechen den Riesenfels (21,18), die Feder springt hinein und nimmt die Wingz.
7. Beide Wingz-Gruntz fliegen von (6,28) nach (4,21) und dann am Ostrand (47,16) bis (47,34) ins Startgebiet. Grunt 21 landet auf dem schwarzen Schalter (42,42).
8. Grunt 6 fliegt von (36,38) zum Warpstein (33,41) und trägt ihn über (33,43), (36,45) und (38,45) nach (42,44) zum Fort.

Abweichung von der Komplettlösung (Annahme: im Original geht der Weg über den See): Bei uns finden Wingz-Gruntz von (23,36) keinen Weg nach (26,38) oder (26,39), weil die Wasserränder (25,37), (26,37), (26,44), (27,44) in `engine/game/tile_rules.cpp` als `kTraitNogo|kTraitHill` gelten und `passable` sie vor der Wingz-Prüfung ablehnt (Dizgruntled nimmt dasselbe an). Das Bild `Wingz1.jpg` der Komplettlösung zeigt Flüge über genau diese Stellen. Verdacht, nicht behoben: Wingz dürfen über die Wasserränder fliegen. Ob man im Original am Kartenrand entlangfliegen kann, ist nicht geprüft. Zweiter Fund, nicht untersucht: Ein Grunt mit Feder auf (13,26) stirbt bei `use 6 11 26` auf dem Loch (11,25), `walk 6 11 26` landet richtig.

## Level 26

Gewonnen, die Route steht in `30_level26.route`; Zwischenstände und Hilfsskripte liegen unter `.local/work3544/l26b/` (nicht eingecheckt). Schritte (1) bis (9) stehen in der Agentenrunde unten. Ab (10):

10. Schwertarena: Grunt 1 lockt die Schwert-Gegner 13, 14 und 16 auf die Pfeile (63..65,27), wo sie zerquetscht werden, danach fällt 15 bei (62,23). Grunt 1 geht (58,18), (53,25), (55,25) auf den Orangeschalter. Grunt 12 gräbt (52,36) und (53,37) auf, der Gauntletz-Gegner 19 fällt bei (52..53,36..38). Dann tritt 12 die Einmalschalter (54,40) und (44,40) und geht nach (54,61).
11. Grunt 1 geht über die Brücke in Zeile 15 bis (67,15), nach Norden zu (64,8), weicht den Kugeln bei (64,6) und (64,8) aus, bricht (64,3) auf und holt am Megaphon (64,2) den Strohhalm. Weiter über (38,4), (34,4), (27,6) zur Rüstung (26,8). Dann warten, bis die Gegner 6 und 21 weg sind, und die Pfützen (20,6), (20,5), (12,4), (12,7) aussaugen.
12. Grunt 1 nimmt Hole-in-one (8,10) und Wurmloch (9,16) nach (47,64) auf den lila Schalter. Der neue Grunt 24 wird bei (4,16) abgesetzt, geht durch das Wurmloch und die Pfeile nach (55,68). Grunt 12 gräbt (64,64) auf und tritt Lila (47,68). Grunt 24 holt über (45,64), (45,60), (46,56) den Warpstein (46,53).
13. Grunt 24 geht nach (28,54), außer Reichweite der Schwammschützen. Grunt 12 quert die Spalte (44,56..63) unter der Wolke (38..45,61) und füllt das Loch (31,57) von (31,56) aus, getaktet zwischen zwei Schüssen von Gegner 9.
14. Grunt 1 folgt über (31,56), (31,59), (30,60), (28,61), (26,63) und stellt sich auf (22,65), Grunt 12 auf (21,66). Gegner 18 hat Alarmweite 5. Er bricht (15,62) und (18,59) auf, greift bei (21,65) an und fällt gegen Schaufel und Strohhalm.
15. Grunt 24 kommt nach (22,66) und quert, mit `try` getaktet, das Rechteck der zwei Regenwolken (14..20,58..65) bis (11,66), Grunt 1 folgt bis (12,66). Grunt 1 gibt das Quietschtier an den Fort-Wächter 20. Grunt 24 geht über (7,65) und (6,64) ins Fort (6,61).

Gefahrenzonen: Die zwei Regenwolken (20,58) und (14,65) laufen dasselbe Rechteck (14..20,58..65) ab, 1000 ms je Kachel, um 13 s versetzt; die Wolken (45,61)/(38,61) und (30,62)/(37,62) pendeln mit je 3 s Pause. Die Schwammschützen 7 bis 10 stoßen stehende Gruntz in die Löcher. Die Regenwolke trifft im Einzelspieler nur Gruntz von Team 0 (Gruntz.exe), sonst stürbe Gegner 18 vor dem Fort. Ungeklärt: Grunt 12 starb bei (43,60) mit 20 Leben nach etwa 4,7 s "beschäftigt", Verdacht Wolke (45,61), Takt nicht geprüft. Der Wegsucher `route_dump` zeigt die Wegpunkte von Regenwolken und UFOs und die Alarmweite der Startpunkte nicht.

## Level 23

Gewonnen. Voraussetzung war ein Engine-Fix: Gegnerische Bomber rennen in gerader Linie bis zum Hindernis und sprengen sich dort, nicht an der alten Stelle des Ziels (Hilfetext "Bomberz": "kamikaze run (in a straight line)", Hilfebuch Level 23). Erst damit lässt sich der Ziegel (2,32) sprengen, der einzige Weg zum Kontrollpunkt (3,30). Test `hilfe_bomber_can_be_dodged`; die Route von Level 15 weicht den Bombern jetzt nach Norden aus (32,35).

Bis hierher gefahren: (1) Grunt 1 nimmt das Wurmloch (25,36), lockt die Bomber 4, 3, 5, 7, 8, 9, 11 weg, nimmt TOOB. (2) Bomber 6 aus (1,50) gelockt, Grunt 1 weicht nach (2,47) aus, der Bomber sprengt den Ziegel (2,32); Kontrollpunkt (3,30), Megaphon (2,24) mit POGOSTICK. (3) Grunt 2 nimmt Wurmloch (28,36) nach (53,4), Zeitbomben auf (52,11) dreimal, dann (52,13), (53,13), (50,13), (55,13), schwarze Schalter (47,13) und (58,13). (4) Zwei Bomben auf (48,16) im Kugeltakt der Reihe 16, schwarze Schalter (49,18) und (56,18), Megaphon (50,21) mit GOKART, gelber Schalter (56,22), die Kugel trifft den roten Schalter (48,22), (46,12) fällt, Kontrollpunkt (45,12). (5) Würfel (47,2) sprengen, Schwert (45,3) im Takt des Schleims, ROIDZ (47,1), Gegner 18 bis 21 erschlagen, HEALTH1 (20,1) und (20,5), Kontrollpunkte (13,4) und (11,4), GAUNTLETZ (4,14). (6) Grünschalter (16,6), Wurmloch (16,22), HEALTH2 (19,7) und (19,9), Kontrollpunkte (33,9) und (33,7). (7) Schleimgang (39,8..18) zum NERFGUN (42,20), Gunhat 13 vom Halteschalter (39,24) ziehen, die acht grünen Pyramiden um (32,28) fallen. Danach haben Grunt 2 vier und Grunt 1 fünf Leben, keine Gesundheit liegt mehr auf der Karte. Gunhats schießen nur zurück, wenn sie getroffen wurden, und jeder Treffer (10) tötet. Deshalb nach jedem Schuss sofort 7 Kacheln zurück.

8. Gunhat 14 von (34,25) nach (40,25) schießen, zurück nach (33,25): der Ring um (45,23) fällt, schwarzer Schalter (45,23). Gunhat 13 von (45,24) nach (39,24), Rückzug (46,25): der Ring um (32,28) fällt, Schalter (32,28). Beide Gunhats noch einmal zurückschießen: das Tor (49..52,26/27) ist offen.
9. Grunt 1 geht durch den Schleimgang nach (53,26), bricht den Fels (54,26), Kontrollpunkt (56,32), Grunt 2 auf (57,32). Durch die Pfeile mit `reach` nach (42,37). Grunt 1 bricht (43,31), Grunt 2 holt die Wingz (52,30), Grunt 1 steht auf dem roten Halteschalter (14,28).
10. Grunt 2 fliegt von (26,23) zum schwarzen Schalter (26,15), dann nach (31,20) und durchs Wurmloch (32,21) nach (14,40). Grunt 1 tritt die orangen Schalter (9,36), (10,24), (22,31), (19,24) und bricht dafür die Felsen daneben. Grunt 2 holt frische Wingz (8,42) und läuft an Gegner 16 vorbei nach (27,49).
11. Ein Tornado wirft den Schaufelgegner 24 ins Loch, Grunt 2 fliegt über (28,50) zum Kontrollpunkt (30,51), dann von (36,52) auf den blauen Umschalter (43,55). Ein Tornado wirft den Schwammgegner 17 von der Insel, Grunt 2 holt den Warpstein (43,49) und bringt ihn über (44,55) und die Brücke (45..47,55) zum Fort (54,55). Der Warpstein ersetzt die Wingz, ein `go` über den Grill tötet dann.

Verdacht, nicht behoben: Der Wegplaner führt eigene Gruntz über HOLE-Kacheln (zweiter Beleg: `path 2 51 30` von (49,30) liefert (50,31) HOLE, `reach` findet den richtigen Weg), so stirbt Grunt 1 bei `go 1 7 9` auf (7,11); die Route nutzt einzelne `walk`-Schritte. Eine Zeitbombe lässt sich nicht auf einen Ziegel legen ("Zeiger bietet dort nichts an"), sie kommt per `use` auf die begehbare Nachbarkachel. Ziegel haben mehrere Schichten, (52,12) braucht drei Sprengungen.

## Seiten der Komplettlösung ab Level 21

Welt 6 (Level 21 bis 24): `6Ho1` bis `6Ho4`. Welt 7 (Level 25 bis 28): `7MM1` bis `7MM4`, Titel "Come Back With A Friend", "Save That Squeak Toy!", "Golf Anyone?", "Where's My Buddy?". Welt 8 (Level 29 bis 32): `8GS1` bis `8GS4`. Alle unter https://gooroosgruntz.info/. `6Ho5` gibt es nicht. Die Seiten nennen Orte, keine Koordinaten.

## Level 25 (Anfang)

Offen. Nach `7MM1` rund 43 Schritte mit bis zu sieben Gruntz (Gauntletz, Strohhalm, Boxhandschuh, Sprungfedern, Schaufel, Schwammpistole, Zeitbomben, Wingz). Erste Befunde an der Karte: Der Startgrunt (5,62) darf nicht über das Loch (6,61) (HOLE_ALT); `walk` plant trotzdem darüber und tötet ihn, die Route geht über (5,60) zum Gauntletz (7,59). Der Ausgang des Startbereichs ist die taktgesteuerte Sandbrücke (DBRIDGE, Verzögerungen 1000 bis 18000 ms, ab (10,52) nach Norden zu (23,50)); `cross` ab (10,54) tötet den Grunt, der Takt der Brückenkacheln ist noch nicht ausgemessen. Die Zeitpyramiden (2..6,56) zum Raum mit dem Megaphon (4,51) öffnet der Zeitschalter (15,58) nur 5,5 s, vom Schalter bis (3,56) sind es etwa 12 Kacheln.

## Level 24 (Teilstand)

Offen. Quelle der Lösung: https://gooroosgruntz.info/6Ho4.html. Die Teilroute spielt der Fahrer bis 819850 ms exakt nach. Gefahren: Labyrinth zum Megaphon (56,51) ROCK, Steinwächter 16 von (56,45) aus, Wurmloch (55,41), Taktbrücke zum Wurmloch (47,46), Spielzeuger, Schalter (50,9), Nordosten mit Wurmloch (45,42), GOOBER, Inseln (7,6), (24,6), (6,20), (24,21), blaues Wurmloch (14,27), Kistenraum mit JITB, Südteil mit Pogo gegen den Schaufelgegner 18, danach die befreiten Gruntz 20 bis 23 mit SUPERSPEED, CLUB, SHIELD und NERFGUN bis zu den Kontrollpunkten (31,27..29). Die Megaphone in den Leveldaten liefern in der Reihenfolge ROCK, GOOBER, JACKINTHEBOX, POGOSTICK, CLUB, SHIELD, NERFGUN, TIMEBOMB (daher die zweite Schwammpistole, die die Lösung nicht erklärt).

Hängt: Im Mittelteil leben die Gegner 9, 10, 13, 14 und 19. Einzeln anlocken geht (Grunt 22 nach (34,25), zurück nach (32,28), 30 s warten); beim nächsten Lockversuch nach (34,23) kamen 9 und 10 zusammen und töteten den Keulengrunt 22. Fehlt noch: Zeitbombe vom Megaphon (52,40) oder (58,38), Zuckerwürfel und Schaufel, Halteschalter (57,22) (die Kugel soll den Schalter (57,30) treffen, die grünen Pyramiden (42..44,18) fallen), Riesenfels (43,2) über die Gefahren (42..44,9..12), GOOBER-Teil (24,12) über Taktbrücken mit dem fünften gebackenen Grunt auf (57,25), vier gehaltene Lilaschalter (sie springen zurück, sobald ein Grunt abtritt, `engine/game/game.cpp`, deshalb fünf Gruntz), Warpstein (54,29) zum Fort (55,34).

Beobachtet: `route_dump -text`/`-play` zeichnet StaticHazard-Kacheln als `.` (Lücke in `tools/route/symbol.h`), `tile` meldet `HAZARD_ALT`. Der Wegplaner läuft auch über Todeskachel (36,51) und Gefahr (18,10). `reach` schützt nur den bewegten Grunt. Ein Steinduell kostet 16 von 20 Leben; was klappt: Wächter an seinem Posten aus Reichweite 4 locken, auf 5 zurück (sein Wurf geht vorbei), dann selbst werfen. Manche Gegner lassen ihre Pfütze erst nach Verzögerung fallen (Postenwächter 12, über 3 s).

## Engine

- Behoben (Karte 3584): `Game::Impl::slide` stieß nur stehende Gruntz. Jetzt trifft ein Stoß auch mitten im Schritt, bei einem Grunt, den ein Pfeil gerade schiebt, vom Pfeil aus. Beleg: Hilfebuch Level 29 bei (77,64) und die Lage am Start (Pfeil nach unten bei (75,61), der Schuss soll den Grunt darüber hinweg stoßen). Dass auch ein gewöhnlicher Schritt gestoßen wird (von der Zielkachel aus), stützt sich nur auf Dizgruntled. Der Anfang von Level 29 selbst ist nicht nachgefahren. Test `tool_nerfgun_knocks_moving_grunt`.
- Offen, beobachtet und nicht am Original geprüft: Steht ein Grunt auf einem Zeitschalter, der wieder aufgesprungen ist, und bekommt er dann einen Laufbefehl, wird der Schalter im selben Augenblick erneut ausgelöst, ohne dass er ihn neu betritt.

## Agentenrunde 09.12.2026 (Level 22, 27, 30)

Kein Level neu gewonnen. Belegte Teilergebnisse, Zwischenstände unter `.local/work3544/` (nicht eingecheckt). Alles Gefahrene ist ohne Original geprüft; "Verdacht" heißt: nicht gegen das Original gemessen.

**Level 22** (Zwischenstand `22g.p`, 416 Zeilen): Die Wächter der Halteschalter lassen sich anlocken statt erschlagen (Keule bei (11,11) für den Strohhalm-Gegner, bei (20,10) für den Schild-Gegner), die grünen Pyramiden (4/5,46) und (4/5,48) sinken. Küchenschleime bei (12..14,9..11) und (16..18,9..11) töten sofort. Die Schwammpistolen-Gegner 7 und 8 fallen im Nahkampf. Der Schild-Grunt 9 trifft die drei schwarzen Schalter (14,47), (18,47), (16,43) mit der Schwammpistole (Reichweite 5, der Gegner bleibt nach dem Stoß stehen). Vier Bumerangwürfe von (15,31) erledigen die vier nackten Verteidiger. Offen: Digger 14 (Schaufel) bei (25,32); er jagt jeden Grunt ab Abstand 5 und trifft sofort, in 1700 Läufen blieb nie ein Grunt neben dem toten Digger übrig. Dahinter fehlt der Weg (43,29) bis zum Warpstein (43,52). Verdacht: Schaufelschaden 6, Nachladen 3 s und Aggroradius 5 sind unbelegt (`kToolInfos`, aus Dizgruntled), die Komplettlösung tötet ihn ohne Verlust. Verdacht: Der Bomber erreicht den Würfel (29,19) nicht (er läuft zur Kachel des erfassten Grunts und steht 8 Kacheln entfernt), Schritt 23 der Lösung ist so nicht nachspielbar.

**Level 27** (Zwischenstand `base1.txt`, 132 Zeilen): Beide Gruntz leben, Grunt 1 (Schwert) auf der Megaphon-Insel (33,31), Grunt 2 (Gauntletz) in der Halle bei (24,2). Brücken in Zeile 37 und die Kugelbahnen in Zeile 13 und 16 haben 4000 ms Takt; die Bröckelkacheln (23,37), (29,37), (26..28,35), (28,34) taugen nur einmal. Die Pfeile (34,19..21) schieben nur von Osten in die Halle, zurück geht es nicht. Offen: Einmalschalter (37,4) im Osten, nur über (33,1) erreichbar, wo Felsen stehen, die nur der Gauntletz-Grunt bricht.

**Level 30** (Zwischenstand `r5/30.partial.p`): Zeitbomben unter Felsen mit `fire` auslösen (nicht `use`), dann 3 Kacheln weg und 8 bis 9 s warten. Lavageysire im Gang haben rund 3 s Takt. Boxhandschuh-Raum durchquert, Gegner 21 und 2 tot. Offen: Schwertwache 34 bei (77,18) am Erschaffungspunkt (die Lösung zerquetscht einen vierten Grunt mit `drop 77 18`, braucht vier Pfützen, es gibt nur zwei). Verdacht: Die Schwertwache 42 sitzt auf `SWITCH_GHOLD_LO` (44,22), die zugehörigen Pyramiden sind aber beim Start geschlossen und senken sich erst, wenn sie den Schalter verlässt (die Lösung beschreibt Vorbeischleichen). Verdacht: Ein Handschuh-Gegner stirbt im Todesblock ohne Pfütze.

**Wegsucher:** `-play` kennt auf dem Agenten-Branch `worktree-agent-af545e3f4a968b8f1` (3742273) das Verb `try LO HI STEP ... endtry` (probiert Wartezeiten durch, nützlich für Kugeltakte); nicht übernommen.

**Fahrer:** `walk` meldet auch Erfolg, wenn gegen Einbahn-Pfeile kein Weg besteht (der Grunt steht dann einfach); die Routen setzen Zwischenziele.

**Level 26** (Teilroute `r4/26_teilroute_v1.route`, vom Fahrer auf die Millisekunde reproduziert: Levelzeit 493050 ms, Grunt 1 mit Gauntletz und Quietschtier bei (64,30), Grunt 12 mit Schaufel bei (65,30), beide treten die Schalter (64,30) und (65,30), das Tor (63..66,29) steht offen). Weg in Kacheln: (1) Zeitbombe auf (28,20), Einmalschalter (28,21), Taktbrücke Zeile 12 nur nach Osten, Megaphon (42,15), zurück über die Bröckelbrücke Zeile 15. (2) Rotes Zimmer: 11 Rotschalter je einmal in der Reihenfolge (33,24) (33,21) (36,21) (36,18) (39,18) (39,21) (42,21) (42,18) (45,18) (42,24) (39,24), Ausgang (38,27). (3) Zap Cola (27,29), weiter (12,27). (4) Kugelgang Zeile 30 (Kugel 300 ms je Kachel): Nische (7,31) mit Pfeil nach Norden, dann Handschuhraum, Gauntletz (6,23). (5) Pilze (3..5,34), Ziegel (7,38) vier Hiebe, Brick-Gegner 11, Ziegel (3,51) und (3,53), Megaphon (2,53) gibt die Sprungfedern an Grunt 12. (6) Grunt 12 springt zum Blauschalter (15,47), Brücke (18..21,37) sinkt. (7) Grunt 1: Pilze (12,40) (11,41) (12,41), Kugelschacht (23,39), Megaphon (16,37) Quietschtier, Schalter (15,43) und (15,45) gemeinsam. (8) Pilze (31,43..46), Grunt 12 hält (35,37) nur kurz unter der Gewitterwolke, Megaphon (30,32) gibt die Schaufel. (9) Seeüberquerung im Zickzack (38,34) bis (47,31), Grunt 12 springt über (39,34) (41,34) (43,32) (41,30) (43,28) (43,29) (45,31). Offen dahinter: drei Schwert-Gegner (13, 14, 16) töten Grunt 1 in den Pfeilen (63..66,27) in unter zwei Sekunden; Schweißer-Gegner 22 und 23 treffen nicht, wer läuft. Weiterer Weg laut Analyse, nicht gefahren: Orangeschalter (55,25), Pyramiden (50..51,34), Einmalschalter (44,40) und (54,40), Hole-in-one (8,10), Wurmloch (9,16) nach (47,65), Schalter (47,64) und (47,68) mit drei Gruntz, Warpstein (46,53), Quietschtier für den Fort-Wächter. Level 24 und 25 sind nicht angefangen.
