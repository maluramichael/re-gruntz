# Entscheidungen ohne Rückfrage

Entscheidungen, die beim Bauen selbst getroffen wurden, mit Begründung. Neueste oben. Wer eine anders haben will, ändert sie; sie sind alle umkehrbar.

## Nacht vom 06. auf den 07.12.2026

| Entscheidung | Begründung |
|---|---|
| Die Übersichtskarte zeigt vorerst die mittlere Kachelfarbe statt der Originalfarben | Projektinhaber hat "beim Start berechnen" gewählt. v0.2.0 hat dafür die Farbfunktionen der Spieler-Exe in einem kleinen x86-Interpreter ablaufen lassen. Das ist Ausführen von Exe-Code und widerspricht `CLAUDE.md`; reines Auslesen der Werte reicht nicht (Karte 3493). Bis zu einer Entscheidung ist der Interpreter entfernt, ein `git revert` holt ihn zurück. Der Branch `keep/minimap-farben` bleibt lokal |
| Solange ein Grunt gebacken ist, schickt ein Linksklick niemanden auf den eigenen Erschaffungspunkt | Der Doppelklick setzt den Grunt dort ab; sonst zerquetscht er den, der gerade dorthin geschickt wurde. Der Rechtsklick läuft weiterhin hin |
| Linksklick mit der Hand lässt die gewählten Gruntz laufen | Die Spielhilfe nennt fürs Laufen nur die rechte Taste, der Klick mit der Hand tut im Original sonst nichts Erkennbares. Vermutet |
| Im Zeitraffer (`-speed` über 1) ist das Spiel stumm | Ton läuft nicht schneller mit; stumm ist einfacher und sicherer als nachträglich auszurichten |
| Der Warpstein-Träger nimmt kein Werkzeug auf | Sonst wäre der Stein weg und das Level unlösbar. Die Hilfe sagt, er könne ihn nur tragen. Vermutet |
| Release v0.2.0 erst nach der Maus-Karte | Davor zündete ein Linksklick auf Boden die Bombe des eigenen Grunts |

## Offen, braucht eine Entscheidung

Originalfarben der Übersichtskarte, drei Wege:

1. Positionstabelle im Repo: an welchen Stellen der Exe 1.01 die Konstanten liegen und welche Farbe in welchen Kachelbereich gehört. Nichts wird ausgeführt, keine Farbwerte im Repo, aber eine verdichtete Beschreibung der acht Originalfunktionen. Passt nur zu diesem Build.
2. Interpreter zurückholen und `CLAUDE.md` ausdrücklich erlauben, dass die Engine Funktionen der Spieler-Exe nachrechnet.
3. Bei der mittleren Kachelfarbe bleiben (heutiger Stand).
