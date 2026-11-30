# re-gruntz

Eigene Engine für Gruntz (Monolith Productions, 1999) in C++ für Windows XP. Sie liest die Spieldaten einer gekauften Installation (`GRUNTZ.REZ`, `GRUNTZ.ZZZ`, `GRUNTZ.VRZ`) und baut das Spiel nach, ohne Code aus der Original-Exe.

Privat. Keine Spieldateien, keine Exe im Repo. Plan, Quellen und Stand: `docs/xp-build.md` (Karte #3254, Board "RE Gruntz").

```
pwsh -File tools/fetch-game.ps1     # Spieldaten von Server nach .local/game
pwsh -File tools/build.ps1          # bauen und testen
.local/bin/gruntz.exe -data .local/game -level 1
pwsh -File tools/run-XP-Testrechner.ps1      # Abnahme auf XP-Testrechner (XP)
```
