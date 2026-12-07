# Durchspielen mit Spielerbefehlen (Karte 3544)

Ein Test spielt die Kampagne so, wie es ein Spieler könnte: Hauptmenü, Einzelspieler, Training 1 bis 4, Level 1 bis 32 über Bootybildschirm und Gebietsseiten, nach Level 32 der Abspann. Kopflos, ohne Ton, in festen Zeitschritten, mit den Original-Spieldaten. Der Weg je Level steht in [loesungsweg.md](loesungsweg.md).

Niemand schummelt: Der Läufer liest den Spielzustand und ändert ihn nur über Mausklicks in den Menüs, die Befehle eines Spielers im Level und die Knöpfe Save Game und Load Game. Der Test `playthrough_uses_only_player_commands` durchsucht `tests/test_playthrough.cpp` und `tests/playthrough/route.h` nach verbotenen Aufrufen (`place_grunt`, `give_tool`, `set_tile`, `teleport`, Wiederherstellen und andere) und läuft auch ohne Spieldaten.

Der ältere Test `flow_autopilot_campaign` zählt nicht: Er schenkt einem Grunt den Warpstein und setzt ihn ans Fort. Er ist eine Ladeprüfung.

## Aufruf

```
pwsh -File tools/build.ps1 -NoTest
$env:GRUNTZ_BACKGROUND='1'
.local/bin/gruntz_test.exe .local/game playthrough_campaign
```

| Variable | Wirkung |
|---|---|
| `GRUNTZ_PLAY_FROM`, `GRUNTZ_PLAY_TO` | Teilstrecke, Werte `T1` bis `T4` und `1` bis `32`. Ein Teillauf meldet keine Fortschrittszahl |
| `GRUNTZ_PLAY_ROUTES` | Routen aus einem anderen Ordner lesen |

## Ablauf

- Je Level eine Datei `tests/playthrough/NN_name.route`, zur Laufzeit gelesen. Eine Änderung braucht keinen Neubau. Die Befehle stehen am Anfang von `tests/playthrough/route.h`.
- Befehle gehen über dieselben Funktionen, die ein Klick im Spiel aufruft. Werkzeug und Spielzeug nur dort, wo der Mauszeiger es anbietet (`Game::can_act`). Chips der Grunt-Maschine erst, wenn sie auf ihrem Platz liegen.
- Hilfebücher halten das Spiel an, der Läufer klickt sie weg.
- Vor dem letzten Befehl eines Levels wird gespeichert und sofort geladen. Stimmen Levelzeit und Prüfsumme nicht, ist das Level durchgefallen. Ein Spielstand ist Level plus Befehlsliste, die gleiche Prüfsumme belegt also auch, dass nichts außer den Befehlen den Zustand geändert hat. Nach dem Sieg gibt es kein Level mehr zu speichern; den Fortschritt (freigeschaltete Level) schreibt das Spiel dann selbst.
- Hängt eine Route, gibt der Läufer Gruntz, Gegenstände, Grunt-Maschine, Brunnen und Fort aus.
- Fehlt eine Route oder scheitert sie, beginnt das nächste Level direkt (wie `-level`). Dort ist die Kette ab dem Hauptmenü unterbrochen, der Läufer sagt es je Level. Ein Level mit Route, das nicht gewonnen wird, lässt den Test fehlschlagen; ein Level ohne Route nicht.

## Zahl

`autopilot_levels` = Level, die in diesem Lauf mit Spielerbefehlen von ihrer Startlage bis zum Sieg gewonnen wurden, direkt gestartete eingeschlossen.

## Wegsucher

Die Routen hat `tools/route/search.cpp` gefunden. Er probiert die Befehle eines Spielers durch, auf Kopien des Spielstands, wie jemand, der speichert, probiert und neu lädt. Heraus kommt eine Befehlsliste ab dem Levelstart. Ob sie gilt, entscheidet allein der Läufer, der keine Kopien kennt. Der Wegsucher ist nicht Teil des normalen Builds:

```
cmake -S tools/route -B .local/build-route -A x64
cmake --build .local/build-route --config Release
.local/build-route/Release/route_search.exe .local/game 5 -out .local/routes/5.route -seconds 150
.local/build-route/Release/route_dump.exe .local/game 5 -text          # Karte, Schalter, Hilfetexte
.local/build-route/Release/route_search.exe .local/game 5 -explain tests/playthrough/09_level05.route
```

Das belegt "gewinnbar", nicht "so spielt man es": Die Wege enthalten Umwege und unnötige Befehle. Nach Änderungen an Regeln, KI oder Zeiten kann eine Route brechen, dann neu suchen.

## Stand je Level
