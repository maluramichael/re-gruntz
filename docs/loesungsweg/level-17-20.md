# Lösungsweg Level 17 bis 20

Belege und Schreibweise: [loesungsweg.md](../loesungsweg.md).

## Level 17

Aus Daten gelesen: Karte 48x48, 3 eigene Gruntz, 10 Gegner, Fort (30,13), Warpstein (30,17), Kontrollpunkte verlangen SHOVEL, SPRING, SWORD, Gefahren und Technik: RollingBall, SpotLight, StaticHazard, Teleporter.

Gewonnen mit `21_level17.route`, nach https://gooroosgruntz.info/5HR1.html. Im Pfeillabyrinth werden alle vier schwarzen Einmalschalter gebraucht, dazu der gelbe Schalter (6,42). Der Zeitbomber, der dem Warpstein-Grunt folgt, ertrinkt, weil der blaue Trittschalter (29,4) die Brücke unter ihm senkt. Der rote Schalter wird nicht gebraucht.

## Level 18

Aus Daten gelesen: Karte 48x48, 2 eigene Gruntz, 18 Gegner, Fort (43,44), Warpstein (33,41), Kontrollpunkte verlangen GLOVEZ, GOOBER, SPRING, WELDER, WINGZ, 4 selbstschaltende Kacheln, Gefahren und Technik: RollingBall, StaticHazard.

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

## Level 19

Aus Daten gelesen: Karte 48x48, 1 eigene Gruntz, 15 Gegner, Fort (44,44), Warpstein (36,43), Kontrollpunkte verlangen GAUNTLETZ, Gefahren und Technik: RollingBall, SpotLight, StaticHazard.

Gewonnen mit `23_level19.route`, nach https://gooroosgruntz.info/5HR3.html, direkt gestartet. Münzen und Geheimnisse ausgelassen. Die Auferstehungs- und die Einfrierrolle liest der Befehl `read`: `read G` liest eine Schriftrolle so wie der Klick auf ihr Symbol in den Action Optionz. Die Gruntz tragen beim direkten Start nicht zwingend die Nummer 1: in Level 19 ist der Startgrunt Nummer 4.

## Level 20

Aus Daten gelesen: Karte 32x32, 1 eigene Gruntz, 0 Gegner, Fort (3,28), Warpstein (12,27), Gefahren und Technik: RollingBall, SpotLight, StaticHazard, Teleporter.

Gefahren (`24_level20.route`), nach der Komplettlösung https://gooroosgruntz.info/5HR4.html. Münzen und Geheimnisse ausgelassen.

1. Gelber Halteschalter (11,9) gibt die 8-Kugel frei. Der versteckte Schalter (7,6) aus der Lösung wird nicht gebraucht.
2. Im Takt der roten Pyramiden ins Labyrinth, grüner Halteschalter (7,19), bis die Kugel bei (5,22) vorbei ist.
3. Über (11,19) Gauntletz (11,16) holen, ins blaue Wurmloch (13,18).
4. Gelber Trittschalter (16,6), dann den Zeitschalter (15,6) treten, kurz bevor die Kugel (13,1) erreicht.
5. Fels (18,9) brechen, Sprungfedern (23,6), Sprung (22,10) nach (22,12), Strohhalm (22,16), vier Pfützen.
6. Gelber Halteschalter (24,16), damit die Kugel nicht ins Loch rollt. Neuen Grunt auf (20,14), oranger Schalter (24,13).
7. Beide auf die lila Schalter (14,13) und (16,13) und am Scheinwerfer vorbei. Erst weg, wenn die Kugel an der Pyramide (13,28) zerbrochen ist, sonst rollt sie auf den Einmalschalter (12,28) und schließt das Fort.
8. Durch die Falltüren zum Warpstein (12,27) und zurück zum Fort. Die Falltüren haben feste Takte, die Wartezeiten der Route sind daraus berechnet.
