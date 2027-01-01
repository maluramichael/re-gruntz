# Vergleich mit dem Original, Level für Level

Ziel: jedes Level der Kampagne (Training 1 bis 4, Level 1 bis 32) gegen das laufende Original halten. Diese Maßstäbe stehen seit dem 07.12.2026 fest, vor dem ersten Lauf. Sie werden nicht gelockert, um die Zahl zu heben; eine Änderung steht mit Begründung hier und im Commit.

## Was "gleich dem Original" heißt

Ein Level zählt, wenn beide Punkte gelten:

1. **Startbild.** Das Bild der Engine beim Levelstart, auf 16 Bit (RGB565) gerundet wie die Ausgabe des Originals, stimmt in mindestens 99,0 % der verglichenen Pixel mit der Aufnahme des Originals überein (Abstand je Farbanteil höchstens 8 Stufen). Ausgeblendet werden dürfen nur Mauszeiger und laufende Animationen, zusammen höchstens 15 % des Bilds.
2. **Ton beim Start.** Musikstück und Dauergeräusche, die das Original beim Levelstart anfordert, sind dieselben wie in der Engine. Verglichen werden die angeforderten Namen, abgespielt wird nichts.

Die Zahl heißt deshalb "gleich dem Original (Startbild und Ton beim Start)". Sie sagt nichts über Spielablauf und Rätsel.

## Weitere Stufen, nicht in der Zahl

- **Kurze Anfänge:** Grunt wählen und zu einer Kachel schicken, bevor ein Gegner eingreift. Verglichen werden erreichte Kachel und Zeit mit Toleranz, nicht Pixel. Das Original hat eigenen Zufall und läuft nach der Uhr. Eigene Zahl, Maßstab unten.
- **Endwerte:** Zeit und Beute am Levelende nur dort, wo eine echte Befehlsfolge zur Lösung vorliegt (Level 1, Test `game_win_level1`). Das Original lässt sich nicht per Autopilot lösen; alle anderen Level gelten hier als nicht vergleichbar.

## Stufe 3: Kurze Anfänge (Maßstab vom 07.12.2026, vor dem ersten Lauf)

Zahl `walk_like_original`: "gleich dem Original (erster Laufbefehl)", von 36. Wie bei der Startbild-Zahl wird nicht nachträglich gelockert.

**Befehlsfolge.** Level starten wie für das Startbild, Klick auf den Hinweis, warten bis die Gruntz da sind, Linksklick auf einen eigenen Grunt, Rechtsklick auf eine Kachel. In beiden dieselben Bildpunkte. Die Trainingslevel zeigen beim Start eine Hilfetafel, die das Spiel anhält; dort schließt vorher ein Klick auf die leere Stelle der Seitenleiste die Tafel (ergänzt vor dem ersten Lauf).

**Welcher Grunt, welche Kachel.** Eine feste Regel in der Engine wählt vor dem Lauf des Originals; die Wahl wird bei der Aufnahme gespeichert und danach nicht mehr geändert:
- der erste eigene Grunt, der mindestens 24 Pixel von den Fensterrändern entfernt im Startbild steht (näher am Rand rollt die Kamera),
- als Ziel eine Kachel, die mit demselben Abstand ganz im Startbild liegt, die der Grunt in der Engine mit diesen Befehlen erreicht, ohne Schaden zu nehmen und ohne dass ein Gegner angreift,
- davon die mit der längsten Laufzeit bis 8 s, bei Gleichstand die oberste, dann die linkeste.

**Gemessen** wird in beiden die Zeit von der ersten Bewegung des Grunts bis zur ersten Ankunft auf der Mitte der Zielkachel, und wo er 1,5 s später steht. Im Original liest die Ersatz-DLL bei jedem Flip die Lage des Grunts aus dem Speicher der Kopie und dazu `timeGetTime` im Prozess; die Wanduhr des Runners zählt nicht. In der Engine nach jedem Schritt von 16 ms.

**Ein Level zählt**, wenn
1. der Grunt in beiden auf der Zielkachel ankommt und dort bleibt, und
2. die Zeiten um höchstens **100 ms + 2 % der Zeit des Originals** auseinanderliegen.

Begründung der Toleranz: Anfang und Ende werden in beiden nur je Bild erkannt (Engine 16 ms, Original unter WARP meist unter 20 ms, einzelne Bilder länger), dafür die 100 ms. Die 2 % decken Rundung je Kachelschritt (höchstens ein Bild je 600 ms). Die Grenze bleibt weit unter einem halben Schritt (300 ms): Ein Umweg um eine Kachel und eine um 5 % falsche Laufgeschwindigkeit über 8 s fallen auf.

**Nicht vergleichbar** zählt als nicht gleich, der Nenner bleibt 36: Level, in denen die Regel keine Kachel findet, und Läufe ohne brauchbare Aufnahme.

**Wiederholt** wird ein Lauf nur bei einem Fehler des Werkzeugs (Torprüfung, Absturz, keine Lage im Speicher gefunden, Bild des Originals länger als 100 ms während des Laufs), höchstens zweimal. Ändert sich das Verfahren selbst, laufen alle Level neu.

### Stand 07.12.2026: 29 von 36, seit Karte 3536 30 von 36
Alle 36 Level aufgenommen (Level 1 zuerst als Probe, die übrigen 35 in einer Reihe), jeder Lauf mit geprüftem ersten Bild und ohne Verstoß, keiner wiederholt. Der Rechtsklick lag bei rund 9,6 s Levelzeit. In den 29 gleichen Leveln braucht die Engine 1 bis 199 ms länger als das Original, im Mittel 75 ms (knappster Abstand zur Grenze: 19 ms in 22). Diese Zahlen gelten für den Stand vor Karte 3537; seitdem braucht die Engine in denselben Leveln 4 bis 70 ms länger, im Mittel 34 ms.

Nach dem ersten Vergleich an der Auswertung berichtigt: Der Wert 0x80000000 heißt "Grunt tot" und beendet die Spur, Wegkacheln zählen nur an ihrer Mitte. Toleranz und Regeln blieben, die Zahl auch.

Behoben, mit Test (die Zahl blieb bei 29, die gleichen Level sind jetzt andere, und 34 statt 8 Wege stimmen Kachel für Kachel). Die Regel für gleich teure Wege ist an genau diesen 36 Aufnahmen gewonnen; die 34 sind deshalb keine unabhängige Bestätigung:

| Ursache | gesehen in |
|---|---|
| Eigene Gruntz wichen Tod, Loch und Stacheln aus; das Original plant geradewegs hindurch | 14, 25, 28, 32 |
| Unter gleich teuren Wegen nahm die Engine einen anderen; das Original bleibt an der Luftlinie zum Ziel | 24 weiteren Leveln |

Die 7 beim ersten Vergleich übrigen:

| Level | Befund |
|---|---|
| 07, 21 | Zeitgesteuerte Brücken liefen in der Engine erst ab dem Levelstart. Behoben mit Karte 3536 (Abschnitt Vorlauf): 21 zählt seitdem. In 07 ertrinkt der Grunt jetzt in beiden am Ziel, im Original nach der Ankunft, in der Engine im letzten Schritt davor, weil ihr fester Vorlauf von 3000 ms über den 2375 ms dieser Aufnahme liegt (probeweise mit 2380 ms kommt er an wie im Original). Ankommen und bleiben kann er in keinem, das Level zählt nicht |
| 14, 25, 28 | Der Grunt stirbt in beiden auf demselben Weg (Todeskachel, Loch, Todeskachel). Zählt nicht, weil niemand ankommt |
| 23 | In beiden führt der Weg über ein Hilfebuch, die Tafel hält das Spiel an. Zählt nicht, weil niemand ankommt |
| 24 | In beiden tötet der Küchenschleim den Grunt im ersten Schritt. Zählt nicht |

Die Ziele von 14, 23, 25, 28 und 24 hat die Engine vor der Korrektur der Wegsuche gewählt, damals kam sie dort an. Die Wahl bleibt, wie oben festgelegt.

### Stand 11.12.2026: 35 von 36
Bei sechs Leveln (07, 14, 23, 24, 25, 28) kam mit den alten Zielen in keinem der beiden Spiele ein Grunt heil an; 14, 23, 24, 25 und 28 stammten aus der Zeit vor der Korrektur der Wegsuche. Auf Entscheidung des Projektinhabers sind sie mit derselben Regel neu gewählt und am Original neu aufgenommen. Eine Änderung an der Wahl selbst: Die Engine plant den Rechtsklick jetzt bei 9,6 s Levelzeit statt 10,3 s, weil er in den Aufnahmen bei 9,57 bis 9,62 s liegt. Mit 10,3 s hatte sie für 24 und 25 Ziele gewählt, die zur Zeit der Aufnahme tödlich waren. Toleranz und Zählregel sind unverändert, die übrigen 30 Aufnahmen auch.

Level 25 ist geklärt (14.12.2026, #3916): Die Regenwolke bei (12,61) trifft jetzt wie in `Gruntz.exe` im Kasten (`FUN_004b43e0`, 42 Pixel je Achse, Deutung der Bildfelder vermutet) statt im Kreis mit Radius 32. Damit stirbt der Grunt in beiden kurz vor dem Ziel auf demselben Weg. Das Level zählt trotzdem nicht, weil niemand ankommt: Die Zahl bleibt 35 von 36, an Ziel und Regel ist nichts geändert.

### Vorlauf (Karte 3536)

Die Levelzeit des Originals (`DAT_006464e0`, Summe der Bildzeiten, je Bild höchstens 100 ms) wird beim Laden auf 0 gesetzt (`FUN_004ca230`) und läuft, während der Ladebildschirm auf den Klick wartet. Die Ersatz-DLL liest sie an den Marken mit, beim ersten Bild im Level nach dem üblichen Klick: 2375 ms in 07, 3517 ms in 21, in 07 nach 4 s längerem Warten 6927 ms. Der Klick kommt im Versuchsaufbau zu einer festen Uhrzeit, der Unterschied zwischen den Leveln und Läufen ist also die Ladedauer. Aufruf: `pwsh -File .local/orig-run/tools/vorlauf.ps1 -Level 07 -Extra 0` (ein Wert je Aufruf).

Aus dieser Zeit seit dem Laden rechnen (statisch gelesen):

| Objekt | Rechnung in der Exe | in der Kampagne |
|---|---|---|
| Selbstlaufende Brücke | ab `points` ms: umgeschaltet, solange `(Zeit - points) % (damage + health) < damage`; ohne `health` gilt `damage` (`FUN_00516820`, `FUN_00512aa0`) | 20 Level |
| Falle | ab `points` ms: Fenster aus Animation + `AniPad` 500, Pause `damage`, ohne `damage` so lang wie das Fenster (`FUN_004fb8d0`, `FUN_004fc1e0`, `FUN_004fc2d0`) | 23 Level |
| Rolling ball | `points` is its lifetime, not a start delay: it rolls at once and blows up where it is after `points` ms (constructor `0x004af810`, tick `FUN_004b0130`; implemented with card 3554) | no level and no Battlez map sets it |

Die Scheinwerfer stehen während des Wartens (an den Aufnahmen aus Karte 3530 gesehen). Regenwolken und Flieger bewegen sich im Code je Bild, der Küchenschleim liest die Levelzeit nicht; sie bekommen keinen Vorlauf (aus dem Code geschlossen, nicht am Original gesehen; die Abwurfpause der Flieger beginnt erst mit dem ersten Abwurf, `FUN_004c5a20`). Das UFO ist nicht einzeln gelesen. Nebenbei berichtigt: Die Falle ruht `damage` + 500 ms, die Engine hatte 400 (aus Dizgruntled).

### Schrittzeit (Karte 3537)

Die "rund 590 ms je Schritt" waren ein Mittel über die Richtungen. `Gruntz.exe` (statisch gelesen) führt die Lage als Kommazahl, Tempo Strecke durch `TimePerTile` (`FUN_00456f30`), und zeigt auf jeder bewegten Achse die um 0,5 Pixel in Laufrichtung verschobene, abgeschnittene Lage (`FUN_0045f1e0`, Tabelle aus `FUN_0045c970`). Der Schritt endet, sobald diese Lage auf der Kachelmitte steht; der nächste beginnt dort, der Überhang verfällt. Bei 600 ms sind das 590,6 ms mit einer Achse nach rechts oder unten und 571,9 ms nur nach links oder oben, dazu der Rest bis zum nächsten Bild. Gehen, Fahrt mit Spielzeug (`FUN_00451ad0`) und der Lauf mit gezündeter Bombe (`FUN_00452b40`) nutzen dieselbe Bewegung.

| Messung | nach rechts oder unten | nur nach links oder oben |
|---|---|---|
| 36 Aufnahmen der Stufe 3, Median je Richtung | 593 bis 597 ms | 575 bis 576 ms |
| Neue lange Wege in 12 und 08, je hin, zurück, hin (75 Schritte), Mittel je Weg | 593 bis 595 ms | 574 bis 577 ms |

Die Engine rechnet dieselbe Regel in ihrem 10-ms-Takt: 600 und 580 ms. Die langen Wege liegen damit 60 bis 85 ms über dem Original (mit 600 ms je Schritt wären es 80 bis 220 ms). Aufnahmen der langen Wege: `pwsh -File .local/orig-run/tools/lang.ps1 -Level 12,08`, Ablage `.local/orig-ref/laeufe/3537-lang-*`.

Rollkugeln, Küchenschleim und der Rückstoß haben eigenen Code in der Exe, siehe [Timing of three hazards](#timing-of-three-hazards-card-7640).

Nicht gemacht: der Vergleich für Werkzeuge. Beim Start steht nur in 19 ein eigener Grunt mit Handschuhen im Bild (in 29 einer mit Nerfgun, die nichts bricht oder gräbt), nirgends einer mit Schaufel.

**Werkzeug.** `tests/test_original_walk.cpp` meldet `walk_like_original` aus `.local/orig-ref/walk/<kennung>/` (`plan.txt`, `track.log`, `gueltig.txt`). Ziele wählen (nur fehlende): `GRUNTZ_WALK_PLAN=1 .local/bin/gruntz_test.exe .local/game original_walk`. Aufnehmen: `pwsh -File .local/orig-run/tools/laufen.ps1 [-Level 07,21]`. Die Ersatz-`MSS32.DLL` sucht dafür das Wertepaar der Grunt-Lage im Speicher der Kopie und liest die Fundstellen bei jedem Flip, nur lesend.

### Timing of three hazards (card 7640)

Rolling balls, kitchen slime and the knockback move with code of their own in `Gruntz.exe` 1.01. Measured on 2026-12-30 in the running original (1.01, hidden, about 5 to 10 ms per picture): after every update the place of each object and the level time were written down. Balls and slime come from levels 21 and 24 (24 s each). For the knockback a grunt in level 1 got the hit of a boxing glove through the function of the original (`0x00464580`, which calls `CGrunt::ApplyHit` `0x00459670`), once to each side, once diagonally and in the middle of a step. No engine value was changed, so before and after are the same.

| Hazard | Original | Engine | Difference | Source |
|---|---|---|---|---|
| Rolling ball, time per tile | `speed` plus the rest of the last picture: 202.9 (speed 200), 302.7 (300), 402.8 (400), 502.7 (500), 603.5 (600), 1001.7 (no speed, so 1000), 2102.7 ms (2100), means of 10 to 566 tiles | `speed` | 2 to 4 ms per tile, equal | recording, `RollingBall::Update` `0x004b0130` |
| Kitchen slime, time per tile | `speed`: 350.0 (350), 500.0 (500), 600.0 (600), 700.0 (700), 800.1 (800), 900.0 (900), 2000.5 ms (no speed, so 2000 from `ATTRIBUTEZ`) | `speed` | below 1 ms, equal | recording, `KitchenSlime::Update` `0x004b2c90` |
| Kitchen slime, one round | tiles times `speed`, at most 6 ms off in 139 rounds, no pause at the corners | tiles times `speed` | equal | recording, `KitchenSlime::NextTile` `0x004b3150` |
| Knockback, distance | 1 tile (32 pixels on each moved axis), in the middle of a step counted from the tile the step leads to | the same | equal | recording, `0x0045a0f1` |
| Knockback, duration | 148 to 151 ms, in the middle of a step 150 and 158 ms (`KnockBackTimePerTile` 150) | 150 ms | 2 ms, in the middle of a step up to 8 ms, equal | recording, speed set at `0x0045a8ef`, moved in `0x0045eba0` |
| Ball looks for a grunt to squash | in every picture | every 100 ms | up to 90 ms late, **different** | `0x004b0130` |
| Ball on a hold switch | down and up in the same picture | up after 100 ms | 100 ms, **different** | `0x004b0130` calls `0x0046c000`, then `0x0046d1d0` |
| Slime looks for a grunt to melt | in every picture | every 50 ms | up to 40 ms late, **different** | `0x004b2c90` |

At the end of a tile the slime takes everything it has gone too far into the next tile, the ball only whole pixels. That is why the ball loses about half a picture per tile and the slime nothing. In the middle of a step the original slides from the drawn place along the push (the other axis jumps), while the engine first jumps to the tile the step leads to; both arrive after 150 ms.

**The three differences stay for now.** The checks were changed to every step of 10 ms and tried, one hazard at a time, with the routes of the campaign. More than three routes broke each time. In all but one of them (level 23 with the slime) a grunt of the route dies; the assumption is that these grunts pass so close that only the late check spared them.

| Change | Levels whose route breaks |
|---|---|
| Ball checks every step, hold switch lets go at once | 9, 12, 16, 21, 23, 25, 28, 29, 31, 32 |
| Slime checks every step | 21, 22, 23, 24 |

Rain clouds (100 ms) and the lights of the UFO (50 ms) in `mover_tick` have the same kind of difference: the original checks them in every picture too (`PathHazard::Update` `0x004b4010`, `0x004b43e0`, read from the code, not recorded or tried).

## Regeln für Läufe mit dem Original

- Vorhandenes Gerüst unter `.local/orig-run/` benutzen (Anleitung in `.local/research/audit-original-lauf.md`): eigener unsichtbarer Desktop, kein Ton, Speichergrenze, höchstens eine Instanz.
- Bilder nie vom Bildschirm (kein `PrintWindow`, `BitBlt`, Bildschirmfoto), nur aus der Zeichenfläche des Spiels. Das erste Bild jedes Laufs wird automatisch geprüft (640x480, aus der Zeichenfläche, ein bekanntes Bild stimmt mit dem der Engine überein). Weicht es ab: Lauf abbrechen, Bilder nicht weiterverwenden, melden.
- Aufnahmen und Protokolle des Originals sind Spielmaterial und bleiben unter `.local/`.
- Effekte, die vom Versuchsaufbau kommen können (Fenster nie aktiv, zusätzlicher Warte-Hinweis, hervorgehobener erster Menüeintrag), werden keine Fehlerkarten.

## Versuchsaufbau (Karte 3521, 07.12.2026)

Die Maßstäbe oben sind unverändert. Dieser Abschnitt sagt, wie sie gemessen werden.

**Levelstart im Original.** Der Befehlsverteiler der Exe (0x486210) startet Level über `WM_COMMAND`: 0x814a bis 0x814d die Trainingslevel (intern Level 37 bis 40), 0x814e bis 0x816d die Level 1 bis 32. Der Runner schickt diesen Befehl aus dem Hauptmenü an das Spielfenster, also denselben Weg wie die Stufenwahl, ohne gesperrte Einträge. Belegt an den Ladebildschirmen von Level 1, Training 1 und Level 13.

**Torprüfung.** Das erste Bild jedes Laufs muss 640x480 sein und zu mindestens 99 % mit einem der Titelbilder `STATEZ/ATTRACT/SCREENZ/TITLEn.PCX` aus den Spieldaten übereinstimmen (auf RGB565 gerundet). Der Runner prüft das selbst und beendet das Spiel sonst sofort.

**Eingaben und Bilder.** Klick auf den Titel, Levelbefehl, Klick auf den wartenden Ladebildschirm, 12 Bilder am Flip-Zähler (5 bis 800 Flips danach), Klick auf den Hinweis im Level, 3 Bilder 900 bis 1300 Flips danach. Der Mauszeiger steht im leeren Kartenloch der Seitenleiste bei (560, 60).

**Auslegung "Startbild".** Verglichen wird der Zustand vor dem Auftritt der Gruntz: im Original zwischen dem Klick auf den Ladebildschirm und dem Klick auf den Hinweis, in der Engine nach 3 Schritten zu 16 ms. Beide zeigen dann noch keine Gruntz; deren Auftritt ist nicht Teil der Zahl. Der Test gibt für den Zustand mit Gruntz zur Auskunft einen zweiten Wert aus.

**Ausgeblendet** werden die Pixel, die sich zwischen den ruhigen Aufnahmen des Originals ändern, und ein Kasten von 40x40 Pixeln um den Mauszeiger. Aufnahmen, auf denen gerade der blinkende Hinweis "Click a mouse button ..." steht, zählen nicht (erkannt an rund 5000 gelben Pixeln gegenüber 0 bis 15 ohne ihn).

**Ton als Daten.** Die Ersatz-`DSOUND.dll` ist jetzt ein Tongerät, das nur Buch führt: Es spielt nichts ab, lädt kein System-DirectSound und schreibt zu jedem Play und Stop die Prüfsumme des Pufferinhalts auf. Die Ersatz-`MSS32.DLL` schreibt zu jedem Musikstück die Prüfsumme der XMI-Daten auf. Der Test rechnet dieselben Prüfsummen für das, was die Engine über eine aufzeichnende `SoundSink` anfordert. Verglichen werden:
- Intro (erstes gestartetes Stück) und Thema (erstes Stück auf Endlosschleife),
- Dauergeräusche: die Schleifen, die vom Laden des Levels bis zum ersten Musikstück laufen.

Das Original startet die Musik erst mit dem Klick, mit dem die Gruntz erscheinen. Der Wechsel zum Thema kam in den Läufen rund 8 s später (Zeitgeber 8000 in `FUN_004d60e0`); weil die Ersatz-DLL immer "spielt noch" meldet, ist nicht belegt, dass das echte Spiel nicht schon am Ende des Intros wechselt (Annahme).

**Werkzeug.** `tests/test_original.cpp` liest `.local/orig-ref/level/<kennung>/` (T1 bis T4, 01 bis 32) neben den Spieldaten und meldet `same_as_original`. Ohne den Ordner wird der Fall übersprungen und `tools/progress.py` behält die zuletzt aufgezeichnete Zahl. Gegenüberstellungen (Original, Engine, Abweichungen) mit `GRUNTZ_ORIGINAL_BILDER=1`:

```
GRUNTZ_BACKGROUND=1 GRUNTZ_ORIGINAL_BILDER=1 .local/bin/gruntz_test.exe .local/game original
```

Aufnehmen (nur lokal, Spielmaterial): `pwsh -File .local/orig-run/tools/aufnehmen.ps1 [-Level T1,13]`. Läufe nacheinander, nie gleichzeitig mit den Tests der Engine.

## Stand 10.12.2026: 36 von 36

Startbild und Ton in allen 36 Leveln gleich. Zwei Änderungen gegenüber dem Stand vom 07.12.2026 darunter:

- **Wandernde Flächen im selben Zeitpunkt.** Wo mehr als 15 % ausgeblendet wären, sucht der Test zu jeder Aufnahme das Bild der Engine (bis 20 s nach Levelstart), das auf den ausgeblendeten Pixeln am besten passt. Ein Pixel zählt nur dann wieder mit, wenn es in jeder Aufnahme passt. Die Maske wird so nur kleiner, Pixel außerhalb der Maske werden weiter am Startbild gemessen. Die Zeitpunkte der Aufnahmen werden einzeln gesucht, nicht auf ihre Reihenfolge geprüft. Damit zählen 15, 17 und 18 (ausgeblendet 1,1 bis 4,6 %).
- **Schatten der Regenwolke** (Level 28). Das Original dunkelt den Grund ab (statisch gelesen: Zeichenmodus 7 mit der Tabelle aus `FUN_0054f5f0` für die Farbe 0x202020): je Farbanteil auf 4 Bit, davon `(15 - Stufe) / 15`, mal 16, dazu `Stufe * 32 / 15`, mit Stufe = Farbindex des Lichtbilds / 16. Die Engine legte Schwarz darüber, an derselben Stelle (16,56,0) statt (33,65,16). Jetzt passen 28 mit 99,85 % bei 9,3 % ausgeblendet.

## Stand 07.12.2026: 32 von 36

Startbild gleich in 32, Ton gleich in 36 Leveln. Alle 36 Aufnahmen mit erstem Bild 1,0000 gegen das Titelbild, ohne Verstoß des Wächters. Sie liefen bei schlafendem Bildschirm (dgVoodoo rechnet mit WARP auf der CPU).

Beim ersten Vergleich waren es 8 von 36. Behoben, je mit Test:

| Ursache | betraf |
|---|---|
| Musikwahl vertauscht: Das Original nimmt `(Levelnummer + 1) % 2` (`FUN_004da230`), Training als 37 bis 40 | alle 36 |
| Reiter der Seitenleiste 1 Pixel zu tief | alle 36 |
| Warpstein-Teile 1 bis 3 um 1 bis 3 Pixel versetzt; im Training fehlten sie | Stage 2 bis 4 |
| Dauerschleifen mit Rechteck liefen immer statt nur bei Spielfeldmitte im Rechteck (durch Scrollen in Level 3 nachgeprüft) | T1, 03, 04, 09, 12, 17 bis 19, 21 bis 26, 29, 31 |
| `AREA6LOOP` auf `AMBIENT6LOOP` umgelenkt, das Original bleibt still | 24 |
| Pfützenfarbe aus dem falschen WWD-Feld und in falscher Farbreihenfolge | Level mit Pfützen im Bild |
| Fort und Warlord neben der Kachelmitte | T4, 13, und jedes Fort abseits des Startbilds |
| Ebene "Back" hing an der Kamera statt eigen zu ziehen, Startlage falsch (Karte 3527) | 13 bis 20, 29 bis 32 |
| Pfützen, Pickups, Hilfebücher und Wurmlöcher an der Stelle aus dem WWD gezeichnet, das Original zeichnet sie auf der Kachelmitte (Karte 3529; Beispiel: zwei Pfützen in 15 um 5 und 11 Pixel daneben) | alle Level |
| Scheinwerfer begannen rechts ihrer Mitte statt links (Karte 3530) | 17, 19, 20 |

Das vierte Warpstein-Teil ist beim Levelstart nie zu sehen, seine Lage ist ungeprüft.

### Damals offen

15, 17 und 18 (ziehender Hintergrund) und 28 (ziehende Wolkenschatten) lagen über der Grenze von 15 % ausgeblendet. Gelöst, siehe Stand oben.

## Lage der Objekte (Karte 3529)

Das WWD nennt für fast jedes Objekt mit Spiellogik eine Stelle neben der Kachelmitte. Geprüft wurde an den Startbildern, wie viele Pixel um jedes solche Objekt abweichen, vorher und nachdem die Engine es auf der Mitte zeichnet:

| Logik | in Startbildern | abweichende Pixel vorher | nachher |
|---|---|---|---|
| GruntPuddle | 9 | 3917 | 0 |
| InGameIcon (Pickups) | 55 | 3179 | 565 |
| InGameText (Hilfebücher) | 25 | 1678 | 371 |
| Teleporter (Wurmlöcher) | 6 | 253 | 73 |
| FortressFlag (Gegenprobe) | 5 | 48 | 3087 auf der Mitte, bleibt also an der WWD-Stelle |

7 der 55 Pickups wichen danach um 2 bis 17 Pixel mehr ab als vorher (T2, 02, 10, 17 zweimal, 23, 31). Ursache (Karte 3538): die Phase der Animation, nicht die Lage. Bei sechs davon (T2, 02, 17 zweimal, 23, 31) gibt es für jede der ersten sechs Aufnahmen einen Zeitpunkt der Engine, an dem der Ausschnitt von 36x36 Pixeln ohne einen abweichenden Pixel passt, für die erste 112 ms nach dem Levelstart. Beim siebten, dem Buchstaben A in 10, passen die ersten beiden Aufnahmen ohne abweichenden Pixel (1,6 und 3,2 s nach dem Start), spätere teils nicht (bis 593 Pixel, Grund unten). Der Vergleich zeichnet die Engine nach 48 ms und blendet nur aus, was sich zwischen den Aufnahmen des Originals ändert. Nichts an der Engine geändert. Außerhalb der sieben passen auch SECRETW in 01, SECRETP in 04, das Bigwheel in 10, die Handschuhe in 14 und die Keule in 04 nicht in jeder Aufnahme (geklärt, siehe "Pickups that did not fit" unten). Candy liegt ebenfalls frei. Für CheckpointTrigger, GruntCreationPoint, ToobSpikez und ObjectDropper zeigt kein Startbild ein Objekt; Dizgruntled setzt auch sie auf die Mitte, hier unverändert und ungeprüft.

### Pickups that did not fit (card 3554)

Two causes, found by searching the best matching engine frame for each of the twelve recordings per pickup (36x36 pixels):

- **The prompt "Click a mouse button ..." covers them.** It blinks at y 200 to 265 of the picture. Bigwheel and the letter A in 10, gauntlets in 14, club and SECRETP in 04 differ only by its yellow letters and their shadow. Not an error of the engine.
- **Gold glitter over the WARP letters.** The engine drew `GLITTERGOLD` (from Dizgruntled), the original draws none: no recording of 01, 04 and 10 shows any, and the pickup constructor (`0x00495a30`) creates only green and red glitter. Removed. The remaining 13 to 80 pixels in 01, 04 and 10 were this glitter.

## Scheinwerfer (Karte 3530)

Gemessen an den Aufnahmen von 17 (Schwerpunkt des Lichts in 15 Bildern über 13 s): Mittelpunkt auf der Kachelmitte, Radius `smarts` Kacheln (96 und 64 Pixel), `direction` 1 im Uhrzeigersinn, 0 dagegen, ein Umlauf in 2 * `damage` ms (8 s, rund 45 Grad je Sekunde). Das hatte die Engine schon. Beim Levelstart stehen beide Lichter links der Mitte (180 Grad), auch in einem zweiten Lauf mit 5 s längerem Warten auf dem Ladebildschirm (der gemessene Schwerpunkt eines Lichts war dort gestört, im Bild steht es links); die Engine begann nach Dizgruntled rechts. Die Dateien nennen in 19 drei und in 20 einen weiteren Scheinwerfer; die sind nicht aufgenommen.

## Mischfarbe der Scheinwerfer (Karte 3538)

Das Original legt keine Farbe über den Grund, es hellt ihn auf (statisch gelesen): Zeichenmodus 7 (`FUN_0054a4e0`) nimmt je Pixel die Stufe `Farbindex des Lichtbilds / 16` und schlägt den Grund in einer Tabelle nach. Für `powerup` 0, also jeden Scheinwerfer der Kampagne und die zwei Lichter des UFOs (`FUN_004b4a80`), rechnet sie je Farbanteil `min((Anteil auf 4 Bit * 16 + 8) * (1 + 2 * 16 * Stufe / 255), 255)` (`FUN_0054f360`, Aufbau in `FUN_0049d9f0`). Geprüft an den Aufnahmen von 17: Unter beiden Lichtern sind alle 1492 Pixel nach der Rundung auf RGB565 gleich, mit der alten Überblendung (`#FF6666`, 60 %, aus Dizgruntled) lagen 6 bis 10 % innerhalb von 8 Stufen. Die Lichter liegen über allem (z 850000, Gruntz bei y + 100000).

**UFO (card 3554).** The recordings of 31 show one with both lights. Laid over the empty ground of a later recording, each light matches in all 1492 pixels. The UFO itself is half transparent (draw mode 8, level 0x80, `FUN_004b4a80`): at 50 % and with 5 bit per channel no pixel is off by more than 8, at the former 60 % (Dizgruntled) about 60 % of them are. The engine blends with 8 bit per channel, which leaves 14 % of the UFO pixels slightly over that limit. Read from the code (`FUN_004b11f0`, `FUN_004b1ae0`): the lights start 64 pixels to the left and right, always turn counterclockwise and need 2 * `faceDir` ms per turn (3000 if 0). The recordings show the same direction.

Dieselbe Funktion baut farbige Tabellen für andere `powerup`-Werte und eine dunkle, mit der die Regenwolke gezeichnet wird (seit dem 10.12.2026 umgesetzt, siehe Stand oben). Die farbigen kommen in der Kampagne nicht vor.

## Who the lights hit (card 5731)

Spot lights and the two lights of a UFO are the same object in the original and share one rule. Read from the code, not tested on the running original (`SpotLight::Update` 0x004b1ae0, `FindHitGrunt` 0x00475b30, `FUN_004b1ed0`).

- **Area:** light and grunt are squares of 7 pixels to each side, a hit needs at most 14 pixels per axis. No circle.
- **Who:** only the first grunt the search finds counts, column by column from the left. In game mode 1 (assumed: single player) it has to be team 0. State 0x38 is invulnerability (`InvulnerabilityTime`, 0x0044dc20), such a grunt is not hit. If the first one is spared, a second one under the light is spared too. Dying, arriving and leaving gruntz are skipped (`+0x1fc` is 0).
- **After a hit** the light jumps onto the grunt and waits until the place of the grunt in the team list is empty. A singing grunt (KAROKE) keeps it until the end of the animation, 13650 ms in the engine, and the spot light goes on from the angle where it stopped. A melting grunt (MELT) gives it up at once (0x00460020) and the circle of a UFO light runs on while it waits, so that light only shows on the grunt for a moment.

Not taken over: the original checks every frame (engine: every 100 ms, UFO 50 ms), and it puts the singing grunt onto the centre of its tile (`FUN_00451680`). A UFO light plays `UFOHAZARDLASER1` or `2` on a hit (card 5740); the engine alternates by the clock instead of drawing, so the random numbers of the rules stay untouched.

Tests: `feature_spotlight_square_hit`, `feature_ufo_square_hit`, `feature_lights_spare_foes_and_invulnerable`, `feature_spotlight_stays_on_grunt`, `feature_ufo_light_moves_on`.

## Who the rain cloud and the kitchen slime hit (card 5740)

Both use the search of the lights (`FindHitGrunt` 0x00475b30). Read from the code, not tested on the running original.

| | Rain cloud | Kitchen slime |
|---|---|---|
| Code | `PathHazard::Update` 0x004b4010 on the way, `RainCloud::Strike` 0x004b43e0 while it waits, same check in both | `KitchenSlime::Update` 0x004b2c90 |
| Area | half the picture less 7 pixels, plus 7 of the grunt: 42 per axis (assumed: meaning of the picture fields) | no area of its own, so 14 per axis |
| Who | first grunt found, not invulnerable, in game mode 1 (assumed: single player) only team 0 | first grunt found, not invulnerable, **every team in every mode** |
| Hit | ELECTROCUTE and `CLOUDHAZARDKILL` if the cloud is in view (0x004b4630) | MELT |

As with the lights, a spared first grunt also covers a second one behind it, and two gruntz under the cloud die one after the other. Easy Mode switches both off.

Not taken over: the original checks every frame (engine: cloud every 100 ms, slime 50 ms), and it plays the cloud sound at full volume in view and not at all outside, the engine fades it with the distance.

Tests: `feature_cloud_and_slime_spare_invulnerable`, `feature_cloud_hits_first_grunt_only`, `feature_kitchen_slime_reach_and_teams`, `feature_ufo_and_cloud_hit_sound`.

## Flash and move sound of the rain cloud, turn of the kitchen slime (card 5871)

Read from the code and the game data, not tested on the running original.

- **Flash:** a hit (0x004b4630) starts `RainCloudFlashTime`, 2000 ms. Until then the cloud is drawn with the table of the spot lights (brightening) instead of its own (darkening) in the first half of a clock of 200 ms that all clouds share (0x004b4340, 0x004b43e0, tables from 0x0049d9f0). A new hit starts the time again. A cloud that waits at a point stops flashing when it moves on.
- **Move sound:** the exe never asks for `CLOUDHAZARDMOVE` by name. It is the event of `AREA7/ANIZ/RAINCLOUD.ANI`, one picture of 5000 ms, so every cloud asks for it every 5 s while it is in view. The sound has a minimum interval of 10 s for all clouds together, `CLOUDHAZARDKILL` one of 3 s (0x004dc090). The engine plays the ANI the same way, `sound_min_interval_ms` holds the two intervals.
- **Kitchen slime:** 0x004b3150 takes the next tile in its direction and turns at the edge of the rectangle and at blocked tiles (flags 0x939 and 2). None of the 73 slimes in levels 21 to 24 has a blocked tile on its way, nor the 2 on the Battlez map Countertop Catastrophiez, and no tile there takes a brick. Followed for 200 tiles each, the rule of the original and `slime_target` give the same way for all of them. So the turn at blocked tiles is **not built**; only a custom level could show the difference.

Not taken over: the volume. The original plays both sounds at full volume in view, the engine fades them with the distance.

Tests: `feature_cloud_flash`, `feature_cloud_flash_ends_with_wait`, `feature_cloud_move_sound_and_flash`.

## Sound of plane and bird, minimum intervals (card 5911)

Read from the code and the game data, not tested on the running original.

- **Droppers use their ANI:** the constructor (0x004c5b37) gives the object `LEVEL_OBJECTDROPPER` as animation, `ObjectDropper::Update` (0x004c6310) advances it every frame. `AREA4/ANIZ/OBJECTDROPPER.ANI` is one picture of 5000 ms with `LEVEL_PLANEHAZARDFLY`, the one of area 3 one picture of 3000 ms with `LEVEL_BIRDHAZARDFLY1` to `3` and three times `LEVEL_SOUND`.
- **Which one plays:** 0x0055c640 starts the sound of a picture only while the object is in view (flag 0x2000000, set at 0x004c5b73). Of several names it takes a random one. `AREA3/SOUNDZ/SOUND.WAV` is an empty sound, so the bird calls in half of its passes.
- **Minimum intervals:** `SetSoundIntervals` (0x004dc090) holds 31 sounds, from 100 ms (`PYRAMIDMOVE`, bridges, traps) over 1000 ms (`TELEPORTEROPEN`) to 10 s (`CLOUDHAZARDMOVE`). They are all in `kSoundIntervals`. `DEATHZUNFREEZE1A` stands there twice and `DEATHZUNFREEZE2A` never, taken over as it is.
- **Start of the pass:** for the plane, pass and interval are both 5000 ms. The original starts the next pass only when the old one is over, so the interval has always passed. The engine reads the pass from the level time and therefore counts the interval from the start of the pass, otherwise the uneven length of the frames would drop starts at random.

Tests: `feature_dropper_sound`, `audio_sound_intervals`.

## Die Ebene "Back" (Karte 3527)

Level mit einer zweiten Ebene namens "Back": 13 bis 20 (Gebiete 4 und 5), 29 bis 32 (Gebiet 8) und die Battlez-Karten Casino Conflictz, Flying Fiascoz und Star Warz. Die WWD-Felder nennen 100 % Kamerabewegung; die Exe überschreibt das (`FUN_004ebea0`, statisch gelesen, die Ebene sucht sie unter dem Namen `BACK`). Umgesetzt in `engine/scene/back_scroll.h`.

- Eigenbewegung aus ATTRIBUTEZ `[BackPlane]`: alle 60 ms (`ScrollTime`) 1 Pixel nach links (`ScrollDistX`), senkrecht nichts (`ScrollDistY` 0). Versäumte Schritte werden nicht nachgeholt, mit dem Bildtakt kommen deshalb weniger als 16,7 Pixel je Sekunde heraus (Original im Versuchsaufbau rund 16).
- Kamera: im Bild, in dem ein Schritt fällig ist, dazu ein Zwanzigstel der Kamerabewegung dieses einen Bilds, abgeschnitten wie `__ftol`. Die Bewegung der Bilder dazwischen geht verloren. Beim Scrollen steht der Hintergrund also fast am Bildschirm.
- Startlage: Startpunkt der WWD plus ein Zwanzigstel der Kameramitte am Start (die darf im Original bis 160 Pixel an den linken und rechten Rand, bei 640x480 mit Seitenleiste). Belegt an den Aufnahmen: In 13 bis 18, 20, 29, 31 und 32 liegt das Muster in beiden Richtungen genau dort (das Muster wiederholt sich alle 256 Pixel; 19 und 30 zeigen beim Start keinen Hintergrund).

Nicht umgesetzt oder ungeprüft:

- Die Exe setzt die gemerkte Kameramitte nie zurück. Nach einem Levelwechsel oder Laden rechnet sie vom letzten Stand aus; hier beginnt jedes Level wie im frisch gestarteten Spiel. Das verschiebt nur das Muster.
- Die Exe rechnet je gezeichnetem Bild, die Engine je Spielschritt.
- Ob der Hintergrund im Original in der Pause weiterzieht, ist nicht geprüft. Hier steht er mit der Levelzeit.
- Kameraabhängigkeit nur aus der Exe, keine Aufnahme mit bewegter Kamera. Battlez-Karten nicht aufgenommen.

### Vom Versuchsaufbau oder ungeprüft, keine Fehler

- Im Level steht nach dem Ladebildschirm noch einmal "Click a mouse button ..." (blinkend), erst danach kommen Gruntz und Musik. Die Engine startet beides sofort. Ob das am nie aktiven Fenster liegt, ist offen.
- Der zweite Wert "mit Gruntz" im Testprotokoll ist zeitlich nicht abgeglichen (Engine 9 s, Original rund 17 s nach Levelstart). In den meisten Leveln stimmen trotzdem über 99 %, also stehen die eigenen Gruntz an derselben Stelle. In den Trainingsleveln liegt dort die Tafel mit dem Hilfetext.
- Die Pfeiltasten haben die Kamera des Originals im Versuchsaufbau nicht bewegt (Maus am Bildrand schon); nicht als Befund gewertet.
- Eigene Level und Battlez-Karten haben in der Engine die Musik der ersten Stufe ihres Gebiets, seit der Korrektur also `INTRO0` statt `INTRO1`. Die Exe wählt dort anscheinend zufällig (`FUN_004da230`); nicht geprüft.
- Stufe 4 (Endwerte) ist nicht begonnen.
