# Vergleich mit dem Original, Level für Level

Ziel: jedes Level der Kampagne (Training 1 bis 4, Level 1 bis 32) gegen das laufende Original halten. Diese Maßstäbe stehen seit dem 07.12.2026 fest, vor dem ersten Lauf. Sie werden nicht gelockert, um die Zahl zu heben; eine Änderung steht mit Begründung hier und im Commit.

## Was "gleich dem Original" heißt

Ein Level zählt, wenn beide Punkte gelten:

1. **Startbild.** Das Bild der Engine beim Levelstart, auf 16 Bit (RGB565) gerundet wie die Ausgabe des Originals, stimmt in mindestens 99,0 % der verglichenen Pixel mit der Aufnahme des Originals überein (Abstand je Farbanteil höchstens 8 Stufen). Ausgeblendet werden dürfen nur Mauszeiger und laufende Animationen, zusammen höchstens 15 % des Bilds.
2. **Ton beim Start.** Musikstück und Dauergeräusche, die das Original beim Levelstart anfordert, sind dieselben wie in der Engine. Verglichen werden die angeforderten Namen, abgespielt wird nichts.

Die Zahl heißt deshalb "gleich dem Original (Startbild und Ton beim Start)". Sie sagt nichts über Spielablauf und Rätsel.

## Weitere Stufen, nicht in der Zahl

- **Kurze Anfänge:** Grunt wählen und zu einer Kachel schicken, bevor ein Gegner eingreift. Verglichen werden erreichte Kachel und Zeit mit Toleranz, nicht Pixel. Das Original hat eigenen Zufall und läuft nach der Uhr.
- **Endwerte:** Zeit und Beute am Levelende nur dort, wo eine echte Befehlsfolge zur Lösung vorliegt (Level 1, Test `game_win_level1`). Das Original lässt sich nicht per Autopilot lösen; alle anderen Level gelten hier als nicht vergleichbar.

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

## Stand 07.12.2026: 31 von 36

Startbild gleich in 31, Ton gleich in 36 Leveln. Alle 36 Aufnahmen mit erstem Bild 1,0000 gegen das Titelbild, ohne Verstoß des Wächters. Sie liefen bei schlafendem Bildschirm (dgVoodoo rechnet mit WARP auf der CPU).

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

Das vierte Warpstein-Teil ist beim Levelstart nie zu sehen, seine Lage ist ungeprüft.

### Offen

| Ursache | Level | Zahlen |
|---|---|---|
| Die Hintergrundebene zieht im Original bei stehender Kamera nach links (rund 16 Pixel je Sekunde, in 13 und 18 durch reine Verschiebung deckungsgleich); die Engine bewegt sie nur mit der Kamera. Die Startlage passt auch nicht; ob das nur die Phase der Eigenbewegung ist: offen | 13, 15, 17, 18 | 13: 98,85 %. 15, 17, 18: über 15 % ausgeblendet |
| Nur das Verfahren: Ziehende Wolkenschatten bedecken mehr als 15 % des Bilds. Die Engine bewegt sie gleich (rund 60 Pixel je Sekunde), 99,82 % der übrigen Pixel stimmen | 28 | 21,3 % ausgeblendet |

**Level 14 zählt, obwohl derselbe Hintergrundfehler dort vorliegt:** Die bewegte Fläche (14,2 %, davon 12,0 % in der Engine still) liegt knapp unter der Grenze und wird deshalb nicht verglichen.

Mit den jetzigen Regeln sind höchstens 32 von 36 erreichbar: Die Maske kommt aus den Bildern des Originals, 15, 17, 18 und 28 bleiben also über 15 %, auch bei richtiger Engine. Nur 13 kann noch dazukommen. Möglich wäre, wandernde Flächen im selben Zeitpunkt zu vergleichen statt auszublenden; das wäre strenger, nicht lockerer, und ist offen.

### Vom Versuchsaufbau oder ungeprüft, keine Fehler

- Im Level steht nach dem Ladebildschirm noch einmal "Click a mouse button ..." (blinkend), erst danach kommen Gruntz und Musik. Die Engine startet beides sofort. Ob das am nie aktiven Fenster liegt, ist offen.
- Der zweite Wert "mit Gruntz" im Testprotokoll ist zeitlich nicht abgeglichen (Engine 9 s, Original rund 17 s nach Levelstart). In den meisten Leveln stimmen trotzdem über 99 %, also stehen die eigenen Gruntz an derselben Stelle. In den Trainingsleveln liegt dort die Tafel mit dem Hilfetext.
- Die Pfeiltasten haben die Kamera des Originals im Versuchsaufbau nicht bewegt (Maus am Bildrand schon); nicht als Befund gewertet.
- Eigene Level und Battlez-Karten haben in der Engine die Musik der ersten Stufe ihres Gebiets, seit der Korrektur also `INTRO0` statt `INTRO1`. Die Exe wählt dort anscheinend zufällig (`FUN_004da230`); nicht geprüft.
- Stufe 3 (kurze Anfänge) und Stufe 4 (Endwerte) sind nicht begonnen.
