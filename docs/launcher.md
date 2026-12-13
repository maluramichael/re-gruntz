# Launcher (Stand 06.12.2026, Karten 3331 und 3463)

`re-gruntz-launcher.exe` (Quellen in `launcher/`) ist das Startfenster nach Playbook HANDBUCH.md Abschnitt 11, gebaut wie die Engine (v141_xp, statische Runtime, Subsystem 5.01, Manifest `asInvoker`, Icon `app/gruntz.ico`). Vorlage war re-evermore `launcher/launcher.cpp`. Mods gibt es nicht, Gruntz hat keine Mod-Schnittstelle.

## Inhalt

- Über den Reitern: Gruntz-Ordner mit "Browse...", geprüft mit `setup/game_check` (derselbe Code wie das Setup): fehlt `GRUNTZ.REZ` oder `GRUNTZ.VRZ`, bleibt "Play" aus; unbekannte Fassung nur mit Hinweis.
- Herkunft des Ordners: `-data` vor `launcher.ini` (neben der Exe, `[launcher] game=`) vor dem Apps-Eintrag des Setups (`GruntzDir`) vor dem Ordner des Launchers.
- "Play" speichert und startet `gruntz.exe` bzw. installiert `re-gruntz.exe` aus demselben Ordner. "Save" speichert nur, "Exit" schließt ohne zu speichern. Ohne geänderte Felder ist die Kommandozeile `-data "<ordner>"`.

## Reiter (Karte 3463)

Jeder Schalter aus `app/options.cpp` und jeder Schlüssel von `gruntz.ini` und `options.ini` hat ein Bedienelement. Die Zuordnung steht in `launcher/launcher_logic.cpp`, Aufbau der Reiter nach re-evermore.

| Reiter | Bedienelement | Wirkt als | Gespeichert in |
|---|---|---|---|
| Game | Haken "Skip the logo and intro movies" (Karte 3424, Vorgabe an) | `skip_intro` | `options.ini` |
| Game | Lautstärke Geräusche, Stimmen und Musik, Scrollgeschwindigkeit | `sound_volume`, `voice_volume`, `music_volume`, `scroll_speed` | `options.ini` |
| Game | Taste des internen Menüs (Nummer der F-Taste, Karte 3797) | `menu_key` | `options.ini` |
| Game | Haken "Easy mode" (Karte 3553, Vorgabe aus) | `easy_mode` | `options.ini` |
| Game | Battlez Setup: drei Gegner, Gruntz je Team | `battle_opponent1..3`, `battle_max_gruntz` | `options.ini` |
| Graphics | Darstellung, Ziel von Alt+Enter, ganzzahlige Skalierung, unscharfe Ränder | `window`, `fullscreen`, `integer_scale`, `borders` | `gruntz.ini` |
| Graphics | Bildgröße, Fensterfaktor | `-res`, `-scale` (leer bzw. 1x: kein Schalter) | `launcher.ini` (`res`, `scale`) |
| Developer | Tempo, Level, Menüseite, Kamera, Ende, Aufnahme, Skript, Befehlsstand, Tonproben | `-speed`, `-level`, `-menu`, `-cam`, `-quit`, `-shot`, `-shot-at`, `-script`, `-record`, `-replay`, `-music`, `-sound` | nirgends |
| Developer | Haken Autopilot, kopflos, Hintergrund, Vorschau-Grunts, Prüfbild | `-solve`, `-headless`, `-background`, `-grunts`, `-grunt-gallery` | nirgends |
| Developer | Haken "Pass display and intro settings as switches" | `-mode`, `-integer`, `-borders`, `-skipintro` oder `-intro` | nirgends |
| Network | Spielername, Port (Karte 3440) | `-name`, `-port` (leer: kein Schalter) | `launcher.ini` (`name`, `port`) |
| Network | Haken "Open a game lobby right away", Adresse zum Beitreten | `-host`, `-join` | nirgends |

- Die Werte aus `gruntz.ini` und `options.ini` gehen nicht auf die Kommandozeile. Im Hintergrundmodus der Engine (`-background`, `-shot`, `-quit`, `-script`, `-headless`) liest sie beide Dateien nicht; dann nimmt der letzte Haken Anzeige und Intro als Schalter mit. Lautstärke, Scrollen und Battlez haben keinen Schalter und gelten dort mit ihren Vorgaben.
- `-solve` geht nur mit Level oder Befehlsstand mit. Ein ungültiger Wert (auch ein Anführungszeichen) startet nicht, die Meldung steht unter dem Ordnerfeld.
- Relative Pfade gelten ab dem Ordner der Exe.
- Ein neuer Schalter in `app/options.cpp` oder ein neuer ini-Schlüssel braucht im selben Commit eine Zeile in `launcher_logic.cpp` und ein Bedienelement in `launcher.rc`, sonst ist der Test rot.

## Testschalter

`-background` (Dialog hinten ohne Aktivierung, setzt `GRUNTZ_BACKGROUND`, liest und schreibt keine ini), `-quit <s>` (schließt nach s Sekunden, schaltet den Hintergrundmodus ein), `-play` (sofort starten und schließen; im Hintergrundmodus bekommt die Engine `-quit 2`), `-data <ordner>`. Exitcodes 0 ok, 1 Fehler (z. B. Play ohne Spieldaten).

Nicht eingebaut: `-shot` per `PrintWindow` und ein Kopfbild aus den Spieldaten. Ein Bild des Dialogs lässt sich von außen mit `PrintWindow` auf die Klasse `#32770` aufnehmen, Reiterwechsel per `TCM_SETCURFOCUS` an das Tab-Control (Belege unter `<bilder>/re-gruntz/3463/`).

## Tests (06.12.2026)

- `launcher_covers_every_switch_and_ini_key`: liest `app/options.cpp`, `display_ini.cpp` und `game_options.cpp` und vergleicht mit den Tabellen des Launchers, mit Gegenprobe; sucht in `engine/` und `app/` nach weiteren Lesestellen und ini-Dateien (Ausnahmen: Spielstand und `progress.ini`).
- `launcher_command_line_reaches_the_engine`: Kommandozeile mit allen Schaltern, zerlegt mit `CommandLineToArgvW`, gelesen mit dem Parser der Engine.
- `launcher_option_lists_write_their_keys`: jede Auswahlliste des Reiters Game schreibt ihren Schlüssel.
- `launcher_settings_and_play`: `gruntz.ini` schreiben und lesen ergibt dieselben vier Werte; Launcher mit `-background -quit 0.3` endet mit 0; `-play` auf einen leeren Ordner endet mit 1.
- `launcher_play_starts_engine` (braucht Spieldaten): `-play` mit `.local/game` startet die Engine, Exit 0.
- Von Hand: Setup still installiert, Startmenü `re-gruntz` zeigt auf den Launcher, `re-gruntz (direct)` auf die Engine mit `-data`; der installierte Launcher findet den Ordner über `GruntzDir` und startet das Spiel; Deinstallation entfernt beide Exes und Verknüpfungen.
- Am laufenden Dialog (Felder per Fensternachricht gesetzt, Kommandozeile der Engine ausgelesen): unverändert `-data "<ordner>" -quit 2` (das `-quit 2` hängt nur der Testlauf an), mit gefüllten Feldern stehen die Schalter in der Zeile.
- Nicht geprüft: Bedienung von Hand, Speichern der ini außerhalb des Hintergrundmodus, Start und Aussehen unter Windows XP.
