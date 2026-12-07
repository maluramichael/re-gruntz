# Lösungswege Level 19 bis 32 (Karte 3544)

Ergänzung zu [loesungsweg.md](loesungsweg.md) und [durchspielen.md](durchspielen.md), getrennt gehalten, damit beim Zusammenführen nichts kollidiert. Koordinaten sind Kacheln (Spalte, Zeile).

## Stand

| Level | Stand | Route |
|---|---|---|
| 20 | gewonnen (direkt gestartet) | `24_level20.route` |
| 19 | offen: nicht ausgearbeitet, siehe unten | |
| 21 bis 32 | offen: in diesem Durchgang nicht angefangen | |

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

Offen. Für die Auferstehungsrolle in Schritt 1 fehlt dem Läufer ein Befehl: `toy` fragt `Game::can_act`, und das ist für Schriftrollen falsch. Der Spieler liest sie über das Symbol in den Action Optionz (`LevelPlay::use_slot`, ruft `command_toy` auf die eigene Kachel). `tests/playthrough/route.h` braucht dafür einen Befehl (etwa `read G`), der genau diesen Aufruf macht. Level 28 braucht ihn vermutlich auch. Die Gruntz tragen beim direkten Start nicht zwingend die Nummer 1: in Level 19 ist der Startgrunt Nummer 4.

## Engine

- Behoben (Karte 3584): `Game::Impl::slide` stieß nur stehende Gruntz. Jetzt trifft ein Stoß auch mitten im Schritt, bei einem Grunt, den ein Pfeil gerade schiebt, vom Pfeil aus. Beleg: Hilfebuch Level 29 bei (77,64) und die Lage am Start (Pfeil nach unten bei (75,61), der Schuss soll den Grunt darüber hinweg stoßen). Dass auch ein gewöhnlicher Schritt gestoßen wird (von der Zielkachel aus), stützt sich nur auf Dizgruntled. Der Anfang von Level 29 selbst ist nicht nachgefahren. Test `tool_nerfgun_knocks_moving_grunt`.
- Offen, beobachtet und nicht am Original geprüft: Steht ein Grunt auf einem Zeitschalter, der wieder aufgesprungen ist, und bekommt er dann einen Laufbefehl, wird der Schalter im selben Augenblick erneut ausgelöst, ohne dass er ihn neu betritt.
