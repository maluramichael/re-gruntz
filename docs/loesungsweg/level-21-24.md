# Lösungsweg Level 21 bis 24

Belege und Schreibweise: [loesungsweg.md](../loesungsweg.md).

## Level 21

Aus Daten gelesen: Karte 60x60, 3 eigene Gruntz, 15 Gegner, Fort (5,23), Warpstein (13,22), Kontrollpunkte verlangen BRICK, GAUNTLETZ, SHOVEL, WINGZ, Gefahren und Technik: KitchenSlime, RollingBall, StaticHazard, Teleporter.

Gewonnen (`25_level21.route`), nach https://gooroosgruntz.info/6Ho1.html. Münzen und Geheimnisse ausgelassen. Was über die Lösung hinaus nötig war:

1. Die zwei Gauntletz-Verteidiger (33,20) und (36,22): Der Ziegelgrunt gibt dem zweiten sein Quietschtier, die beiden anderen erschlagen derweil den ersten. Alle drei überleben.
2. Die Cola (28,19), (28,17), (14,12), (9,7) und (3,12) mitnehmen.
3. Ein Loch unter einem Hügel mit Bombe (58,20) wieder zuschaufeln, dann die Bombe aufheben.
4. Das Megaphon (10,6) holen, bevor der Boxhandschuh-Gegner darüberläuft, sonst ist das Quietschtier weg.
5. Am Ende lebt nur der Gauntletz-Grunt. Ohne Ziegel läuft er im Takt an der Olive vor dem Fort vorbei.

## Level 22

Aus Daten gelesen: Karte 60x60, 2 eigene Gruntz, 16 Gegner, Fort (43,55), Warpstein (43,52), Kontrollpunkte verlangen CLUB, GAUNTLETZ, TOOB, 7 selbstschaltende Kacheln, Gefahren und Technik: KitchenSlime, RollingBall, StaticHazard, Teleporter.

Gewonnen (`26_level22.route`, der Digger fällt per Schwammpistole ins Loch). Die Notizen darunter sind Zwischenstände von davor.

Nach https://gooroosgruntz.info/6Ho2.html bis Schritt 13 gefahren: Der Keulengrunt steht auf seinem Kontrollpunktschalter (10,20), der Gauntletz-Grunt auf dem roten Halteschalter (3,39). Den Schwert-Objektwächter aus Schritt 4 schlagen beide, wenn die Keule zuerst hingeht und den ersten Hieb nimmt, während der Wächter nachlädt. In Schritt 14 ist der Anlauf, den Bombengrunt zum Würfel (29,19) zu locken, einmal versucht und nicht gelöst: Er zündet, sobald der Keulengrunt in Sichtweite kommt, und läuft auf dessen Kachel (so auch die Spielhilfe "Bomberz"). Zwischenstand `.local/work3544/22.p`.

Teilergebnisse aus der Agentenrunde 09.12.2026, ohne Original geprüft; "Verdacht" heißt: nicht gegen das Original gemessen.

**Zwischenstand `22g.p`** (416 Zeilen): Die Wächter der Halteschalter lassen sich anlocken statt erschlagen (Keule bei (11,11) für den Strohhalm-Gegner, bei (20,10) für den Schild-Gegner), die grünen Pyramiden (4/5,46) und (4/5,48) sinken. Küchenschleime bei (12..14,9..11) und (16..18,9..11) töten sofort. Die Schwammpistolen-Gegner 7 und 8 fallen im Nahkampf. Der Schild-Grunt 9 trifft die drei schwarzen Schalter (14,47), (18,47), (16,43) mit der Schwammpistole (Reichweite 5, der Gegner bleibt nach dem Stoß stehen). Vier Bumerangwürfe von (15,31) erledigen die vier nackten Verteidiger. Offen: Digger 14 (Schaufel) bei (25,32); er jagt jeden Grunt ab Abstand 5 und trifft sofort, in 1700 Läufen blieb nie ein Grunt neben dem toten Digger übrig. Dahinter fehlt der Weg (43,29) bis zum Warpstein (43,52). Verdacht: Schaufelschaden 6, Nachladen 3 s und Aggroradius 5 sind unbelegt (`kToolInfos`, aus Dizgruntled), die Komplettlösung tötet ihn ohne Verlust. Verdacht: Der Bomber erreicht den Würfel (29,19) nicht (er läuft zur Kachel des erfassten Grunts und steht 8 Kacheln entfernt), Schritt 23 der Lösung ist so nicht nachspielbar.

## Level 23

Aus Daten gelesen: Karte 60x60, 2 eigene Gruntz, 22 Gegner, Fort (54,55), Warpstein (43,49), Kontrollpunkte verlangen GAUNTLETZ, NERFGUN, SWORD, TIMEBOMB, TOOB, WINGZ, Gefahren und Technik: KitchenSlime, RollingBall, StaticHazard, Teleporter.

Gewonnen (Komplettlösung https://gooroosgruntz.info/6Ho3.html). Zeitbomben legen und weglaufen kann der Wegsucher nicht. Voraussetzung war ein Engine-Fix: Gegnerische Bomber rennen in gerader Linie bis zum Hindernis und sprengen sich dort, nicht an der alten Stelle des Ziels (Hilfetext "Bomberz": "kamikaze run (in a straight line)", Hilfebuch Level 23). Erst damit lässt sich der Ziegel (2,32) sprengen, der einzige Weg zum Kontrollpunkt (3,30). Test `hilfe_bomber_can_be_dodged`; die Route von Level 15 weicht den Bombern jetzt nach Norden aus (32,35).

Bis hierher gefahren: (1) Grunt 1 nimmt das Wurmloch (25,36), lockt die Bomber 4, 3, 5, 7, 8, 9, 11 weg, nimmt TOOB. (2) Bomber 6 aus (1,50) gelockt, Grunt 1 weicht nach (2,47) aus, der Bomber sprengt den Ziegel (2,32); Kontrollpunkt (3,30), Megaphon (2,24) mit POGOSTICK. (3) Grunt 2 nimmt Wurmloch (28,36) nach (53,4), Zeitbomben auf (52,11) dreimal, dann (52,13), (53,13), (50,13), (55,13), schwarze Schalter (47,13) und (58,13). (4) Zwei Bomben auf (48,16) im Kugeltakt der Reihe 16, schwarze Schalter (49,18) und (56,18), Megaphon (50,21) mit GOKART, gelber Schalter (56,22), die Kugel trifft den roten Schalter (48,22), (46,12) fällt, Kontrollpunkt (45,12). (5) Würfel (47,2) sprengen, Schwert (45,3) im Takt des Schleims, ROIDZ (47,1), Gegner 18 bis 21 erschlagen, HEALTH1 (20,1) und (20,5), Kontrollpunkte (13,4) und (11,4), GAUNTLETZ (4,14). (6) Grünschalter (16,6), Wurmloch (16,22), HEALTH2 (19,7) und (19,9), Kontrollpunkte (33,9) und (33,7). (7) Schleimgang (39,8..18) zum NERFGUN (42,20), Gunhat 13 vom Halteschalter (39,24) ziehen, die acht grünen Pyramiden um (32,28) fallen. Danach haben Grunt 2 vier und Grunt 1 fünf Leben, keine Gesundheit liegt mehr auf der Karte. Gunhats schießen nur zurück, wenn sie getroffen wurden, und jeder Treffer (10) tötet. Deshalb nach jedem Schuss sofort 7 Kacheln zurück.

8. Gunhat 14 von (34,25) nach (40,25) schießen, zurück nach (33,25): der Ring um (45,23) fällt, schwarzer Schalter (45,23). Gunhat 13 von (45,24) nach (39,24), Rückzug (46,25): der Ring um (32,28) fällt, Schalter (32,28). Beide Gunhats noch einmal zurückschießen: das Tor (49..52,26/27) ist offen.
9. Grunt 1 geht durch den Schleimgang nach (53,26), bricht den Fels (54,26), Kontrollpunkt (56,32), Grunt 2 auf (57,32). Durch die Pfeile mit `reach` nach (42,37). Grunt 1 bricht (43,31), Grunt 2 holt die Wingz (52,30), Grunt 1 steht auf dem roten Halteschalter (14,28).
10. Grunt 2 fliegt von (26,23) zum schwarzen Schalter (26,15), dann nach (31,20) und durchs Wurmloch (32,21) nach (14,40). Grunt 1 tritt die orangen Schalter (9,36), (10,24), (22,31), (19,24) und bricht dafür die Felsen daneben. Grunt 2 holt frische Wingz (8,42) und läuft an Gegner 16 vorbei nach (27,49).
11. Ein Tornado wirft den Schaufelgegner 24 ins Loch, Grunt 2 fliegt über (28,50) zum Kontrollpunkt (30,51), dann von (36,52) auf den blauen Umschalter (43,55). Ein Tornado wirft den Schwammgegner 17 von der Insel, Grunt 2 holt den Warpstein (43,49) und bringt ihn über (44,55) und die Brücke (45..47,55) zum Fort (54,55). Der Warpstein ersetzt die Wingz, ein `go` über den Grill tötet dann.

Verdacht, nicht behoben: Der Wegplaner führt eigene Gruntz über HOLE-Kacheln (zweiter Beleg: `path 2 51 30` von (49,30) liefert (50,31) HOLE, `reach` findet den richtigen Weg), so stirbt Grunt 1 bei `go 1 7 9` auf (7,11); die Route nutzt einzelne `walk`-Schritte. Eine Zeitbombe lässt sich nicht auf einen Ziegel legen ("Zeiger bietet dort nichts an"), sie kommt per `use` auf die begehbare Nachbarkachel. Ziegel haben mehrere Schichten, (52,12) braucht drei Sprengungen.

## Level 24

Offen. Aus Daten gelesen: Karte 60x60, 1 eigene Gruntz, 18 Gegner, Fort (55,34), Warpstein (54,29), Kontrollpunkte verlangen CLUB, GOOBER, JACKINTHEBOX, NERFGUN, SHIELD, SHOVEL, TIMEBOMB, 28 selbstschaltende Kacheln, Gefahren und Technik: KitchenSlime, RollingBall, StaticHazard, Teleporter.

Quelle der Lösung: https://gooroosgruntz.info/6Ho4.html. Die Teilroute spielt der Fahrer bis 819850 ms exakt nach. Gefahren: Labyrinth zum Megaphon (56,51) ROCK, Steinwächter 16 von (56,45) aus, Wurmloch (55,41), Taktbrücke zum Wurmloch (47,46), Spielzeuger, Schalter (50,9), Nordosten mit Wurmloch (45,42), GOOBER, Inseln (7,6), (24,6), (6,20), (24,21), blaues Wurmloch (14,27), Kistenraum mit JITB, Südteil mit Pogo gegen den Schaufelgegner 18, danach die befreiten Gruntz 20 bis 23 mit SUPERSPEED, CLUB, SHIELD und NERFGUN bis zu den Kontrollpunkten (31,27..29). Die Megaphone in den Leveldaten liefern in der Reihenfolge ROCK, GOOBER, JACKINTHEBOX, POGOSTICK, CLUB, SHIELD, NERFGUN, TIMEBOMB (daher die zweite Schwammpistole, die die Lösung nicht erklärt).

Hängt: Im Mittelteil leben die Gegner 9, 10, 13, 14 und 19. Einzeln anlocken geht (Grunt 22 nach (34,25), zurück nach (32,28), 30 s warten); beim nächsten Lockversuch nach (34,23) kamen 9 und 10 zusammen und töteten den Keulengrunt 22. Fehlt noch: Zeitbombe vom Megaphon (52,40) oder (58,38), Zuckerwürfel und Schaufel, Halteschalter (57,22) (die Kugel soll den Schalter (57,30) treffen, die grünen Pyramiden (42..44,18) fallen), Riesenfels (43,2) über die Gefahren (42..44,9..12), GOOBER-Teil (24,12) über Taktbrücken mit dem fünften gebackenen Grunt auf (57,25), vier gehaltene Lilaschalter (sie springen zurück, sobald ein Grunt abtritt, `engine/game/game.cpp`, deshalb fünf Gruntz), Warpstein (54,29) zum Fort (55,34).

Beobachtet: `route_dump -text`/`-play` zeichnet StaticHazard-Kacheln als `.` (Lücke in `tools/route/symbol.h`), `tile` meldet `HAZARD_ALT`. Der Wegplaner läuft auch über Todeskachel (36,51) und Gefahr (18,10). `reach` schützt nur den bewegten Grunt. Ein Steinduell kostet 16 von 20 Leben; was klappt: Wächter an seinem Posten aus Reichweite 4 locken, auf 5 zurück (sein Wurf geht vorbei), dann selbst werfen. Manche Gegner lassen ihre Pfütze erst nach Verzögerung fallen (Postenwächter 12, über 3 s).

Hinweis aus dem Hilfebuch (13,26): zwei gebackene Gruntz vor dem blauen Wurmloch.

Die Teilroute (660 Zeilen) liegt unter `.local/work3544/l24/28_level24_teilroute.route` (nicht eingecheckt).
