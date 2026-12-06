# Entscheidungen ohne Rückfrage

Entscheidungen, die beim Bauen selbst getroffen wurden, mit Begründung. Neueste oben. Wer eine anders haben will, ändert sie; sie sind alle umkehrbar.

## Nacht vom 06. auf den 07.12.2026

| Entscheidung | Begründung |
|---|---|
| Die Farben der Übersichtskarte rechnet die Engine beim Spielen aus der `Gruntz.exe` des Spielers nach, ohne Farbtabelle im Repo (Entscheidung Projektinhaber) | Die Werte sind Originaldaten, das Repo ist öffentlich. Der Branch `keep/minimap-farben` bleibt lokal als Testreferenz |
| Solange ein Grunt gebacken ist, schickt ein Linksklick niemanden auf den eigenen Erschaffungspunkt | Der Doppelklick setzt den Grunt dort ab; sonst zerquetscht er den, der gerade dorthin geschickt wurde. Der Rechtsklick läuft weiterhin hin |
| Linksklick mit der Hand lässt die gewählten Gruntz laufen | Die Spielhilfe nennt fürs Laufen nur die rechte Taste, der Klick mit der Hand tut im Original sonst nichts Erkennbares. Vermutet |
| Im Zeitraffer (`-speed` über 1) ist das Spiel stumm | Ton läuft nicht schneller mit; stumm ist einfacher und sicherer als nachträglich auszurichten |
| Der Warpstein-Träger nimmt kein Werkzeug auf | Sonst wäre der Stein weg und das Level unlösbar. Die Hilfe sagt, er könne ihn nur tragen. Vermutet |
| Release v0.2.0 erst nach der Maus-Karte | Davor zündete ein Linksklick auf Boden die Bombe des eigenen Grunts |

## Offen, braucht ein Ja

- `CLAUDE.md` sagt "kein Code aus der Original-Exe". Ins Repo kommt keiner, aber die Engine rechnet jetzt zur Laufzeit Funktionen der Exe des Spielers nach (Kartenfarben). Soll der Satz das ausdrücklich erlauben?
