# Lösungsweg Level 29 bis 32

Belege und Schreibweise: [loesungsweg.md](../loesungsweg.md).

## Level 29

Gewonnen (`routes/33_level29.route`, Levelzeit 1925 s, 11.12.2026). Alle sechs eigenen Gruntz leben am Ende.

- Schritt 32 geht erst, seit der Bomber im Kreis bemerkt (#3904): an der Westwand bis (39,29), dann auf (40,29) und (41,28). Er sprengt die Goldziegel selbst.
- Jede gebrochene Bombenkachel zündet nach 2 s und nimmt die Nachbarn mit. Ein Bruch räumt in etwa 12 s das ganze Feld.
- Unsichtbarkeit hält hier etwa 8 s. Über den Einmalschalter (53,14) muss der Grunt ohne Halt weiterlaufen. Ob sie im Original länger reicht, ist nicht gemessen.
- Wer per Pfeil auf einen besetzten Platz geschoben wird, zerquetscht den Grunt dort.
- Abweichungen: der Schaufel-Grunt hält den blauen Schalter (76,4), Schritt 36 (Geheimnis 2) ist ausgelassen.

Komplettlösung: https://gooroosgruntz.info/8GS1.html

## Level 30

Gewonnen (`routes/34_level30.route`, Levelzeit 1586 s, 11.12.2026). Direkt gestartet geprüft. Münzen und Geheimnisse ausgelassen.

- Die Handschuh-Gegner brauchen genau gewählte Angriffsposten, sonst fliehen sie über die Pfeile in den Todesblock und lassen keine Pfütze. Die Flucht in der Engine meidet keine Pfeile und lässt die zufällige Abwertung aus Dizgruntled weg (nicht am Original gemessen).
- Die Schwertwache 34 stirbt durch `drop 77 18`. Der Gauntletz-Grunt muss vor dem Kontrollpunkt (47,18) mit dem Westen fertig sein, danach gibt es keinen Rückweg.
- Flügel-Plattform (Schritt 26): die Verfolger treffen aus bis zu 4 Kacheln und stoßen den Getroffenen, deshalb nur auf Kacheln ohne benachbartes Loch stehen.
- Der grüne Trittschalter der Lösung liegt unter dem Kristall (23,43). Die lila Schalter (11,46) und (16,46) senken (9,67) und (10,67).
- Nach einem Bumerangwurf auf einen Grunt läuft der Werfer dem Ziel nach und verliert den Bumerang; die Route klickt ihn sofort auf die eigene Kachel zurück. Ob das Original das auch tut, ist nicht belegt.
- Die Route nutzt, dass Gunhat 22 den Nachbarn auf (12,49) einige Sekunden nicht beschießt. Ob das Original einen Nachbarn verschont, ist nicht geprüft.

Komplettlösung: https://gooroosgruntz.info/8GS2.html

## Level 31

Gewonnen (`routes/35_level31.route`, Levelzeit 1990 s, 11.12.2026). Direkt gestartet geprüft.

- Rollkugelspalte (54,39 bis 49): hinter der Kugel hinablaufen und auf einen Seitenpfeil ausweichen, der zurück in die Spalte schiebt, während die Kugel vorbeirollt.
- "Der blaue Schalter" der Lösung ist (53,21): er legt dauerhaft die Brücke (38,11) ins Becken. Nach Süden geht es dann über die Insel (versteckter Schalter unter dem Kristall (38,13)) und die Zeitbrücke, nicht über das Todesfeld.
- Die Scheinwerfer der Lösung sind die UFOs (22,56) und (26,75); sie töten bei Berührung.
- Labyrinth ab (39,60): im Ring (30..34,68..71) geht es nur mit dem Strom der drei Kugeln.
- Das Brückenfeld (8..21,63..66) im Takt von 4 s ist aus 100-ms-Proben geplant.
- Gegner 14 (HitAndRun mit Boxhandschuhen bei HEALTH2 (78,15)): der Handschuh stößt den eigenen Grunt weg, und seit #3910 setzt er nicht mehr von selbst nach. Er braucht gezielte Angriffsklicks, wenn der Gegner gerade heranläuft; danach gleicht eine Wartezeit den Takt der Kugelreihe (60..66,1..4) aus.

Komplettlösung: https://gooroosgruntz.info/8GS3.html

## Level 32

Gewonnen (`routes/36_level32.route`, Levelzeit 3349 s, 11.12.2026). Direkt gestartet geprüft.

- Schritt 18 (rote Pyramiden und Stacheln im Wechsel): je Stufe 1500 ms auf der gesenkten Pyramide warten, dann erst auf die Stacheln.
- Schritt 12: die Route nutzt, dass die Engine die Bemerk-Reichweite der Verfolger als Quadrat prüft. Mit dem Kreis der Exe (#3904) muss diese Stelle neu gefahren werden.
- Endkampf: alle gemeinsam auf einen Gegner. Ein Treffer beendet das Spielen eines beschenkten Gegners, Spielzeug hilft deshalb nur bei den Gegnern, die gerade nicht Ziel sind.
- Burg: sechs Gruntz genügen (vier Halter, Schaufel, Gauntletz). Seit #3910 setzt im Burgkampf niemand mehr von selbst nach; die Route klickt jeden Angriff einzeln, und der Ausgang hängt auf 500 ms genau am Zeitpunkt des Marschs. Der Gauntletz-Grunt stirbt planmäßig am schwarzen Ziegel (72,10).
- Möglicherweise weicht die Defender-KI ab: der Gunhat im Burgeingang ließ Gruntz neben sich vorbei und schoss auf einen weiter entfernten. Nicht untersucht.
- Nicht gegen die Exe geprüft: Tod unter einer steigenden Pyramide, Schaden auf Stacheln.

Komplettlösung: https://gooroosgruntz.info/8GS4.html
