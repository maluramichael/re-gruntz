# Lösungsweg Level 25 bis 28

Belege und Schreibweise: [loesungsweg.md](../loesungsweg.md).

## Level 25

Gewonnen (11.12.2026). Aus Daten gelesen: Karte 70x70, 1 eigene Gruntz, 21 Gegner, Fort (64,5), Warpstein (61,2), Kontrollpunkte verlangen BIGWHEEL, NERFGUN, SHOVEL, SPRING, TIMEBOMB, WINGZ, 44 selbstschaltende Kacheln, Gefahren und Technik: RainCloud, RollingBall, StaticHazard, Teleporter.

Komplettlösung: https://gooroosgruntz.info/7MM1.html

- Der Startgrunt (5,62) darf nicht über das Loch (6,61), die Route geht über (5,60) zum Gauntletz (7,59).
- Der Ausgang des Startbereichs ist eine Taktbrücke (DBRIDGE): jede Kachel 2 s oben, 18 s unten, die Welle wandert eine Kachel je Sekunde. Mit `until walkable` je Kachel und Rast auf den festen Kacheln (13,51), (16,54), (21,51) ist sie passierbar. `cross 22 23 54` findet genau diesen Weg mit den Rasten selbst (seit GRU-3885).
- Schritt 20: beide Gruntz stehen auf den Kontrollpunkten (13,38) und (15,38).
- Stand 11.12.2026: gewonnen (`routes/29_level25.route`, Levelzeit 1649850 ms). Schritt 21 (Gravity Bootz auf der Bröckelkachel (2,32)) geht seit #3897: beide Gruntz müssen fast gleichzeitig über die einzige Zugangskachel (12,33), jede Kachel als eigener `go`-Befehl.
- Abweichungen von der Komplettlösung: der Flügel-Grunt tritt selbst auf den Einmalschalter (40,7), der Zeitbomben-Grunt trägt den Warpstein und nimmt vorher die versteckte Zap Cola unter dem Fels (3,27), die freiwilligen Schritte 31 und 32 fehlen.

## Level 26

Aus Daten gelesen: Karte 70x70, 2 eigene Gruntz, 21 Gegner, Fort (6,61), Warpstein (46,53), Kontrollpunkte verlangen GAUNTLETZ, GOOBER, SHOVEL, SPRING, SQUEAKTOY, 16 selbstschaltende Kacheln, Gefahren und Technik: RainCloud, RollingBall, StaticHazard, Teleporter.

Gewonnen, nach https://gooroosgruntz.info/7MM2.html; die Route steht in `30_level26.route`; Zwischenstände und Hilfsskripte liegen unter `.local/work3544/l26b/` (nicht eingecheckt).

**Schritte (1) bis (9)** (Teilroute `r4/26_teilroute_v1.route`, vom Fahrer auf die Millisekunde reproduziert: Levelzeit 493050 ms, Grunt 1 mit Gauntletz und Quietschtier bei (64,30), Grunt 12 mit Schaufel bei (65,30), beide treten die Schalter (64,30) und (65,30), das Tor (63..66,29) steht offen). Weg in Kacheln: (1) Zeitbombe auf (28,20), Einmalschalter (28,21), Taktbrücke Zeile 12 nur nach Osten, Megaphon (42,15), zurück über die Bröckelbrücke Zeile 15. (2) Rotes Zimmer: 11 Rotschalter je einmal in der Reihenfolge (33,24) (33,21) (36,21) (36,18) (39,18) (39,21) (42,21) (42,18) (45,18) (42,24) (39,24), Ausgang (38,27). (3) Zap Cola (27,29), weiter (12,27). (4) Kugelgang Zeile 30 (Kugel 300 ms je Kachel): Nische (7,31) mit Pfeil nach Norden, dann Handschuhraum, Gauntletz (6,23). (5) Pilze (3..5,34), Ziegel (7,38) vier Hiebe, Brick-Gegner 11, Ziegel (3,51) und (3,53), Megaphon (2,53) gibt die Sprungfedern an Grunt 12. (6) Grunt 12 springt zum Blauschalter (15,47), Brücke (18..21,37) sinkt. (7) Grunt 1: Pilze (12,40) (11,41) (12,41), Kugelschacht (23,39), Megaphon (16,37) Quietschtier, Schalter (15,43) und (15,45) gemeinsam. (8) Pilze (31,43..46), Grunt 12 hält (35,37) nur kurz unter der Gewitterwolke, Megaphon (30,32) gibt die Schaufel. (9) Seeüberquerung im Zickzack (38,34) bis (47,31), Grunt 12 springt über (39,34) (41,34) (43,32) (41,30) (43,28) (43,29) (45,31).

Ab (10):

10. Schwertarena: Grunt 1 lockt die Schwert-Gegner 13, 14 und 16 auf die Pfeile (63..65,27), wo sie zerquetscht werden, danach fällt 15 bei (62,23). Grunt 1 geht (58,18), (53,25), (55,25) auf den Orangeschalter. Grunt 12 gräbt (52,36) und (53,37) auf, der Gauntletz-Gegner 19 fällt bei (52..53,36..38). Dann tritt 12 die Einmalschalter (54,40) und (44,40) und geht nach (54,61).
11. Grunt 1 geht über die Brücke in Zeile 15 bis (67,15), nach Norden zu (64,8), weicht den Kugeln bei (64,6) und (64,8) aus, bricht (64,3) auf und holt am Megaphon (64,2) den Strohhalm. Weiter über (38,4), (34,4), (27,6) zur Rüstung (26,8). Dann warten, bis die Gegner 6 und 21 weg sind, und die Pfützen (20,6), (20,5), (12,4), (12,7) aussaugen.
12. Grunt 1 nimmt Hole-in-one (8,10) und Wurmloch (9,16) nach (47,64) auf den lila Schalter. Der neue Grunt 24 wird bei (4,16) abgesetzt, geht durch das Wurmloch und die Pfeile nach (55,68). Grunt 12 gräbt (64,64) auf und tritt Lila (47,68). Grunt 24 holt über (45,64), (45,60), (46,56) den Warpstein (46,53).
13. Grunt 24 geht nach (28,54), außer Reichweite der Schwammschützen. Grunt 12 quert die Spalte (44,56..63) unter der Wolke (38..45,61) und füllt das Loch (31,57) von (31,56) aus, getaktet zwischen zwei Schüssen von Gegner 9.
14. Grunt 1 folgt über (31,56), (31,59), (30,60), (28,61), (26,63) und stellt sich auf (22,65), Grunt 12 auf (21,66). Gegner 18 hat Alarmweite 5. Er bricht (15,62) und (18,59) auf, greift bei (21,65) an und fällt gegen Schaufel und Strohhalm.
15. Grunt 24 kommt nach (22,66) und quert, mit `try` getaktet, das Rechteck der zwei Regenwolken (14..20,58..65) bis (11,66), Grunt 1 folgt bis (12,66). Grunt 1 gibt das Quietschtier an den Fort-Wächter 20. Grunt 24 geht über (7,65) und (6,64) ins Fort (6,61).

Gefahrenzonen: Die zwei Regenwolken (20,58) und (14,65) laufen dasselbe Rechteck (14..20,58..65) ab, 1000 ms je Kachel, um 13 s versetzt; die Wolken (45,61)/(38,61) und (30,62)/(37,62) pendeln mit je 3 s Pause. Die Schwammschützen 7 bis 10 stoßen stehende Gruntz in die Löcher. Die Regenwolke trifft im Einzelspieler nur Gruntz von Team 0 (Gruntz.exe), sonst stürbe Gegner 18 vor dem Fort. Ungeklärt: Grunt 12 starb bei (43,60) mit 20 Leben nach etwa 4,7 s "beschäftigt", Verdacht Wolke (45,61), Takt nicht geprüft. Der Wegsucher `route_dump` zeigt die Wegpunkte von Regenwolken und UFOs und die Alarmweite der Startpunkte nicht.

## Level 27

Gewonnen, nach https://gooroosgruntz.info/7MM3.html. Die Route steht in `31_level27.route` (Levelzeit 434 s, beide Gruntz überleben). Sie hängt an Wartezeiten mit 50 bis 100 ms Spielraum.

Aus Daten gelesen: Karte 42x42, 2 eigene Gruntz, 3 Gegner, Fort (3,23), Warpstein (7,23), Kontrollpunkte verlangen SQUEAKTOY, SWORD, 14 selbstschaltende Kacheln, Gefahren und Technik: RollingBall, StaticHazard, Teleporter.

- Wellenbrücken (23..25,35), (27,33), (26..30,32): je 2 s oben, Takt 10 s, eine Kachel je Sekunde versetzt. Auf den Bröckelkacheln (26,35), (27,35), (28,34) nur 400 ms warten.
- Grunt 2 tritt 19,6 s später auf den gelben Halteschalter (35,37), sonst reicht das Fenster von 3,2 s am roten Halteschalter (33,20) nicht.
- Seit #3904 läuft der Schwert-Gegner nicht mehr von selbst hinterher: Grunt 2 lockt ihn bis (11,2) und gibt ihm das Quietschtier ohne Pause. Die Wartezeiten sind auf die Golfbälle abgestimmt, die letzte Überquerung des Stachelfelds hat `reach` geplant.
- Grunt 1 trinkt die Zap Cola (34,1), nur so besiegen beide den Schwert-Gegner. Die Lösung lässt ihn mit dem Quietschtier am Leben, in der Engine greift er nach rund 10 s wieder an (ob das Original anders ist, ist nicht gemessen).
- Beobachtet: Liegt ein Gegenstand auf einem Schalter, drückt ein Grunt den Schalter beim Aufheben nicht.

## Level 28

Offen. Aus Daten gelesen: Karte 70x70, 2 eigene Gruntz, 25 Gegner, Fort (63,5), Warpstein (64,9), Kontrollpunkte verlangen BOOMERANG, GAUNTLETZ, SPRING, SPY, 8 selbstschaltende Kacheln, Gefahren und Technik: RainCloud, RollingBall, StaticHazard, Teleporter.

Komplettlösung: https://gooroosgruntz.info/7MM4.html

Stand 11.12.2026: gewonnen (`routes/32_level28.route`, Levelzeit 1028000 ms). Der Warpstein (64,9) liegt auf einer Bröckelkachel, der einzigen Brücke zum König: aufheben, weiter nach (64,8), dann (63,5).

Bröckelkacheln und Aufheben (#3897): In `Gruntz.exe` greift ein Gegenstand, sobald das Grunt-Bild genau auf ihm steht (`FUN_004759C0` mit exaktem Vergleich). Der Lauf prüft die Ankunft vor dem Bewegen (`FUN_0045F1E0`) und betritt die Kachel erst einen Durchlauf später, das Aufheben kommt ihm also zuvor. In der Engine läuft der Bröckel-Timer deshalb erst nach dem Aufheben. Dass die Kachel nach dem Aufheben doch noch bricht, ist vermutet; auf XP ist nichts davon gemessen.

Was auf dem Weg galt:

- Die Rollkugel in Spalte 2 trifft den abgesetzten Grunt erst nach seinem Auftritt, also danach sofort wegziehen.
- Fallen-Spalte (68,26) bis (68,30): Die Fallen laufen als Welle (je Kachel 1000 ms versetzt, Takt 3060 ms), und eine Gewitterwolke zieht quer durch. Nach (68,25) 4400 ms warten, dann je Kachel 400 ms Pause.
- Im Stachellabyrinth darf der Gauntletz-Grunt nach dem zweiten Pilz nur bis (52,12) zurück.
