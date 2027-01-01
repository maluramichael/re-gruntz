# Battlez, Flüche und Stoppuhr (Karte 3406)

Stand 06.12.2026. Spiellogik in `engine/game/game_battle.cpp`, Menü in `engine/frontend`, Darstellung in `engine/flow/level_overlays.cpp`, Tests in `tests/test_battlez.cpp`. Die Werte stammen aus `Gruntz.exe` 1.01 und aus `GAME/ATTRIBUTEZ.TXT`, nicht aus Dizgruntled (das kennt Battlez nur als Roadmap-Punkt) und nicht aus Messungen auf dem XP-Testrechner (dort liegt Gruntz 1.00, der Rechner stand beim Bau nicht zur Verfügung).

## Wie die Zahlen gewonnen wurden

- `GAME/ATTRIBUTEZ.TXT` (150.897 Byte im REZ) ist Blowfish-verschlüsselt: Schlüssel `1212` (4 Byte, Zeichenkette bei 0x610c24 der Exe), ECB, 8-Byte-Blöcke, beide 32-Bit-Wörter little-endian, Standard-Blowfish mit den Tabellen aus der Exe (P bei 0x61ce58, S-Boxen bei 0x61cea0). Klartext: Abschnitte `[Battlez]`, `[Multiplayer]`, `[Warlordz]`, `[Powerupz]`, `[StatusBar]` und viele Zahlen der Questz-Spielregeln. Der Klartext liegt nur lokal (`.local/research/`, nicht im Repo); die Engine trägt die gebrauchten Zahlen als Konstanten mit Herkunft im Kommentar.
- Hilfedatei `GRUNTZ.HLP` (WinHelp 4.0): Textsätze mit Phrasenkompression gelesen (Phrase aus `|PhrIndex`/`|PhrImage`, Textbyte `v`: Bit 0 gleich 0 ist Phrase `v >> 1`, `v & 3 == 1` ist Phrase `128 + ((v >> 2) << 8) + Folgebyte`, `v & 7 == 3` ist Wortfolge der Länge `(v >> 3) + 1`, `v & 7 == 7` sind `(v >> 4) + 1` Leerzeichen; Prüfung: entpackte Länge gleich DataLen2 in allen 761 Sätzen). Die Themen "Cursez", "Completing a Battlez Game", "Starting the Game", "Menu Navigation" und "The Interface" bestätigen die Regeln unten.

## Regeln (belegt)

**Teams und Start.** Jede Karte hat vier Teams (Forts 0 bis 3, Warlords KING, NAPOLEAN, PATTON, VIKING, Farben ORANGE, GREEN, BLUE, RED). Im Einzelspiel ist Platz 0 der Mensch, die Plätze 1 bis 3 sind None, Computer (easy), Computer (normal) oder Computer (difficult); mindestens ein Gegner (Dialog "Battlez Setup", `FUN_00414d10`). Im Netzspiel kann jeder Platz ein Mensch sein (`docs/module-netz.md`); das Partieende mit mehreren Menschen steht dort. Jedes Team beginnt mit einem Grunt ohne Werkzeug auf jedem eigenen Erschaffungspunkt, höchstens MaxGruntz (Standard 8, Obergrenze 15; die Karten haben 4 bis 6 Pads je Team, Training 1 bis 2). Der Brunnen und die Öfen beginnen leer (`StartingGruntz = 0`).

**Goo und Grunts.** Der Brunnen steigt alle 600 ms um 1 (`TimePerGoo`), bei 100 backt ein Grunt in 5000 ms (`GruntOvenDelay` 200 ms mal 25 Schritte) im ersten freien Ofen, der Brunnen beginnt von vorn. Der Mensch zieht den fertigen Grunt aus dem Ofen auf ein eigenes Pad. Es gibt fünf Öfen; sind alle voll, bleibt der Brunnen voll, bis einer frei wird.

**Grunt-Maschine.** In Battlez ist Grimley immer wach und liefert alle 15000 ms (`TimePerResource`) einen Zufallsgegenstand. Für den Menschen gilt `[Multiplayer]` (die Seitenleiste lädt diese Sektion, Exe 0x4fdd30): Werkzeuge 60 %, Spielzeuge 30 %, Ziegel 10 %; Werkzeuge gewichtet (Gauntletz, Goober, Schaufel 200; Bombe 125; Nerf, Schwert 75; Bumerang, Gun Hat, Fels, Stab, Schweißer, Flügel 60; Rest 100), Spielzeuge je 10. `[Battlez]` gehört zur Computer-KI (Exe 0x424fb0): 65/25/10, alle 21 Werkzeuge gleich. Die Ziegelfarben (Rot, Blau, Gold, Schwarz) sind hier nicht umgesetzt: ein Ziegel erscheint als Werkzeug BRICK.

**Fort einnehmen.** Ein Grunt eines anderen Teams im 3x3-Feld des Forts erobert es (`FUN_0043f510`, `FUN_00475b30`): der Besitzer scheidet sofort aus, seine Gruntz sprengen sich, seine Erschaffungspunkte und Fahnen gehen an den Sieger (andere Farbe, Fahnen mit dem Bild seines Warlords), der erobernde Grunt verbraucht sich (Ausgangs-Animation). Meldung "X was conquered by Y!". Sieg, wenn kein anderes Team im Spiel übrig ist, Niederlage, wenn das eigene Fort fällt, jeweils nach 3000 ms. Keine Gruntz mehr und keiner im Ofen ist ebenfalls eine Niederlage (Annahme: Grund 3 in `FUN_0047c2a0`, "Lost all Gruntz"; Grund 4 ist das abgelaufene Zeitlimit). Was danach kommt: [module-flow.md](module-flow.md#after-a-defeat).

**The alert of the fort.** `ALERT - Your Fort is under attack!`, only for the owner. Everything here is read from `Gruntz.exe` 1.01, `GAME/ATTRIBUTEZ.TXT` and the ANI files, not measured on the running original.

- Trigger: the warlord on the fort. While he watches (`MOVING.ANI`, 6750 ms, the same length for all four) he looks around once per loop, at the last frame (6600 ms) (`0x00444b20`). He panics if a living grunt of any other team stands less than 8 tiles away in a straight line: `PanicRadius = 64` of `[Warlordz]` is compared with the square of the distance in whole tiles (`0x0047d0f0`), it is not a distance in pixels. Dying, arriving and leaving Gruntz do not count. A hit on the fort or a flag plays no part.
- Repeat: only the start of a panic is reported (`0x00445190`), an enemy who stays is not reported again. In the panic (`PANIC.ANI`, 2400 ms) he looks once per loop too, and when nobody is near he plays `JOY.ANI` (KING 7450 ms, NAPOLEAN 5300, PATTON 10520, VIKING 7750) and watches again (`0x00444c30`, `0x00444d90`). Between two messages lie at least 30000 ms (`NotifyTimer`), a panic within that time is silent.
- Sound: voice group 1088 of `ATTRIBUTEZ.TXT` (`WARLORDZMULTIPLAYER_PANIC`), one of `VOICES/GRUNTZ/WARLORDZGRUNTMP/PANICA` to `PANICE`, together with the message and as loud wherever the camera is (`0x0051b9d0`). The group also names `PanicV1` to `PanicV10`; they are not in the archive, and the original ends a group at the first missing file (`0x0051c420`).
- Text: the same call and the same values as for "X was conquered by Y!" (`0x00421bb0`, called with 0 and 0x11), so it is shown here like that notice, for 5 s ([module-netz.md](module-netz.md) has the times of the list).
- Here: `Game::Impl::watch_fort` with the event `FortAlert`. It draws no random numbers and changes no rule. The rules run in steps of 100 ms, so a look comes up to 100 ms late.

**Statistik.** Fortz, Killz, Gruntz (erschaffte), Toolz, Toyz, Powerupz, Cursez je Team auf `STATEZ/BOOTY/SCREENZ/MULTI.PCX` (Hilfe "Completing a Battlez Game").

**Flüche** (`[Powerupz]`, `FUN_004d8a30` MINICAM, `FUN_004d8ad0` BLACKSCREEN, `FUN_004d8b50` SCREENSHAKE, `FUN_004d8bf0` RANDOMCOLORZ): Jeder wirkt 30000 ms, fest im Code. Er wirkt auf die anderen menschlichen Teams, nicht auf den Aufheber ("only effect human players in a multiplayer Battlez game"). Die vier laufen unabhängig, erneutes Aufheben setzt nur die 30 s dieses Fluchs neu. Beim Start spielt `GAME/MIDIZ/CURSE.XMI`; die Levelmusik kommt zurück, wenn alle vier aus sind.

| Fluch | Wirkung | Beleg |
|---|---|---|
| SCREENSHAKE | Bildversatz bis 6 Pixel in x und y, in zufälligen Abständen bis 45 ms | `FUN_004ec2f0(30000, 6, 6, 0, 45)`, Kamera `FUN_004ebea0` |
| RANDOMCOLORZ | alle Gruntz der anderen Teams tragen zufällige Farben (`rand % 17`), danach wieder die eigenen | `FUN_0047c1b0` |
| MINICAM | Spielfeld schrumpft auf ein kleines Fenster, Kamera-Halbmaß 0x60 (192 x 192 Pixel) | `FUN_004d8a30`; dass das Bild zugeschnitten wird, ist vermutet |
| BLACKSCREEN | nur noch Gruntz und Gegenstände sichtbar | `FUN_004d9080` füllt das Spielfeld mit 0 und zeichnet zwölf Objekttypen; welche, ist offen |

**Stoppuhr.** Ein Zeitlimit im Level (Anzeige `GAME_TIMER`, `FUN_0049bbc0`), kein Zeitstopp. Der Gegenstand 0x4b addiert `StopwatchMinutes` 1 und `StopwatchSeconds` 0 (`[Powerupz]`) und wirkt nur, wenn das Level ein Limit hat. Bei 0 sterben die eigenen Gruntz (`FUN_0047a3e0`, Tod vermutet). Alle 54 ausgelieferten Level haben kein Limit; das Limit gibt es in der Engine als `Game::set_time_limit`, die Quelle im Level (Objekt mit Logik 0x401b04, Felder +0x114 und +0x118) ist nicht gedeutet.

## Computergegner (belegt, Einzelheiten vermutet)

Ein KI-Objekt je Computerteam (`FUN_00424fb0`, `FUN_00425d20`). Neuer Grunt alle 15000 ms (easy), 7500 ms (normal), 4950 ms (difficult), begrenzt durch MaxGruntz; die Exe liest `NormalDifficulty`, die Datei kennt nur `MediumDifficulty = 66`, deshalb gilt der Rückfall 50 für normal. Rollen: Verteidiger (Chance `DefenderChance` 25 %, begrenzt durch `GruntRatio` 25) laufen zufällig ihre eigenen WayPoints ab und greifen Feinde in 8 Kacheln an; Angreifer wählen ein zufälliges lebendes Gegnerteam und marschieren zu dessen Fort. Alle `ResourceCreationTime` (1750 ms, normal 875, difficult 577) bekommt ein Grunt ohne Werkzeug einen Zufallsgegenstand (Verteilung der Runde nur ungefähr bestimmt). GuardPoints sind laut Exe 3x3-Alarmzonen, in denen ein Eindringling die KI-Gruntz auf sich hetzt; in der Engine sind sie noch nicht ausgewertet. Die Teams bekämpfen sich gegenseitig (in Questz lassen sich Computerteams in Ruhe).

## Menü

Einzelspieler BATTLEZ listet die Karten aus `GAME/BATTLEZ` (Übung zuerst, dann nach der Zahl im Kopf: Rumble in the Rockz, Fantasy Islandz, Jungle Bunglez, Flying Fiascoz, Casino Conflictz, Countertop Catastrophiez, Goo on the Greenz, Star Warz), danach folgt Battlez Setup (Gegner 1 bis 3: none, easy, normal, difficult; MaxGruntz 1 bis 15; gespeichert in `gruntz.ini`). Das Original zeigt eine freie Auswahlliste in einem Windows-Dialog und kennt keine feste Reihenfolge; die Reihenfolge hier ist eigene Wahl. `GAME/MULTI/` enthält byteidentische Kopien (MD5) der acht Karten, ohne die Übung. Eigene Karten (`custom\*.wwd` mit "Battlez" im Namen) sind noch nicht in der Liste.

## Tests

`rules_battlez_start`, `rules_battlez_goo_well`, `rules_battlez_conquer_fort`, `rules_battlez_win`, `rules_battlez_fort_alert`, `rules_battlez_ai` (zwei Läufe gleich), `rules_battlez_curse_timer`, `rules_battlez_curse_pickup`, `rules_stopwatch`, `display_battlez_curses` (Minikamera, Schwarzbild, Wackeln), `display_battlez_conquer_recolor`, `display_battlez_conquer_notice`, `display_battlez_fort_alert`, `flow_battlez_booty`, `flow_battlez_save_keeps_setup`, `flow_battlez_old_save_takes_options`, `broken_save_battle_setup`, `feature_menu_battlez`.

## Offen

- Mehrspieler über das Netz ist mit eigenem Lockstep über TCP umgesetzt (Karte 3440, `docs/module-netz.md`). Das Original nutzt DirectPlay (Verbindungsarten Serial, Modem, TcpIp, Ipx).
- Werte am Original auf dem XP-Testrechner messen: Dauer der Ausgangs-Animation, GuardPoint-Wirkung, Rollenverteilung der KI, Ziegelfarben in der Grunt-Maschine.
- `Team+0x20` und `Team+0x2c` der Exe (Bedeutung widersprüchlich bzw. nicht gefunden): wann ein Team ohne Fortverlust ausscheidet.
- The other states of the warlord are not implemented, he only plays `IDLE1.ANI`: watching, panic and joy with their pictures and the voice of the joy (group 1087), and after 60 to 300 s of watching a gesture or a battle cry (`0x00445880`, `0x00445a80`). While one of these two plays the original does not look around, so its alert can come a few seconds later than here. The same holds for the joy after he conquers a fort.
- In a level with a time limit the king also panics in the last minute (`0x0049bbc0`, single player voice group 1078, no text). Not implemented, no shipped level has a limit.
