# Modul game: Steuerung und Spiellogik (Meilenstein 4)

Ordner `engine/game/`, Test `tests/test_game.cpp`. Die Logik zeichnet nichts, braucht keine Windows-Header und rechnet deterministisch. Sie liest nur `WwdLevel` (Hauptebene) und für Pfadprüfungen das Verzeichnis von `GameData`.

## Dateien

| Datei | Inhalt |
|---|---|
| `game/grunt_pose.h` | Vertrag zur Darstellung (unverändert übernommen) |
| `game/tile_rules.h/.cpp` | Kachelnummer -> Typ -> Merkmale, Umschaltregeln, Gebietswerte, Pfeilrichtung, Gebietsnummer aus dem WWD-Kopf |
| `game/items.h/.cpp` | Gegenstände (Pickup-Nummern, Bildverweis -> Gegenstand), Werkzeugwerte, Teamfarben, KI-Namen, Sprachvarianten |
| `game/game.h/.cpp` | `Game`: Levelzustand, Grunts, Auswahl, Befehle, Wegsuche, Werkzeuge, Schalter, Tod, Ausgang, Ereignisse |

Mehrspieler (Karte 3440, `docs/module-netz.md`): Befehle tragen ein Team, Auswahl und Grunt-Maschine gibt es je Team. Wo unten "Spieler" steht, gilt in Battlez jeder menschliche Platz.

## API

```cpp
Game game;
game.load(data, level);                 // GameData (nur Pfadprüfung), WwdLevel
game.select_at(x, y, add);              // Weltpixel; true bei eigenem Grunt, sonst bleibt die Auswahl
game.select_rect(x0, y0, x1, y1, add);  // Rahmen, liefert Anzahl
game.command_use(x, y);                 // Werkzeug: hingehen und anwenden bzw. angreifen
game.command_move(x, y);                // nur hingehen, auf einem Gegner angreifen
game.can_act(id, kachel, art);          // ändert nichts: kann er dort etwas tun (Zeiger, Linksklick)
game.tick(ms);                          // Zeit vorrücken, intern in Schritten zu 10 ms
game.poses();                           // std::vector<GruntPose>
game.take_tile_changes();               // neue Kachelnummern der Hauptebene seit dem letzten Aufruf
game.take_object_changes();             // Gegenstände weg (aufgehoben) oder neu (freigelegt)
game.take_events();                     // Ton, Stimme, Animation, Schritt, Pickup, Tod, Hilfe, Checkpoint, Ausgang
game.state();                           // Running, Won, Lost
```

Abfragen: `tile`, `traits`, `rules`, `grunts`, `grunt(id)`, `grunt_at`, `items`, `hidden_items`, `coins`, `secret_letters`, `find_path`, `missing_assets`. Hilfen für Tests und Schummeltasten: `set_tile` (wie ein Auslöser, prüft den Grunt darauf), `give_tool`, `place_grunt`.

Koordinaten: Weltpixel der Hauptebene wie die WWD-Objekte, Kachel = Pixel / 32, Grunts stehen in der Kachelmitte (`tile_center`). Beim Laufen liefert die Pose die linear eingeblendete Position zwischen zwei Kachelmitten.

### Zeitmodell

`tick(ms)` sammelt Zeit und rechnet ganze Schritte zu 10 ms (`Game::kStepMs`), der Rest bleibt für den nächsten Aufruf. Alle zeitlichen Abläufe sind Aufgaben mit fester Fälligkeit (wie die Aufgabenliste in Dizgruntled `logic/Registry.ts`). Abbrechen läuft über Generationszähler je Grunt, Auslöser und Schalter. Zufall (Sprachvarianten) kommt aus einem festen Kongruenzgenerator. Zwei Läufe mit denselben Eingaben ergeben dieselben Ereignisse, auch bei ungleichmäßigen Zeitscheiben (geprüft in `game_selection_and_determinism`).

## Regeln und Herkunft

Hauptquelle ist Dizgruntled (MIT, `_extern/gruntz-dizgruntled`, Stand `301536c`). Tabellen und Regeln sind nachgebaut, nicht als Code übernommen; jede Stelle nennt die Datei im Kommentar. Keine Zeile stammt aus `Gruntz.exe`.

| Regel | Quelle | Stand |
|---|---|---|
| Kachelnummer n -> Typ (Liste 1..329, einige Todeskacheln je nach Gebiet 1..4 oder 5..8, Kachel 267 Loch nur in Gebiet 2) | `data/TileTypes.ts`, `logic/Registry.ts` (Typ für `i + 1`) | übernommen, am Archiv geprüft (unten) |
| Merkmale je Typ (`nogo`, `solid`, `water`, `death`, `hole`, `pain`, `break`, `dig`, Schalterarten, Pyramiden, Brücken ...) | `data/TileTraits.ts` | übernommen |
| Kachelnummer über 100000 oder -1 (leer) = Tod | `Registry.getTileTraits` | übernommen; -1 kommt in den Hauptebenen nur in Gebiet 4, 5 und 8 vor (8587 Kacheln), alle mit Todesart FALL: Abgrund, passt |
| Umschalten (Brücke hoch/runter, Pyramide, Schalter, Fels -> Boden, Erdhügel <-> Loch, Ziegel, Bröckelbrücke) mit Animation, Bildersatz, Ton | `data/TileToggles.ts`; Zieltyp = erste Nummer dieses Typs (`Registry.tileIds`) | übernommen |
| Todesart der Todeskacheln je Gebiet (SINK, BURN, FALL, MELT) | `data/AreaInfo.ts` | übernommen |
| Gebietsnummer aus dem Kachelverzeichnis des WWD-Kopfs (`\AREA1\TILEZ`) | `rez/getWorldRez.ts` (Byte 469) | belegt: passt bei allen 54 Leveln zum Archivpfad |
| Pfeilrichtung 201..208 (N, S, W, O je zweimal) | `data/data.ts getTileDirection` | belegt, siehe Befunde |
| Objekte aus WWD: GruntStartingPoint (points = KI, powerup = Werkzeug, damage = Spielzeug, smarts = Team, direction = Alarmweite), InGameIcon (Gegenstand aus dem Bildverweis), CoveredPowerup (powerup = Gegenstand, smarts = Kachel danach), InGameText (smarts = Textnummer), TileTrigger (points Verzögerung, damage Dauer, health Rückstellzeit), TileSecretTrigger (smarts = feste Kachel), TileTriggerSwitch (smarts = verlangter Gegenstand), Verknüpfungen in move/hit/attack_rect als `x * 256 + y`, CheckpointTrigger, GiantRock (9 Kacheln aus den Rechtecken), Brickz, ExitTrigger | `logic/buildLogic.ts`, `logic/Pickup.ts` | übernommen, an LEVEL1 nachgezählt |
| Gegenstandsnummern, Werkzeug- und Spielzeuglisten | `logic/Pickup.ts` | übernommen |
| Werkzeugwerte (Schrittdauer 600 ms, Schaden, Erholung, Angriffszeiten, Todesdauer) | `data/GruntInfo.ts` | übernommen (bei zwei Werten der erste) |
| Laufen: ein Schritt je Kachel, auch diagonal; Superspeed halbiert. Dauer und Lage nach der Exe: Lage um 0,5 Pixel in Laufrichtung verschoben und abgeschnitten, bei `rate` 600 also 600 ms nach rechts oder unten, 580 ms nur nach links oder oben (`docs/original-vergleich.md`, Schrittzeit) | `controllers/grunt/MoveController.ts`, `Gruntz.exe` `FUN_0045f1e0` | übernommen, Dauer aus der Exe |
| Diagonale nur, wenn keine der beiden Ecken `solid` ist (`nogo` erlaubt) | `Registry.canMoveBetween` | übernommen |
| Betreten: nicht `nogo`, nicht `solid`, Wasser nur mit TOOB/WINGZ, Kachel frei (Zielkachel wird beim Losgehen belegt) | `MoveController.canMoveTo`, `enterTile/exitTile` | übernommen |
| Ankunft auf einer Kachel: Tod prüfen, Gegenstand aufheben (in Questz bei Gegnern nur Spielzeugkisten, `Gruntz.exe`), Schalter drücken, Festung mit Warpstein, Pfeil schiebt weiter (Auftrag endet) | `grunt/TileController.checkTile` | übernommen, Aufhebe-Regel aus der Exe |
| Tod: `solid`/`nogo` unter dem Grunt = EXPLODE, Loch = HOLE, Wasser = SINK, Todeskachel = Gebietstod, 0 Lebenspunkte = DEATH des Werkzeugs; Dauer je Art | `TileController.checkTileDeath`, `grunt/DeathController.ts` | übernommen |
| Stacheln: 2 Punkte sofort, dann alle 1000 ms | `TileController.hurt` | übernommen |
| Bröckelbrücke schaltet 1000 ms nach dem Betreten um | `TileController` (CRUMBLE_DELAY) | übernommen |
| Aufheben: 1240 ms, Werkzeug ersetzt das alte, Ton TREASURE oder POWERUP, Stimme `VOICES/PICKUPZ/<NAME>PICKUP<A/B>` | `controllers/PickupController.ts` | übernommen |
| Gauntletz: nur auf `break`, Bruch nach 1200 ms, fertig nach weiteren 600 ms; Riesenfels bricht ganz, Ziegel einzeln, verdeckter Gegenstand erscheint | `grunt/ToolController.ts`, `GiantRockController.ts`, `BrickzController.ts`, `HiddenPickupController.ts` | übernommen |
| Schaufel: nur auf `dig`, drei Erdwürfe nach 600/1200/1200 ms, Umschalten nach weiteren 800 ms | `ToolController.useShovel` | übernommen |
| Ausdauer: nach Werkzeug 0, erholt sich in 20 Stufen über `itemRecharge` (sonst `recharge`) | `AttackController.chargeStamina` | übernommen |
| Werkzeug mit Ausdauer unter 20: Linksklick tut nichts (kein Puffer), der blaue Balken `GAME/IMAGEZ/GRUNTSTAMINASPRITE` (32 Pixel über dem Grunt) zeigt die Wartezeit, bei Gauntletz 2750 ms. Linksklick mit Werkzeugzeiger = Werkzeug benutzen, Rechtsklick = nur hinlaufen (Karte 3381, Test `feature_stamina_blocks_tool`) | `ToolController.useTool`, `views/GruntView.drawStamina`, Hilfetext zur Ausdauer in `data/HelpText.ts` | übernommen; ob das Original den Klick wirklich verwirft, ist am Original nicht geprüft |
| Grunt-Pfützen: nach dem Glibber-Tod (nicht mit Schweißgerät oder Schwerkraftstiefeln) eine Pfütze in der Farbe des Grunts, nicht auf Wand, Wasser, Tod oder Loch, verschwindet, wenn die Kachel so wird; Goober saugt sie in 800 + 3300 ms (Ausdauer danach leer, 2000 ms Pause); vier Pfützen kochen in 5000 ms einen Grunt (Ofen des Teams), der auf den eigenen Erschaffungspunkt fällt (Eintritt DROP 1840 ms, ein Grunt dort wird zerquetscht). KI Goober sucht Pfützen in Alarmweite + 1. Das Ziehen aus der Seitenleiste fehlt noch (`Game::drop_cooked_grunt`, Karte 3263) | `DeathController.goo/spawnPuddle`, `GruntPuddleController.ts`, `ToolController.useGoober/startSuck/finishSuck/cookGrunt`, `InputController.dropGrunt`, `AIController.suckGoo` | übernommen |
| Wurmlöcher: Teleporter (Ziel speedX/speedY, smarts 1 blau, sonst grün) bringt den Grunt ans Ziel (Eintritt, landet nach 4600 ms und zerquetscht dort einen Grunt, bereit nach 6370 ms); am Ziel steht 3370 ms ein kurzes Wurmloch, grüne öffnen sich 5370 ms nach der Benutzung neu. SecretTeleporterTrigger öffnet ein rotes Wurmloch am Eingang (score, points) zum Ziel, mit Rückweg vom Ausgang (powerup, damage) und Dauer speed. Darstellung je Zustand (TELEPORTEROPEN, TELEPORTER, TELEPORTERCLOSE) über ObjectChange. Der Schleifenton TELEPORTLOOP fehlt. SecretLevelTrigger liegt in jedem der 32 Level, Geheimlevel-Dateien gibt es aber nicht | `WormholeController.ts`, `WormholeTriggerController.ts`, `GruntController.teleport`, `buildLogic.ts` | übernommen |
| Fallen (StaticHazard): brechen nach points ms aus, töten in Schritten zu 100 ms ab staticHazardKillTime (sonst 250) bis 250 ms vor Ende auf der eigenen Kachel (Abstand unter 14 Pixel, Todesart des Gebiets, sonst SINK), ruhen damage + 500 ms (`AniPad`, `Gruntz.exe`); beim Start vom Ladebildschirm mit 3 s Vorlauf wie die selbstlaufenden Brücken (`docs/original-vergleich.md`, Vorlauf); Bild wechselt zwischen STATICHAZARDGO und IDLE. Scheinwerfer (SpotLight): kreist mit smarts Kacheln Radius ab links der Mitte (am Original gemessen), Umlauf 2 * damage ms, direction 1 im Uhrzeigersinn, Prüfung alle 100 ms, wen es nach der Trefferregel der Lichter trifft (`docs/original-vergleich.md`, "Who the lights hit"), der stirbt mit KAROKE, das Licht springt auf ihn und steht dort 13650 ms. Darstellung über ObjectChange (Added, Moved) | `StaticHazardController.ts`, `SpotLightController.ts`, `AreaInfo.ts`; Pause und Takt aus `Gruntz.exe` | übernommen, Takt aus der Exe |
| Regenwolke und UFO: fahren ihren Weg (Startkachel und Punkte aus den drei Rechtecken) mit speed ms je Kachel (sonst 1000) ab und warten damage ms je Punkt. Wolke: Blitz bis 42 Pixel je Achse (ELECTROCUTE, Ton `CLOUDHAZARDKILL`, danach 2000 ms Blinken), Prüfung alle 100 ms, sonst nach derselben Regel wie beim Scheinwerfer: nur der erste Grunt der Suche, kein unverwundbarer, im Einzelspieler nur Team 0 (`Gruntz.exe` 0x004b4010 und 0x004b43e0, Spielmodus 1 vermutet; nicht übernommen: Wartezeit am Start vor der ersten Fahrt). UFO zu 50 % deckend über allem, zwei aufhellende Lichter 64 Pixel daneben (`Gruntz.exe`, `docs/original-vergleich.md`), drehen in 2 * faceDir ms (sonst 3000) und springen je faceDir ms zurück wie in Dizgruntled; wen ein Licht nach derselben Regel wie beim Scheinwerfer trifft, der schmilzt (MELT mit Pfütze), das Licht zeigt sich dabei einen Takt lang auf ihm, Prüfung alle 50 ms, Ton `UFOHAZARDLASER1` oder `2`. Fahrton `CLOUDHAZARDMOVE` aus `RAINCLOUD.ANI`, höchstens alle 10 s | `RainCloudController.ts`, `UFOController.ts`, `DeathController.melt` | übernommen |
| Küchenschleim: läuft am Rand des Rechtecks Startkachel bis (speedX, speedY) mit speed ms je Kachel (direction 0 im Uhrzeigersinn), Bild je Richtung `AREA6/IMAGEZ/KITCHENSLIME/<RICHTUNG>`, MELT bis 14 Pixel je Achse, nur der erste Grunt der Suche, kein unverwundbarer, aber alle Teams, auch im Einzelspieler (`Gruntz.exe` 0x004b2c90, `docs/original-vergleich.md`). Sprachauslöser: Rechteck move_rect um den Punkt (ohne ihn), ein eigener Grunt sagt einmal `VOICES/AREATRIGGER/<CONFUSED|SCARED|TIMING><A + health>` (Gruppe smarts - 811) | `SlimeController.ts`, `SlimeView.ts`, `VoiceController.ts`, `TileController.checkTileLogic` | übernommen; der Schleim startet hier auf seiner Kachel, Dizgruntled springt beim Start eine Kachel weiter |
| Rollkugel: Richtung aus dem Bildverweis (`..._EAST` usw., alle 469 Kugeln der Level tragen eine), speed ms je Kachel (sonst 1000), Pfeilkacheln lenken, Wand oder nogo: Explosion, Loch/Tod/Wasser: versinkt (mit DEATHSPLASH bei Tod), Schalter werden gedrückt und nach 100 ms losgelassen; `points` > 0 ist die Lebensdauer ab dem Laden in ms, danach platzt sie an Ort und Stelle (`FUN_004b0130`, kein Level nutzt es); zerquetscht bis 14 Pixel, aber keinen Grunt während seines Abwurfs (Gruntz.exe: Grunt+0x1FC ist vom Beginn des Auftritts `0x467AA0` bis zum Ende `0x467E50` 0, die Treffersuche `0x475B30` überspringt ihn; der Levelstart ist dort ebenso geschützt, hier noch nicht). Vogel und Flugzeug (ObjectDropper): fliegen mit speed ms je Kachel (sonst 600) über die ganze Karte plus 3 Kacheln Rand, starten an ihrer Stelle im Level; kommt ein eigener Grunt auf 50 Pixel nahe, fällt aus 160 Pixeln Höhe 1000 ms später die Fracht auf seine Stelle (Schatten, DROPPEDOBJECT, DROPPEDOBJECTHIT) und zerquetscht bis 16 Pixel, dann 5000 ms Pause (Höhe, Fallzeit und Pause nach ATTRIBUTEZ `[Hazardz]`) | `RollingBallController.ts`, `RollingBallView.ts`, `ObjectDropperController.ts`, `PoopController.ts`, `PoopView.ts` | übernommen; Flugton aus `OBJECTDROPPER.ANI`, Fall und Aufschlag aus `DROPPEDOBJECTSHADOW.ANI` und `DROPPEDOBJECTHIT.ANI` |
| Schalter (Tritt-, Halte-, Einmal-, Mehrfach-, Zeit-, Orange-, Rot-, Geheim-, Kontrollpunktschalter) und Auslöser (Verzögerung, Dauer, Rückstellung, Selbstlauf) | `controllers/SwitchController.ts`, `TriggerController.ts` | übernommen |
| Kontrollpunkt: Fahne bei allen gedrückten Mehrfachschaltern | `CheckpointFlagController.ts` | übernommen (ohne Speichern) |
| Ausgang: Grunt mit Warpstein betritt die Festung oder eine der 8 Nachbarkacheln, alle eigenen Grunts gehen ab, nach 4960 ms geschafft | `controllers/FortController.ts` | übernommen |
| Eigene Grunts kommen zu Beginn durch ein Wurmloch (Aktion Entrance, Art ONE, 6370 ms) | `GruntController.init` | übernommen |
| Teamfarbe: Gegner ohne KI nach Team (ORANGE, GREEN, BLUE, RED), sonst `COLORS[points]`, eigene Grunts damit ORANGE | `buildLogic.ts` | vermutet (Dizgruntled-Deutung) |

### Wegsuche

A* von der Kachel des Grunts zum Ziel, 8 Richtungen in der Reihenfolge von Dizgruntled `DIRECTIONS`, Kosten 1000 gerade und 1001 diagonal (`utils/math.ts getWalkDistance`). Unter gleich teuren Wegen gewinnt der, der der Luftlinie zum Ziel am nächsten bleibt (kleinste Summe der Abstandsquadrate), danach die Einfügereihenfolge. Die Regel ist aus den Wegen des Originals abgeleitet (Aufnahmen, Karte 3521), nicht aus der Exe. Tod, Loch und Stacheln sperren und verteuern nur den Weg der KI: Eigene Gruntz laufen im Original geradewegs hinein (belegt an 14, 25, 28 und 32). Gesperrt sind `nogo`, `solid`, Wasser ohne Schwimmwerkzeug und stehende Gegner ohne Auftrag (`utils/Flood.ts isValidPoint`). Ist das Ziel selbst nicht betretbar (Fels, Wand, Gegner) oder ist ein Werkzeug verlangt, endet der Weg auf einer Nachbarkachel (Dizgruntled erreicht das über die Flut vom Ziel aus). Der Weg wird nach jedem Schritt neu berechnet, damit Brücken und Pyramiden sofort zählen. Blockiert ein eigener Grunt, wird mit allen Grunts als Hindernis neu gesucht, sonst bis zu fünfmal 300 ms gewartet.

Abweichungen von Dizgruntled (eigene Entscheidung, nicht belegt):

- Pfeile bleiben für den Spieler begehbar, kosten aber 20 Kacheln Aufschlag (am Original nicht geprüft); für die KI sind sie gesperrt wie in Dizgruntled.
- Warten auf blockierende Grunts (Dizgruntled gibt sofort auf, mit Vermerk TODO).

## Befunde am Archiv

Geprüft in `tile_rules_match_levels` an allen 54 Leveln aus `GRUNTZ.REZ` (Patch überlagert):

- Gebietsnummer aus dem WWD-Kopf stimmt bei allen Leveln mit dem Verzeichnis `AREAn` überein.
- Jede Kachelnummer der Hauptebenen hat einen Typ. Ausnahme: 91 bis 95 (460 Kacheln) stehen in Dizgruntled als `INVALID` (ohne Merkmale, also begehbar). Sie kommen nur in Gebiet 5 und 6 und in den Mehrspielerleveln vor; die Bilder sind Bodenkacheln (Teppichränder in Gebiet 5, blaue Fliesen in Gebiet 6, angesehen), die Nachbarn sind Boden und Brücken. Behandlung als begehbarer Boden ist damit belegt genug, ein eigener Typname fehlt.
- Pfeile: Mit der Richtung aus `getTileDirection` (205 Nord, 206 Süd, 207 West, 208 Ost) schieben nur 2 von 2692 Pfeilen in eine feste Wand (je einer in Gebiet 4 und 7). Nach den Typnamen aus `TileTypes.ts` (205 ARROW_T, 206 ARROW_R, 207 ARROW_B, 208 ARROW_L) wären es 623. Die Typnamen der Pfeile sind also irreführend, die Richtung ist belegt. An LEVEL1 zusätzlich von Hand: Pfeile 207 in Reihe 2 schieben auf Boden, 208 in Spalte 17 nicht in die Treppe.
- Alle 1196 TileTriggerSwitch liegen auf Schalterkacheln, 69 davon verdeckt: unter Fels oder Erdhügel liegt ein CoveredPowerup, dessen `smarts` die Schalterkachel ist, unter einem Riesenfelsen steht sie in dessen Kachelliste. Das Aufdecken setzt die Schalterkachel.
- Alle 561 Startpunkte liegen auf betretbaren Kacheln, alle 1242 InGameIcon auch, alle 911 CoveredPowerup unter brech- oder grabbaren Kacheln.
- Leere Kacheln (-1) gibt es nur in Gebiet 4, 5 und 8, deren Todesart FALL ist (Abgrund); Dizgruntled wertet sie als Todeskachel, das passt.
- Von 6544 TileTrigger liegt einer nicht auf einer umschaltbaren Kachel (LEVEL24 bei 55,7 auf DEF, ohne Wirkung).

LEVEL1 (Gebiet 1): 3 Grunts (Startgrunt bei (15,14), gefangener Keulen-Grunt bei (2,4) hinter einer Pyramide, Gegner Defender mit Goober bei (4,23)), 9 sichtbare Gegenstände (Gauntletz, Warpstein, Münze, Wasserball, Buchstabe W, 4 Hilfebücher), 2 verdeckte Münzen. Der Test `game_win_level1` spielt das Level nur mit Befehlen durch: blauer Schalter (Brücke) -> Gauntletz -> Kontrollpunktschalter mit Gauntletz (Pyramiden runter) -> Pfeile schieben bis (10,2) -> Fels (3,16) -> Riesenfels (9,23) -> Warpstein -> Festung, geschafft nach rund 78 s Spielzeit.

## Offene Punkte

- Die ersten Listen dieses Abschnitts (Werkzeuge und Spielzeuge anwenden, Kampf und KI, Fernwaffen, Wachposten, Teleporter, Rollkugeln, Fallen, UFOs, Schleim, Regenwolken, schwarze und goldene Ziegel, Toob mit Ein- und Aussteigezeit) sind umgesetzt (Stand 16.12.2026: Autopilot gewinnt alle 36 Level, siehe `docs/durchspielen.md`); was davon vom Original abweicht, steht in `docs/original-vergleich.md` und in den Karten.
- Grunt-Maschine (Megaphon): wie Dizgruntled `TeamController.megaphone` geht ein Gegenstand verloren, wenn seine Spalte voll ist, und Ziegel (`BRICK`) landen in der Spalte Toolz, weil `item_type("BRICK")` ein Werkzeug ist; die Spalte Brickz bekommt nur, was weder Werkzeug noch Spielzeug ist. Ein Hilfetext in `Gruntz.exe` sagt: "Brickz can only be given to a Grunt with BRICK LAYING TOOLZ". Das Werkzeug `BRICK` gehört also zu Toolz, die Spalte Brickz ist für die farbigen Ziegel. Welche Pickup-Nummern farbige Ziegel aus einem Megaphon tragen und ob sie dort einsortiert werden, ist offen: Die Chips 33 bis 38 sind Ziegelbilder, `pickup_item` kennt für 33 bis 49 aber nichts (wie Dizgruntled). Am Original nicht geprüft, der XP-Testrechner war am 06.12.2026 nicht erreichbar.
- Goo: eine Pfütze füllt ein Viertel des Brunnens (GLE-Doku: Standardwert 25 %), bei vier kocht der erste freie Ofen; es gibt fünf Öfen (Karte 3456, `Gruntz.exe` 1.01: der volle Brunnen nimmt in Questz und Battlez den ersten freien von fünf, `FUN_005055b0`, `FUN_00505840`); sind alle voll, bleibt der Brunnen voll und der nächste Grunt kocht, sobald ein Ofen frei wird (Karte 3506, Prüfung `hilfe_full_well`). Vermutet: weiteres Goo in den vollen Brunnen verfällt, und das Kochen nach dem Freiwerden dauert wieder 5000 ms mit demselben Ton.
- Warpstein-Teil: in Questz 1 bis 32 aus der Levelnummer (ATTRIBUTEZ `[WarpStone]`), auch bei sichtbaren Steinen. Ohne Nummer (Training, Geheimlevel, eigene Level) gilt das Bild des Levels, ein verdeckter Stein wird `WARPSTONEZ1` (vermutet).
- Teamfarbe des Spielers (ORANGE) ist Dizgruntled-Deutung.

## Integration

Bestehende Dateien wurden nicht geändert (auch `grunt_pose.h` nicht). `app/main.cpp` bleibt unverändert; die Einbindung ist Aufgabe des Integrationsschritts.

### Stand nach der Integration (engine/flow, `docs/module-flow.md`)

Eingebunden wie unten beschrieben (`LevelPlay`). Änderungen an diesem Paket dabei:

- `int level_area(const WwdLevel&)` heißt jetzt `level_area_number` (`tile_rules.h/.cpp`, `game.cpp`, `tests/test_game.cpp`). Grund: `anim/object_anim.h` deklariert `std::string level_area(const WwdLevel&)`; beide Header in einer Datei (Logik und Ansicht zusammen) ergeben einen Übersetzungsfehler.
- `use_tool_on` meldet den Schwungton `GRUNTZ/SOUNDZ/GAUNTLETZGRUNT/USEGAUNTLETSWING` und `tool_dig` den Grabton `GRUNTZ/SOUNDZ/SHOVELGRUNT/SHOVELGRUNTUI1` nicht mehr. Beide stehen als Ereignis in `GAUNTLETZGRUNT/ITEM.ANI` bzw. `SHOVELGRUNT/ITEM.ANI`, das die Integration abspielt; mit beiden Quellen klang der Schwung doppelt (Logik bei 0 ms, ANI bei 144 ms, belegt in `integration_tool_use`).
- Mausumrechnung wie unten, Bildzeit je Schritt höchstens 100 ms. `Lost` führt nach 2 s zum Bootybildschirm, `Won` sofort.
- `VoiceSet` steht nur noch in `audio/sound_table.h`, `items.h` bindet ihn ein (Karte 3268). `tools/check_names.py` (damals PowerShell) hatte die Doppelung übersehen, weil es nach `namespace music { }` den Rest des Headers für `music::` hielt; es führt jetzt einen Stapel der Namensräume.

### app/main.cpp: Maus und Zeit

- Nach dem Laden des Levels: `Game game; game.load(data, level);`
- Je Bild: `game.tick(vergangene_ms)` mit der echten Bildzeit (ungleichmäßig ist in Ordnung). Bei Pause nicht ticken. Große Sprünge (Fenster verschoben) auf z. B. 250 ms kappen.
- Maus in Weltpixel umrechnen: `wx = cam_x + mx / scale`, `wy = cam_y + my / scale` (Hauptebene, ohne Parallaxe).
- Linksklick: `select_at`, sonst `command_use`, wenn `can_act` für den einen gewählten Grunt ja sagt, sonst `command_move` (Einzelheiten in `docs/module-flow.md`, "Linksklick und Mauszeiger"). Ziehen mit links: `select_rect`.
- Rechtsklick: `game.command_move(wx, wy)` (laufen, auf einem Gegner angreifen).
- `state()` nach jedem Tick: `Won` -> Bootybildschirm/Menü, `Lost` -> Neustart oder Menü. Das Ereignis `LevelExit` kommt 4960 ms vor `Won` (Abgangsanimation).

### anim (engine/scene): Posen, Kacheln, Gegenstände

- `poses()` je Bild zeichnen. Belegung der Aktionen durch die Logik:
  - `Idle` (variant 1), `Walk`, `Attack` (variant 1/2), `AttackIdle`, `Struck`.
  - `UseItem`: Werkzeug auf einer Kachel. Dizgruntled spielt dafür `GRUNTZ/ANIZ/<WERKZEUG>GRUNT/ITEM.ANI` (`views/GruntView.ts`, Fall `Tool`); `USE-ITEM.ANI` gibt es nicht für jedes Werkzeug (GAUNTLETZGRUNT hat nur ITEM.ANI, belegt am Archiv). Empfehlung: ITEM.ANI, USE-ITEM.ANI nur, wenn vorhanden und passend.
  - `Item`: Aufheben eines Gegenstands (1240 ms) oder Hilfebuchs (1160 ms). Dizgruntled zeigt dafür `GRUNTZ/ANIZ/PICKUPS/<NAME>.ANI` mit Bildern `GRUNTZ/IMAGEZ/PICKUPS`; der Pfad steht im gleichzeitigen Ereignis `Pickup` bzw. `Help` (`animation`, `images`, `grunt_id`).
  - `Death`: `death_kind` leer = `DEATH.ANI` des Werkzeugs (0 Lebenspunkte), sonst `GRUNTZ/ANIZ/DEATHZ/<death_kind>` (SINK, HOLE, EXPLODE, SQUASH, BURN, FALL, MELT). Nach der Todesdauer verschwindet die Pose.
  - `Entrance` mit `entrance_kind` "ONE" (6370 ms), `Exit` beim Abgang (Dizgruntled: `GRUNTZ/ANIZ/EXITZ/ONE`, Bilder `GRUNTZ/IMAGEZ/EXITZ`).
  - `tool`: Ordnerpräfix (NORMAL, GAUNTLETZ, SHOVEL, WARPSTONE für WARPSTONEZ1..4, TOOBWATER, REAPER/HAREKRISHNA bei Powerups).
  - `action_time_ms` läuft beim Gehen über mehrere Kacheln weiter (Laufanimation ohne Neustart je Schritt).
- `take_tile_changes()` je Bild: jede Änderung `(x, y, tile)` setzt die Kachel der Hauptebene neu (`AREAn/TILEZ/ACTION/<tile>.PID`). Mehrere Änderungen derselben Kachel in einem Bild der Reihe nach anwenden.
- `take_object_changes()`: `Removed` mit `wwd_index` blendet das WWD-Objekt aus (aufgehobener Gegenstand, Hilfebuch); `Added` zeigt einen neuen Gegenstand (Münze unter Fels) mit `image_set` an `(x, y)`, entfernt wird er später über `item_id`.
- Ereignisse `Animation`: Effekt einmal abspielen an `(x, y)` (`animation` ohne `.ANI`, Bilder `images`), z. B. `AREA1/ANIZ/ROCKBREAK`, `GAME/ANIZ/PYRAMIDDOWN`, `AREA1/ANIZ/BRIDGEUP`, `GAME/ANIZ/DIRT`, `GAME/ANIZ/BRICKBREAK`.
- `selected` und `health` stehen in der Pose (Gesundheitsbalken).

### audio (engine/audio): Ereignisse

`take_events()` je Bild (nur einmal pro Bild aufrufen und an anim und audio verteilen). Jedes Ereignis mit gesetztem `sound` nennt eine vorhandene Datei mit Endung `.WAV`:

- `Sound`: Geräusch an `(x, y)` aus `GRUNTZ.REZ`, z. B. `GAME/SOUNDZ/SWITCHDOWN.WAV`, `GAME/SOUNDZ/TREASURE.WAV`, `AREA1/SOUNDZ/ROCKBREAK.WAV`, `GRUNTZ/SOUNDZ/DEATHZ/DEATHZSINK1A.WAV`, `GAME/SOUNDZ/FINISHLEVEL.WAV`.
- `Voice`: Stimme von `grunt_id` aus `GRUNTZ.VRZ`, z. B. `VOICES/ACKNOWLEDGE/SELECTGRUNT1A.WAV` (Auswahl), `.../GOODCOMMANDA.WAV` / `BADCOMMANDA.WAV` (Befehl), `VOICES/PICKUPZ/GAUNTLETZPICKUPA.WAV`, `VOICES/ENTRANCEZ/...`, `VOICES/EXITZ/...`. Pro Grunt sollte höchstens eine Stimme gleichzeitig laufen (neue ersetzt alte, wie Dizgruntled `speak`).
- `Animation`: trägt selbst keinen Ton; der Ton zum Effekt (Felsbruch, Brücke, Pyramide, Ziegel) folgt als eigenes `Sound`-Ereignis an derselben Stelle.
- `Step`: Grunt beginnt einen Schritt (ohne Datei). Schrittgeräusche liefert sonst das ANI-Ereignis der Laufanimation (anim) oder `GRUNTZ/SOUNDZ/NORMALGRUNT/WALKEARTH1/2.WAV` je nach Boden (vermutet).
- `Death`, `Pickup`, `ToolUse`, `Help`, `Checkpoint`, `LevelExit`, `Won`, `Lost`: für Musikwechsel, Hilfetext (`detail` = Textnummer des InGameText) und Anzeige.

`missing_assets()` zählt Pfade, die die Logik nennen wollte, aber im Archiv fehlen; diese Ereignisse werden nicht ausgegeben. Im Test bleibt der Zähler auf 0.

## Tests

`tests/test_game.cpp` (Filter `tile_rules` und `game_`), 87 Prüfungen, alle bestanden: Tabellen, Zuordnung an allen 54 Leveln, alle Level laden und laufen 15 s, LEVEL1-Objekte, Wegsuche (Wände, Wasser, Ecken, Ziel auf Wand), Schalter hebt Brücke, Gauntletz aufheben, Fels brechen mit Münze darunter, Schaufel, Tod durch Wasser/Loch/Todeskachel (Gebiet 3: BURN), Stacheln, Pfeil, Nahkampf, Auswahl, Determinismus und der Durchlauf von LEVEL1 bis zum Ausgang.

## Abgleich mit der Spielhilfe (Karte 3455)

Diese Regeln folgen der Spielhilfe des Originals und gehen den älteren Angaben oben vor (Prüfungen in `tests/test_hilfe.cpp`).

- Kachel 209 ist eine Kreuzung: der geschobene Grunt läuft geradeaus weiter.
- Jäger lassen ab, wenn der Gegner außer Reichweite ist. Smart Chaser wehren sich auch gegen Stärkere, Post Guards bleiben stehen.
- Gauntletz- und Timebomber-Gegner brechen sich zum Gegner durch und zerschlagen ohne Anlass nichts.
- Der Bomben-Grunt rennt zum befohlenen Ort. Bomber zünden beim Entdecken und rennen geradeaus.
- Wingz blasen Tornados (Reichweite 4), mit Schatten und Einschlag gezeichnet (Karte 3456).
- Stöße gehen auch ins Wasser. Toob Spikez lassen den Reifen platzen.
- Spione übernehmen Spielzeugkisten, Kisten werden in Teamfarbe gezeichnet. Über der ausspionierten Kiste steht das Symbol ihres Spielzeugs (Karte 3456, Darstellung vermutet).
- Ein Treffer beendet das Spielen mit Spielzeug. Unverwundbare verbrennen nicht, reaktive Rüstung wirkt auch gegen Geschosse, Bekehrte verlieren ihre KI.
- Schriftrollen bleiben beim Besitzer, Werkzeugdiebe jagen nur Gruntz mit Werkzeug.

Vermutet (die Hilfe sagt dazu nichts): Ablageort der Zeitbombe beim Timebomber, Umweg und Zündung der eigenen Bombe an einer Blockade, 500 ms Tornadoflug je Kachel.

## Rest der Spielhilfe (Karte 3456)

Prüfungen in `tests/test_hilfe_rest.cpp`.

- Balken über dem Grunt: pink für die Restzeit eines Spielzeugs (`GRUNTTOYTIMESPRITE`), grau beim Fliegen (`GRUNTWINGZTIMESPRITE`), je 21 Bilder.
- Endstatistik (`Game::quest_stats`): gefundene Toolz, Toyz, Powerupz (vom Boden aufgehoben), Survivorz (beim Sieg lebend), Secretz (geheimer Schalter und geheimer Teleporter, laut Hilfe je einer pro Level; an allen 32 Leveln geprüft).
- WARP-Buchstaben bleiben über die vier Level eines Gebiets in `progress.ini`. Die Belohnung des Originals (Cheatcodes) fehlt.
- Statz-Seite: Gefallene behalten ihre Zeile mit Totenkopf (`Game::fallen`); ist keine Zeile frei, weicht der erste Tote (vermutet).
- Kontrollpunkt: die Fahne weht nach dem Erreichen (`CHECKPOINTFLAGSET.ANI`).
- Stäbe und Rollen am Boden tragen in Questz-Leveln die Farbe ihres Zaubers (Weiß Frost, Grün Heilung, Orange Auferstehung, Rot Rollkugeln).
- Battlez: Stab und Rolle wirken einen zufälligen der sechs Zauber (Spielhilfe "Spellz"), also auch Random Toyz (Nahe spielen mit einem zufälligen Spielzeug außer der Rolle) und Teleport (Nahe landen auf einer zufälligen freien Kachel). Test `rules_battlez_random_spells`.
- Unsichtbare Gruntz werden mit 20 % Deckkraft gezeichnet (Wert nach Dizgruntled, vermutet); Balken und Übersichtskarte zeigen sie weiterhin.
- Destruct (`Game::command_destruct`, Befehl `K` im Spielstand): "verloren" erst nach dem Sprung des Königs (4460 ms). Bei jeder anderen Niederlage in Questz stirbt er ebenso, siehe [module-flow.md](module-flow.md#after-a-defeat).

## Geschosse (Karte 3506)

Prüfung `tool_projectiles_drawn` in `tests/test_ranged.cpp`.

- Belegt an den Spieldaten: je Werkzeug `GRUNTZ/IMAGEZ/<WERKZEUG>GRUNT/PROJECTILE/OBJECT` und `SHADOW` mit `PROJECTILE1.ANI`. Stein, Gun Hat, Nerfgun und Schweißgerät haben `PROJECTILE1` bis `5` (mit steigender Nummer wird das Geschoss größer und der Schatten kleiner), dazu `PROJECTILEIMPACT` und `PROJECTILEFALL`. Die Schatten sind Lichtbilder (Farbindex = Deckkraft), nur der des Schweißgeräts hat eine eigene Palette.
- Vermutet: die Nummern 1 bis 5 sind Höhenstufen über den Flug, Bogenhöhe 60 Pixel und Bumerang 10 Pixel über seinem Schatten (Dizgruntled `views/ProjectileView.ts`, dort ohne Stufen), `PROJECTILEFALL` beim Einschlag ohne Treffer in Wasser, Loch oder Todeskachel.
- Der Einschlag liegt über den Gruntz. Der Bumerang pfeift während des Flugs im Takt seiner ANI (Ereignis im ersten Bild).

## Easy Mode

Schalter des Originals (Registry "Easy Mode", Feld `+0x118` des Spielverwalters, ab Werk 0, Konstruktor `0x482f50`). Wirkt nur in Questz (`+0x134 == 1`). Bei uns `Game::set_easy` vor `load`, Test `tests/test_easy.cpp`. Belegt durch Lesen der Exe, nicht am laufenden Original gemessen.

| Wirkung | Fundstelle in `Gruntz.exe` |
|---|---|
| Stacheln halber Schaden | `FUN_0045d0e0` |
| Kampfschaden an eigenen Gruntz halbiert: `h = d / 2`, dann `h + h % 5` (von 100). Bei uns auf der 20er-Skala aufgerundet, 1, 3, 5 geben 1, 2, 3 statt 0,8, 1,8, 2,8 | `FUN_00459670` |
| Keine Geheimbuchstaben W, A, R, P | `FUN_00495a30` |
| Geheimteleporter bleibt aus | `FUN_00441db0` |
| Rollkugeln 1000 ms je Kachel langsamer (außer `smarts == 1`), töten weiter | `FUN_004af810` |
| `StaticHazard` zündet nicht | `FUN_004fc1e0` |
| Flieger (`ObjectDropper`) werfen nichts ab | `FUN_004c6310` |
| Küchenschleim, Scheinwerfer, Regenwolke, UFO töten nicht | `FUN_004b2c90`, `FUN_004b1ae0`, `FUN_004b43e0` |
| Stoppuhr zählt doppelt | `FUN_0044dc20` |
| Bröckelnde Brücken (`CRUMBLE`, `DCRUMBLE`) sind feste Brücken | `FUN_00481010` |

Ohne Wirkung in den Leveln 1 bis 32 und deshalb nicht gebaut: Filter der `InGameText` nach Lebenspunkten (`FUN_00499030`, alle haben 0), doppeltes Zeitlimit (`FUN_004d2e00`, kein Level setzt eines), `PathHazard` (`FUN_004b4010`, keine Objekte).
