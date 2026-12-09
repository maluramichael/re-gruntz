# Lösungswege Level 19 bis 32 (Karte 3544)

Ergänzung zu [loesungsweg.md](loesungsweg.md) und [durchspielen.md](durchspielen.md), getrennt gehalten, damit beim Zusammenführen nichts kollidiert. Koordinaten sind Kacheln (Spalte, Zeile).

## Stand

| Level | Stand | Route |
|---|---|---|
| 19 | gewonnen (direkt gestartet) | `23_level19.route` |
| 20 | gewonnen | `24_level20.route` |
| 21 | gewonnen, siehe [loesungsweg.md](loesungsweg.md) | `25_level21.route` |
| 22 | offen: bis Schritt 13, siehe [loesungsweg.md](loesungsweg.md) | |
| 23 | offen: nur Schritt 1 angefahren | |
| 24 bis 32 | offen: nicht angefangen | |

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
