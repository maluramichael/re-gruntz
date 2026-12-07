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
