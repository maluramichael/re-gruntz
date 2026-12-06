# Launcher (Stand 06.12.2026, Karte 3331)

`re-gruntz-launcher.exe` (Quellen in `launcher/`) ist das Startfenster nach Playbook HANDBUCH.md Abschnitt 11, gebaut wie die Engine (v141_xp, statische Runtime, Subsystem 5.01, Manifest `asInvoker`, Icon `app/gruntz.ico`). Vorlage war re-evermore `launcher/launcher.cpp`. Mods gibt es nicht, Gruntz hat keine Mod-Schnittstelle.

## Inhalt

- Gruntz-Ordner mit "Browse...", geprüft mit `setup/game_check` (derselbe Code wie das Setup): fehlt `GRUNTZ.REZ` oder `GRUNTZ.VRZ`, bleibt "Play" aus; unbekannte Fassung nur mit Hinweis.
- Herkunft des Ordners: `-data` vor `launcher.ini` (neben der Exe, `[launcher] game=`) vor dem Apps-Eintrag des Setups (`GruntzDir`) vor dem Ordner des Launchers.
- Anzeige: Darstellung (Fenster, randlos, Vollbild 640x480), Ziel von Alt+Enter, ganzzahlige Skalierung, unscharfe Ränder. Geschrieben in `gruntz.ini` der Engine über `engine/core/display_ini.h`, denselben Code, mit dem `gruntz.exe` die Datei liest und nach Alt+Enter schreibt.
- Haken "Skip the logo and intro movies at start" (Karte 3424): schreibt `skip_intro` in `options.ini` neben der Exe (`engine/core/game_options.h`), die übrigen Werte der Datei bleiben. Vorgabe an. Aus heißt Original-Modus: LOGO und INTRO laufen beim Start, Esc oder Klick überspringt den laufenden Film. Dieselbe Einstellung steht auf der Optionsseite im Menü.
- "Play" speichert beides und startet `gruntz.exe` bzw. installiert `re-gruntz.exe` aus demselben Ordner mit `-data "<ordner>"`. "Save" speichert nur, "Exit" schließt ohne zu speichern.

## Testschalter

`-background` (Dialog hinten ohne Aktivierung, setzt `GRUNTZ_BACKGROUND`, liest und schreibt keine ini), `-quit <s>` (schließt nach s Sekunden, schaltet den Hintergrundmodus ein), `-play` (sofort starten und schließen; im Hintergrundmodus bekommt die Engine `-quit 2`), `-data <ordner>`. Exitcodes 0 ok, 1 Fehler (z. B. Play ohne Spieldaten).

Nicht eingebaut: `-shot` per `PrintWindow` und ein Kopfbild aus den Spieldaten. Ein Bild des Dialogs lässt sich von außen mit `PrintWindow` auf die Klasse `#32770` aufnehmen (so entstand der Beleg unter `<bilder>/re-gruntz/3331/launcher.png`).

## Tests (06.12.2026, Build-Rechner)

- `launcher_settings_and_play`: `gruntz.ini` schreiben und lesen ergibt dieselben vier Werte; Launcher mit `-background -quit 0.3` endet mit 0; `-play` auf einen leeren Ordner endet mit 1.
- `launcher_play_starts_engine` (braucht Spieldaten): `-play` mit `.local/game` startet die Engine, Exit 0.
- Von Hand: Setup still installiert, Startmenü `re-gruntz` zeigt auf den Launcher, `re-gruntz (direct)` auf die Engine mit `-data`; der installierte Launcher findet den Ordner über `GruntzDir` und startet das Spiel; Deinstallation entfernt beide Exes und Verknüpfungen.
- Nicht geprüft: Bedienung von Hand, Start auf XP-Testrechner (XP).
