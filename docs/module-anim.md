# Modul anim: Einheiten und Animationen (Meilenstein 3)

Paket "anim". Spielt ANI-Animationen zeitbasiert ab, bewegt die Levelobjekte (Wasser, Pickups, Fort mit Warlord, Fahnen, Kugeln, Fallen), färbt Grunts in Teamfarben und zeichnet Grunts aus `GruntPose` (Vertrag `engine/game/grunt_pose.h`) mit Auswahlmarkierung und Lebensbalken. Ohne Spiellogik zeigt `gruntz.exe -grunts` an jedem GruntStartingPoint einen Grunt im Leerlauf.

Der Vertrag `engine/game/grunt_pose.h` ist unverändert.

## Aufbau

| Ort | Inhalt |
|---|---|
| `engine/anim/frame_timing` | `PlayMode` (Schleife, einmalig), `FrameTiming`, `frame_at_time`: Bildwahl nach Zeit |
| `engine/anim/team_color` | `TeamColorMap`: Teamfarbe GREENTOOL/GREENTOY gegen `<FARBE>TOOL`/`<FARBE>TOY` auf einer Palette |
| `engine/anim/grunt_anim` | `grunt_animation_candidates(pose)`: ANI und Bildordner je Werkzeug, Aktion, Richtung; `starting_grunt_poses(level)`, `gallery_grunt_poses(x, y)`; Pfade für Auswahl und Lebensbalken |
| `engine/anim/object_anim` | `describe_object(level, obj)`: Standbild oder Animation, Zeichenebene, Teamfarbe je WWD-Objekt; `resolve_animation_ref`, `level_area`, `is_editor_only_image` (aus `level_view` hierher verschoben) |
| `engine/scene/sprite_cache` | erweitert: Bilder je Teamfarbe, `SpriteClip` (Bildfolge aus ANI oder Ordner) |
| `engine/scene/draw_list.h` | `DrawItem`, Sortierung (Boden, nach z und Unterkante, Anzeigen), Sichtbarkeitstest |
| `engine/scene/grunt_view` | `GruntRenderer`: GruntPose auf Bildfolge (mit Rückfall), Auswahl, Lebensbalken |
| `engine/scene/level_view` | umgebaut: animierte Objekte, `draw(target, cam_x, cam_y, time_ms, grunts)` |
| `tests/test_anim.cpp` | 7 Fälle, 60 Prüfungen gegen das echte Archiv |

Abhängigkeiten: `anim` braucht `assets` (ANI, PAL, WWD) und `game/grunt_pose.h`, keine Grafik. `scene` nutzt `anim` und `gfx`.

## API

```cpp
// Bildwahl (anim/frame_timing.h)
enum class PlayMode : uint8_t { Loop, Once };
struct FrameTiming { int duration_ms; bool visible; };
std::vector<FrameTiming> frame_timings(const Animation&);
int frame_at_time(const std::vector<FrameTiming>&, int32_t time_ms, PlayMode);  // -1 bei leer

// Bilder und Bildfolgen (scene/sprite_cache.h)
const Sprite* SpriteCache::image(const std::string& pid_path, const std::string& color = "");
const Sprite* SpriteCache::frame(const std::string& set_path, int index, const std::string& color = "");
const SpriteClip* SpriteCache::clip(const std::string& images_dir, const std::string& ani_path, const std::string& color = "");
const Sprite* SpriteClip::at(int32_t time_ms, PlayMode) const;   // nullptr = Bild 0 (nichts zeigen)

// Grunts (anim/grunt_anim.h, scene/grunt_view.h)
std::vector<GruntAnimRef> grunt_animation_candidates(const GruntPose&);
std::vector<GruntPose> starting_grunt_poses(const WwdLevel&);
std::vector<GruntPose> gallery_grunt_poses(int x, int y);
const GruntRenderer::Resolved& GruntRenderer::resolve(const GruntPose&);
const Sprite* GruntRenderer::sprite(const GruntPose&);          // Bild nach pose.action_time_ms
void GruntRenderer::collect(const GruntPose&, int32_t time_ms, std::vector<DrawItem>&, int& seq);

// Level (scene/level_view.h)
LevelView(SpriteCache&, const WwdLevel&);
void LevelView::draw(Surface&, int cam_x, int cam_y, int32_t time_ms = 0, const std::vector<GruntPose>& grunts = {});
```

`LevelView::draw` ist nicht mehr `const`: Grunt-Bilder werden beim ersten Zeichnen geladen.

## Formatbefunde

Alle Angaben unter "belegt" sind am Archiv der Fassung 1.01 (`GRUNTZ.REZ`, `GRUNTZ.ZZZ`) gezählt, mit eigenen Leseskripten und `gruntz_test.exe`.

### ANI und Bildersatz

- Belegt: Die Bildnummer eines ANI-Bilds (u16 bei 0x08 des 20-Byte-Bildeintrags) ist die Nummer `nnn` von `FRAMEnnn.PID` im Bildordner, ohne Versatz. Für alle 26 Werkzeug-Grunts finden IDLE1, WALK, ATTACK1, ATTACK2, ATTACK-IDLE, STRUCK1 und STRUCK2 alle Bilder in allen 8 Richtungsordnern (1.416 ANI-Richtungs-Paare), DEATH in `<WERKZEUG>GRUNT/DEATH`.
- Belegt: Der Bildersatz steht nicht verlässlich in der ANI. 32 von 660 ANIs nennen im Kopf einen Bildersatz, 29 davon `GRUNTZ_IMAGEZ_NORMALGRUNT_NORTH_WALK` (auch in ATTACK, DEATH, TOY1 anderer Werkzeuge, also ein Rest aus der Vorlage), dazu `GAME_IMAGES_CURSOR` und `GAME_IMAGES_SPARKLE`. Welcher Ordner gilt, entscheidet der Aufrufer (Dizgruntled `views/*View.ts`).
- Belegt: Grunt-Ordner `GRUNTZ/IMAGEZ/<WERKZEUG>GRUNT/<RICHTUNG>/<GRUPPE>/` mit den Gruppen IDLE, WALK, ATTACK, STRUCK, ITEM (bei manchen HIT, PROJECTILE). In den vier Schrägrichtungen enthält IDLE nur die Bilder von IDLE1 (NORMALGRUNT: SOUTH/IDLE 16 Bilder, SOUTHEAST/IDLE nur FRAME006 bis 008); IDLE2 bis IDLE4 gibt es nur in den Hauptrichtungen.
- Belegt: Spielzeug-Grunts: BABYWALKER, BIGWHEEL, GOKART, POGOSTICK haben WALK mit Bildern direkt in `<RICHTUNG>/`; BEACHBALL, JACKINTHEBOX, JUMPROPE, SCROLL, SQUEAKTOY, YOYO nur TOY1, TOY2, TOY-BREAK mit Bildern im Grunt-Ordner.
- Belegt: Todesarten `GRUNTZ/ANIZ/DEATHZ/<ART>` finden ihre Bilder in `GRUNTZ/IMAGEZ/DEATHZ/<ART>`, SHATTER und UNFREEZE in FREEZE, FALL2, QUICKFALL und QUICKFALL2 in FALL. FLYUP.ANI braucht 21 Bilder, der Ordner FLYUP hat 16 (offen).
- Belegt: Es gibt kein `FRAME000.PID` im Archiv. Bildnummer 0 heißt "nichts zeigen": ENTRANCEZ/ONE.ANI beginnt mit 3000 ms Bild 0 (Grunt noch nicht da), EXITZ/DRAIN.ANI endet mit 1000 ms Bild 0. 8 ANIs enden mit Bild 0 und Dauer 0 (Endmarke, z. B. SHOVELGRUNT/ITEM.ANI); `AREA4` und `AREA8/ANIZ/STATICHAZARDIDLE.ANI` bestehen nur aus dieser Marke.
- Vermutet: u16 bei 0x02 eines Bildeintrags ist bei 8.251 Einträgen 3, sonst 0 oder 1 (u. a. bei Bild-0-Einträgen); u16 bei 0x0c ist 1 am Ende vieler Schleifen und 2 in der gefährlichen Phase von STATICHAZARDGO (Kerze brennt). Byte 0x04 ist im letzten Bild von 472 ANIs 9. Bedeutung offen, für das Abspielen nicht nötig.
- Regel für die Bildwahl (Dizgruntled `draw/SpriteDrawer.ts`): Bild i gilt von der Summe der Dauern davor bis vor die Summe einschließlich i; Schleife modulo Gesamtdauer; Bilder mit Dauer 0 überspringen. Einmalig nach dem Ende: das letzte Bild mit Dauer > 0 (eigene Festlegung; Dizgruntled zeigt dort auch die Endmarke, also nichts). Ordner ohne ANI: alle PIDs nach Namen, je 100 ms (Dizgruntled `rez/getAnimationRez.ts`).

### Grunt-Aktionen

Zuordnung `GruntAction` auf ANI nach Dizgruntled `views/GruntView.ts` (getAnimation), Kandidaten der Reihe nach, der erste mit vorhandener ANI und vollständigen Bildern gilt, am Ende immer der Leerlauf:

| Aktion | ANI (unter `GRUNTZ/ANIZ/`) | Bilder (unter `GRUNTZ/IMAGEZ/`) | Abspielen |
|---|---|---|---|
| Idle | `<W>GRUNT/IDLE<variant>`, sonst IDLE1, IDLE, TOY1, WALK | `<W>GRUNT/<R>/IDLE` (TOY1: `<W>GRUNT`, WALK: `<W>GRUNT/<R>`) | Schleife |
| Walk | `<W>GRUNT/WALK` | `<W>GRUNT/<R>/WALK` oder `<W>GRUNT/<R>` | Schleife |
| UseItem | `<W>GRUNT/ITEM2` (variant 2), ITEM, USE-ITEM | `<W>GRUNT/<R>/ITEM` | Schleife |
| Item | `PICKUPS/<W>`, sonst `<W>GRUNT/ITEM` | `PICKUPS` | einmalig |
| AttackIdle | `<W>GRUNT/ATTACK-IDLE` | `<W>GRUNT/<R>/ATTACK` | Schleife |
| Attack | `<W>GRUNT/ATTACK<variant>`, ATTACK1, ATTACK (BOMB, Bilder in ITEM, vermutet) | `<W>GRUNT/<R>/ATTACK` | Schleife |
| Struck | `<W>GRUNT/STRUCK<variant>`, STRUCK1 | `<W>GRUNT/<R>/STRUCK` | einmalig |
| Death | `<W>GRUNT/DEATH` oder `DEATHZ/<death_kind>` | `<W>GRUNT/DEATH` oder `DEATHZ/<ART>` | einmalig |
| Entrance | `ENTRANCEZ/<entrance_kind>` (leer: ONE) | `ENTRANCEZ`, bei DROP `ENTRANCEZ/DROP` | einmalig |
| Exit | `EXITZ/ONE` | `EXITZ` | einmalig |

`<W>` ist das Werkzeug in Großbuchstaben, leer wird NORMAL, WARPSTONEZ1 bis 4 werden WARPSTONE (Dizgruntled). `<R>` ist `facing_name(pose.facing)`. Gespiegelt wird nicht, jede Richtung hat eigene Bilder.

Auswahlmarkierung: `GAME/ANIZ/GRUNTSELECTEDSPRITE.ANI` mit `GAME/IMAGEZ/GRUNTSELECTEDSPRITE` am Grunt, auf dem Boden (Dizgruntled zIndex 100). Lebensbalken: `GAME/IMAGEZ/GRUNTHEALTHSPRITE/FRAME(21 - health)`, 26 Pixel höher, sichtbar bei Auswahl oder `health < 20` (und > 0). Belegt: der Ordner hat 21 Bilder.

Zielmarke beim Befehl: `GAME/ANIZ/TARGETCURSOR.ANI` mit den Lichtbildern `GAME/IMAGEZ/LIGHTING/TARGETCURSOR`, einmal auf der Zielkachel, über allem (Dizgruntled `game/CommandController.ts`, zIndex 300300). Lichtbilder haben keine Palette, der Farbindex ist die Deckkraft, die Farbe kommt vom Code (Dizgruntled `rez/getImageRez.ts`; belegt am Archiv: weich auslaufende Ränder). Farben nach Dizgruntled, am Original nicht geprüft: rot `#AA0000` Gegner, blau `#0066FF` Werkzeug (Linksklick), grün `#00AA00` Laufen (Rechtsklick), pink `#FF00AA` Spielzeug (noch nicht gebaut). Nur mit Auswahl, auch wenn kein Grunt hinkommt.

### Teamfarben

- Belegt: `GRUNTZ/PALETTEZ` hat 17 Farben als TOOL und TOY (BLACK, BLUE, CYAN, DKBLUE, DKGREEN, DKRED, DKYELLOW, GREEN, GREY, HOTPINK, ORANGE, PINK, PURPLE, RED, TURQ, WHITE, YELLOW), dazu TOOL.PAL und TOY.PAL; TOOL.PAL ist gleich GREENTOOL.PAL.
- Belegt: GREENTOOL und `<FARBE>TOOL` unterscheiden sich an genau 46 Indizes (80, 81, 87, ... 224), GREENTOY und `<FARBE>TOY` ebenfalls an 46 (75, 76, 83, ...). GREENTOOL hat keine doppelten Farben.
- Belegt: 12.120 PIDs tragen genau GREENTOOL als eingebettete Palette, 613 genau GREENTOY (die Spielzeug-Grunts), 139 weitere eine abgewandelte Palette; alle diese 12.872 haben PID-Flag 512 und 256, kein anderes Bild hat Flag 512. Vermutet: Flag 512 heißt "Teamfarbe anwenden".
- Verfahren (Dizgruntled `rez/Resources.ts` getColorMapRez, `getImageRez.ts`): jede Palettenfarbe, die in GREENTOOL vorkommt, wird durch denselben Index in `<FARBE>TOOL` ersetzt (Schlüssel ist der RGB-Wert, wirkt also auch bei abgewandelten Paletten). Zusätzlich (eigene Erweiterung): ist die Palette genau GREENTOY, wird Index für Index gegen `<FARBE>TOY` getauscht. Der Tausch geschieht auf der Palette vor `Sprite::from_pid`, das Ergebnis liegt je Farbe im `SpriteCache` (Schlüssel `Pfad#FARBE`). Unbekannte Farbe: Bild in Grundfarbe, Eintrag im Log.
- Spielerfarbe: Dizgruntled gibt Team 0 die Farbe ORANGE (`game/Game.ts` getTeam). Ob das Original den Spieler orange zeichnet, ist nicht am Original geprüft.

### Levelobjekte

Zuordnung nach Dizgruntled `logic/buildLogic.ts` und `views/*View.ts`:

| Logik | Darstellung | Ebene |
|---|---|---|
| EyeCandyAni, BehindCandyAni | ANI aus dem 4. Feld (`LEVEL_X` -> `AREAn/ANIZ/X.ANI`, `GAME_X` -> `GAME/ANIZ/X.ANI`), ohne Feld alle Bilder je 100 ms | BehindCandyAni Boden 10 |
| BehindCandy, DoNothing | Standbild | Boden 10 |
| TileTriggerSwitch auf Druckplatte (`SWITCH_CHECK*`) mit `smarts` | Symbol des verlangten Werkzeugs oder Spielzeugs: `STATUSBAR/TABZ/STATZTAB/SMALLICONZ`, Bild = Pickup-Nummer (`Gruntz.exe` `FUN_00512b80`, Spielhilfe "Pressure Platez") | Boden 10 |
| EyeCandy, CheckpointTrigger, übrige | Standbild (wie Meilenstein 2) | sortiert |
| InGameIcon | alle Bilder; Glitzern GLITTERRED (Powerup), GLITTERGREEN (Fluch), Münze und WARP-Buchstaben ohne | Boden 150 |
| ExitTrigger | Fort mit allen Bildern, darüber `GRUNTZ/ANIZ/WARLORDZ/<TEAM>/IDLE1` (Team aus smarts, Team 0 in ORANGE), beides auf der Kachelmitte (am Original gemessen, [original-vergleich.md](original-vergleich.md)) | sortiert |
| FortressFlag | alle Bilder, Team 0 in ORANGE | sortiert |
| GruntCreationPoint | alle Bilder, Team (points) 0 in ORANGE | Boden 50 |
| GruntPuddle | `GRUNTZ/ANIZ/GRUNTPUDDLE/GRUNTPUDDLE2` in `palette_color_name(score)`, Farbreihenfolge der Exe (am Original belegt; Dizgruntled nimmt `COLORS[points]`) (im Level nur Editor-Marke als Bild) | Boden 75 |
| InGameText, RollingBall, KitchenSlime, ToobSpikez | alle Bilder (Kugel rollt auf der Stelle) | sortiert |
| StaticHazard | `<GEBIET>/ANIZ/STATICHAZARDIDLE` (points > 0) oder `STATICHAZARDGO` | sortiert |
| UFO | `AREA8/ANIZ/UFO` | sortiert |

InGameIcon (mit Glitzern), InGameText, GruntPuddle, Teleporter und ExitTrigger zeichnet die Engine auf der Mitte ihrer Kachel, nicht an der Stelle aus dem WWD (am Original gemessen, Karten 3521 und 3529).

- Belegt: 3.411 Objekte mit EyeCandyAni oder BehindCandyAni in den 54 Leveln, 2.945 davon mit ANI-Verweis im 4. Feld; jede findet ANI und alle Bilder. Bei GlobalAmbientSound ist dasselbe Feld ein Tonverweis.
- Belegt: Über alle 54 Level animiert `LevelView` 7.620 Objektbilder; 98 fallen auf ein Standbild zurück, alle sind StaticHazard im Leerlauf in AREA4 und AREA8 (deren IDLE-ANI nur die Endmarke hat). Dizgruntled zeigt dort nichts, hier steht die Falle als Standbild (vermutet: WAP behält bei Bild 0 das bisherige Bild).
- Zeichenreihenfolge: Boden zuerst, geordnet nach den Dizgruntled-zIndex-Werten (BehindCandy 10, GruntCreationPoint 50, Pfütze 75, Auswahl 100, Pickups 150), dann Objekte und Grunts nach WWD-z und Unterkante des Bilds (wie Dizgruntled `getZIndex`, das die Unterkante nimmt; Meilenstein 2 sortierte nach dem Ankerpunkt), zuletzt Lebensbalken. Zusatzbilder eines Objekts (Warlord, Glitzern) übernehmen den Schlüssel des Hauptbilds und liegen darüber. Grunts haben z = 0.
- Vermutet: WWD-z ist die Zeichenpriorität der WAP-Engine. 816 EyeCandy haben z = 1 (Farne, Pilze, Seerosen, Käfer), sie liegen damit auch über Grunts. Dizgruntled ignoriert z ganz. Am Original zu prüfen.
- Alle Objektanimationen laufen ab Levelzeit 0 (Dizgruntled ebenso). Belegt: `GAME/ANIZ/WATER1` bis `WATER3` (und `AREA1/ANIZ/WATER1` bis 3) zeigen dieselben 8 Bilder zu 100 ms, beginnen aber bei Bild 1, 4 und 6; die Level verteilen die drei ANIs auf die Wasserstücke, damit das Wasser nicht im Gleichtakt wogt.

### Vorschau-Grunts

`starting_grunt_poses` nach Dizgruntled `logic/buildLogic.ts` (GruntStartingPoint) und `data/data.ts`: `points` ist die KI-Art (0 = keine), `powerup` das Werkzeug (`TOOLS[powerup - 1]`), `smarts` das Team; die KI-Arten Bomber, Brick, Gauntletz, Goober, Shovel, TimeBomb, Wand haben ein festes Werkzeug. Farbe: ohne KI und Team > 0 `TEAM_COLORS[team]`, sonst `COLORS[points]` (Team 0 ohne KI: ORANGE). Position: Kachelmitte. Level 1 (belegt): NORMAL und CLUB in ORANGE, eine Defender-KI mit GOOBER in PURPLE (Team 1).

## Prüfung

- `tests/test_anim.cpp`: 7 Fälle, 60 Prüfungen, alle bestanden (Entwicklungsrechner, 30.11.2026); mit `test_assets.cpp` zusammen 82 Prüfungen, 0 Fehler. Inhalt: Bildwahl-Regeln synthetisch und an NORMALGRUNT/IDLE1.ANI (Bilder 6, 7, 8, 7 zu 200 ms), alle Grunt-ANIs in allen 8 Richtungen, Auflösung von Posen aller Aktionen, Todesarten und Spielzeug-Grunts inklusive Rückfall IDLE3 Südost auf IDLE1, Teamfarben (ORANGE färbt 403 von 624 sichtbaren Pixeln eines Grunts, Paletten werden exakt zu ORANGETOOL/ORANGETOY), alle Candy-Animationen aller Level, Level 1 mit Vorschau-Grunts zu zwei Zeiten (4.055 Pixel Unterschied).
- Bilder (Entwicklungsrechner, `gruntz.exe -data .../.local/game -level 1 ... -shot-at 2`):
  - `anim-level1-grunts.png`: `-grunts`, Startansicht mit orangem Grunt, Glitzern über dem Geheimnis-W, Wasser.
  - `anim-club.png` (`-cam 0 0`), `anim-goober.png` (`-cam 0 520`): die beiden anderen Startgrunts, CLUB orange, GOOBER lila.
  - `anim-fort-a.png`, `anim-fort-b.png` mit Ausschnitten `*-zoom.png`: `-cam 384 544`, Aufnahme nach 2,0 s und 2,45 s; der orange König auf dem Baumhaus, Münze und Warpstein drehen sich.
  - `anim-gallery.png`, `anim-gallery-zoom.png`: `-grunt-gallery`, Zeilen NORMAL (Grundfarbe, ausgewählt, halbe Lebenskraft), NORMAL ORANGE, SHOVEL RED, CLUB BLUE, GAUNTLETZ PURPLE, BABYWALKER YELLOW; Spalten N, NO, O, SO, S, SW, W, NW.
- XP-Testrechner nicht benutzt (Auftrag: macht die Integration).

## Offene Punkte

- Erledigt (Karte 3266): Lichtbilder der Levelobjekte in den Farben aus Dizgruntled, Deckkraft aus dem Farbindex: Wurmloch (`Teleporter`, `GAME/IMAGEZ/WORMHOLE` mit `TELEPORTER.ANI`, blau `#0088FF` bei smarts 1, sonst grün `#00FF00`, Boden 80), Scheinwerfer (`AREA5/IMAGEZ/SPOTLIGHT`, seit Karte 3538 aufhellend wie in der Exe, Farbwert `brighten`), Regenwolke (`AREA7/IMAGEZ/RAINCLOUD`, abdunkelnd wie in der Exe, Farbwert `darken`), UFO zu 50 % deckend (`FUN_004b4a80`, Karte 3554) mit zwei Scheinwerfern (`brighten`) 64 Pixel links und rechts. Farbe und Deckkraft gehen als `#RRGGBB@NN` an `SpriteCache::image`. Test `anim_light_objects_all_levels` (83 Wurmlöcher, 8 Scheinwerfer, 32 Regenwolken, 102 UFO-Bilder). Scheinwerfer, Wolke und UFO bewegt die Spiellogik ([module-game.md](module-game.md)).
- Pfützen ohne Durchsichtigkeit (Dizgruntled: 0,5 bei Schatten).
- BOMBGRUNT/ATTACK.ANI nutzt die Bilder 1 bis 5, einen ATTACK-Ordner gibt es nicht; genommen wird ITEM (13 Bilder, vermutet). SPRINGGRUNT hat keinen ITEM-Ordner (nur ATTACK, IDLE, STRUCK, WALK), ITEM.ANI zeigt Bilder 1 bis 9; Dizgruntled springt mit der Laufanimation, hier ebenso, ITEM fällt auf den Leerlauf zurück. USE-ITEM gibt es nur bei SHOVELGRUNT.
- FLYUP.ANI zeigt Bilder 1 bis 21 (am Ende 20 21 20), der Ordner `GRUNTZ/IMAGEZ/DEATHZ/FLYUP` hat 16. Woher 17 bis 21 kommen, ist offen (gemessen 06.12.2026).
- Spielerfarbe ORANGE und z-Reihenfolge über Grunts sind nach Dizgruntled bzw. vermutet, nicht am Original gesehen.
- Ereignisse in ANIs (Töne wie `GRUNTZ_NORMALGRUNT_THUD1`) werden noch nicht ausgelöst; `Animation::frames[i].event` steht für das audio-Paket bereit.
- Warlord der Gegnerteams ohne Teamfarbe (Dizgruntled kennt im Einzelspiel nur Team 0).

## Integration

Geänderte bestehende Dateien:

| Datei | Änderung |
|---|---|
| `engine/scene/sprite_cache.h/.cpp` | Teamfarbe als optionaler Parameter bei `image` und `frame`, neu `clip` und `SpriteClip`; nicht mehr kopierbar (hält Farbtabellen). Bestehende Aufrufe bleiben gültig. |
| `engine/scene/level_view.h/.cpp` | umgebaut: Objekte über `describe_object`, animiert; `draw(target, cam_x, cam_y, time_ms = 0, grunts = {})` statt `draw(...) const`; neu `animated_objects()`, `animation_fallbacks()`, `grunts()`. `is_editor_only_image` liegt jetzt in `anim/object_anim.h` (über `level_view.h` weiter erreichbar). |
| `app/main.cpp` | `LevelView` nicht mehr `const`; Levelzeit in ms an `draw`; Optionen `-grunts` und `-grunt-gallery`; eine Logzeile zu Animationen. |

Neue Dateien: `engine/anim/*`, `engine/scene/draw_list.h`, `engine/scene/grunt_view.h/.cpp`, `tests/test_anim.cpp`, diese Doku.

So nutzen es `app/main.cpp` und das game-Paket:

```cpp
SpriteCache sprites(data);
LevelView view(sprites, level);
// je Bild: Levelzeit in ms (für Wasser, Fahnen, Pickups) und die Posen aller Grunts der Spiellogik
std::vector<GruntPose> poses = game.grunt_poses();   // Name im game-Paket offen
view.draw(screen, cam_x, cam_y, level_time_ms, poses);
```

- `GruntPose.x/y` ist der Fußpunkt in Weltpixeln, bei stehenden Grunts die Kachelmitte (`tile * 32 + 16`, wie `starting_grunt_poses`). Laufende Grunts gibt die Logik mit Zwischenposition an; die Darstellung interpoliert nicht.
- `action_time_ms` zählt ab Beginn der Aktion; bei Wechsel der Aktion auf 0 setzen. Einmalige Aktionen (Struck, Death, Entrance, Exit, Item) halten das letzte Bild; wie lange sie dauern, liefert `SpriteClip`: `total_duration_ms(view.grunts().resolve(pose).clip->timing)`. Damit kann die Logik das Ende einer Tod- oder Eintrittsanimation abwarten.
- `color` leer zeichnet die Grundfarbe GREEN; für den Spieler `"ORANGE"` setzen (Dizgruntled), für KI-Grunts die Farbe aus `starting_grunt_poses` übernehmen.
- `GruntRenderer::sprite(pose)` liefert das aktuelle Bild, z. B. für Mausauswahl über die Bildgrenzen (`Sprite::width/height/offset_x/offset_y`, Mitte = Anker + Versatz).
- Für den Ton (audio-Paket): `Animation::decode(...).frames[i].event` enthält Tonverweise wie `GRUNTZ_NORMALGRUNT_THUD1`; welches Bild gerade läuft, liefert `frame_at_time`.

### Stand nach der Integration (engine/flow, `docs/module-flow.md`)

- `engine/scene/level_view.h/.cpp` erweitert: Kopie der Kachelnummern je Ebene, `set_tile`/`tile` (Hauptebene, Bild wird bei Bedarf nachgeladen), `set_object_hidden`/`object_hidden` (WWD-Objekt nach Index), `add_item`/`remove_item` (freigelegte Gegenstände wie InGameIcon, Boden 150), `add_effect` (Effekt der Logik einmal abspielen, Boden 20, verschwindet nach seiner Dauer; eigene Festlegung), `effect_count`. Das Zeichnen ist sonst unverändert.
- `GruntPose` kommt jetzt aus `Game::poses()`. Für `Item` setzt `LevelPlay` `pose.tool` auf den Namen der Aufhebe-Animation aus dem Pickup-Ereignis (COIN, GAUNTLETZ, HELPBOX ...), damit `PICKUPS/<tool>` greift; der Vertrag bleibt unverändert.
- ANI-Ereignistöne der Grunts spielt `LevelPlay` ab (Bildwechsel über `frame_at_time`); die der Levelobjekte noch nicht.
- `-grunts` und `-grunt-gallery` laufen weiter über `app/preview.cpp` ohne Spiellogik.
