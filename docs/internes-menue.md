# Internes Menü (Karte 3797, Playbook Handbuch 37)

Eine Taste öffnet im Level und auf den Menüseiten ein Fenster mit den Einstellungen und den Spielständen. Im Level liegt es mittig auf dem Spielfeld, neben der Seitenleiste; auf den Menüseiten mittig im Bild. Es ist das Menü aller Nachbauten: das Gerüst (`re::menu`, `re/menu.h`) kommt aus anvil, hier stehen nur die Einträge und der Anschluss an die Engine.

## Bedienung

- **Taste:** F10, einstellbar. Die Nummer der F-Taste steht als `menu_key` in `options.ini` (1 bis 12), im Launcher auf der Seite Controls ("In-game menu") und im Menü selbst (Reiter Controls). Die neue Taste gilt ab dem nächsten Druck.
- **Maus:** Der Zeiger des Systems ist sichtbar, solange das Menü offen ist. Die Maus über einer Zeile wählt sie, ein Linksklick in der rechten Fensterhälfte hebt den Wert (Schalter und Save/Load wie Enter), in der linken senkt er ihn, ein Rechtsklick senkt immer, ein Klick auf einen Reiter wechselt ihn, ein Klick neben das Fenster schließt das Menü (Karte 3327).
- **Im offenen Menü:** Pfeil hoch und runter wählen die Zeile, links und rechts ändern den Wert, Tab wechselt den Reiter, Enter oder Leertaste wählt eine Aktion, Esc oder die Menütaste schließt. Das Menü merkt sich den Reiter.
- **Das Spiel steht, solange es offen ist** (wie bei Optionz); im Netzspiel läuft es weiter. Esc, das das Menü schließt, öffnet nicht gleich die Rückfrage zum Verlassen.
- **Reiter:** Namen und Reihenfolge aus anvil (`re/menu_standard.h`): Game (Logo und Intro überspringen, Easy mode, Gegner 1 bis 3 und Gruntz je Team für Battlez), Picture (Display mode Fenster, randlos oder Vollbild, Scaling ganze Pixel oder stufenlos einpassen, Borders unscharf oder schwarz; wirkt sofort und steht in `gruntz.ini`, wie bei Alt+Enter; Performance display und Display corner, die in `options.ini` stehen), Sound (Geräusche, Stimmen, Musik), Controls (Scrollgeschwindigkeit, Menütaste), Saves (Save Game, Load Game, derselbe Spielstand wie die Knöpfe der Seitenleiste und F2 und F3), Cheats (nur mit "Cheats" im Launcher).
- **Performance display (GRU-7137):** Strg+F11 schaltet im Menü und im Level weiter: aus, klein, detailliert. Die Anzeige kommt aus anvil (`re/perf.h`) und liegt nur auf dem Fensterbild (`engine/platform/gdi_blit_win32.cpp`, unter macOS und Linux zeichnet sie anvil), nie im Bild des Spiels. Unbeaufsichtigte Läufe und der Autopilot haben sie nicht (`performance_display_allowed`, `app/options.cpp`).
- Jede Änderung geht sofort in die Engine und in `options.ini`, dieselbe Datei wie bei Launcher und Optionsseite (`engine/core/game_options.*`).

## Cheats: Teleporter

Tick "Cheats" in the launcher (page Game, `cheats = 1` in `options.ini`). The menu then has the tab Cheats with the teleporter, in the main menu and in a level.

- **Area** and **Level** choose the target, **Teleport** jumps there. The line below shows the name the game gives the level. A new area selects its first level.
- The list is every `.WWD` file in the archives (`teleport_levels`): training, campaign, secret level, Battlez and multiplayer maps (the latter two started on this machine alone). Custom levels stay under Single Player.
- Nothing is chosen for the kit: in Gruntz every level starts with its own Gruntz and tools, so there is nothing to carry over.
- A jump writes no saved game. Winning a level reached by teleport unlocks nothing and leaves `progress.ini` alone; Save Game still does what you ask it to.
- The engine has no original mode, so the switch in the launcher is the only condition.
- Background mode and the autopilot keep the menu shut. `GRUNTZ_MENU_TEST=1` opens it in background mode, with the teleporter.
- On Windows F10 is a system key: the window swallows it, so the system menu never opens. The menu key itself never reaches the game.

Tests: `tests/test_teleporter.cpp` (every level loads, jumps from the main menu and a level, real window messages, progress untouched).

## Aufbau

- `engine/flow/internal_menu.*`: Einträge als Tabelle, Beschriftungen (Englisch wie das Spiel), Übergabe an `GameOptions`, Zeichnen mit `TINY.FNT` über ein halbdurchsichtiges Rechteck. Fehlt die Schrift, bleibt das Menü unsichtbar, geöffnet wird es trotzdem (der Test ohne Spieldaten braucht keine).
- `Session` ruft `InternalMenu::update` mit den neu gedrückten Tasten des Bilds, hält das Spiel an, wendet die Optionen an (`apply_options`), schreibt die Datei und führt Save Game und Load Game aus. Gezeichnet wird nach dem Level bzw. der Menüseite.
- `app/main.cpp` ruft `set_menu_allowed(false)` im Hintergrundmodus und im Autopiloten (`-solve`): dort öffnet das Menü nie (Handbuch 18 und 30).
- Die Bitmap-Schrift hat feste Größe, deshalb füllt `InternalMenu::style` den `re::menu::Style` selbst: Zeilenhöhe `line` ist Schrifthöhe plus 3.

## Tests

`tests/test_internal_menu.cpp`: `menu_keys_values_and_actions` (Taste, Pfeile, Reiter, Menütaste ändern, Aktionen, nicht erlaubt), `menu_graphics_tab` (Darstellung ändern und melden, Stand der App gilt beim Öffnen), `menu_mouse` (mit Spieldaten: Zeilen, Reiter, Klick daneben), `menu_beside_side_bar` (mit Spieldaten: Leiste rechts und links, Fenster auf dem Spielfeld, Klicks treffen die Zeile), `menu_key_option_roundtrip` (`menu_key` in der Datei, ungültige Werte), `menu_in_session` (mit Spieldaten: Spiel steht, Menü ist gezeichnet, Wert steht in der Datei, Save Game schreibt den Spielstand, Esc ohne Rückfrage, nicht erlaubt). Der Launcher-Test deckt `menu_key` über die Tabellen in `launcher/gruntz.cpp` ab.

## Offen

- Cheats und Entwicklerschalter außer dem Teleporter: Das Spiel hat sie heute nur als Startschalter (`-script`, `-grunts`).
- Die Sprache fehlt (das Spiel ist nur englisch).
- Das fertige Aussehen kommt mit dem Neuentwurf in evermore (#3769); `Menu::draw` ist dort noch eine einfache Fassung.
