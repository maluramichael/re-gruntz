# Doku-Index

Eine Zeile je Datei: was steht drin.

## Aufbau und Plan

- [architecture.md](architecture.md): Schichten, Module, Datenfluss, Tests und bekannte Schulden (englisch).
- [xp-build.md](xp-build.md): Ziel, Wissensquellen, Spieldaten, Technik, Meilensteine, Stand und offene Punkte.
- [entscheidungen.md](entscheidungen.md): ohne Rückfrage getroffene Entscheidungen mit Begründung, neueste oben.

## Module

- [module-anim.md](module-anim.md): Animationen, Teamfarben, Darstellung der Levelobjekte, Formatbefunde.
- [module-audio.md](module-audio.md): WAV, Mischer, XMI nach MIDI, Tontabellen.
- [module-battlez.md](module-battlez.md): Battlez-Regeln, Computergegner, Flüche und Stoppuhr.
- [module-flow.md](module-flow.md): Session, Level, Maus, Seitenleiste, Übersichtskarte, Tastenbelegung, Testskript, Speed-Modus.
- [module-frontend.md](module-frontend.md): Menüs, Schriften, Lade- und Bootybildschirm, Abspann.
- [module-game.md](module-game.md): Spiellogik, Kacheln, Grunts, Werkzeuge, Schalter, Gefahren.
- [module-movies.md](module-movies.md): Smacker-Filme: Fundort, eigener Decoder, Wiedergabe.
- [module-netz.md](module-netz.md): Mehrspieler, Lockstep, Lobby-Server.

## Bedienung und Auslieferung

- [manual.md](manual.md): the manual for players: setup, launcher, controls, command line, macOS and Linux.
- [testing.md](testing.md): what testers should look at and how to report it.
- [building.md](building.md): building and running from source, checks, developer switches.
- [handbuch-steuerung.md](handbuch-steuerung.md): Maus, Tasten, Werkzeuge und Spielzeuge laut Handbuch, Hilfedatei und Originaltexten, mit Prüfung des Nachbaus.
- [internes-menue.md](internes-menue.md): Einstellungsmenü im Spiel (F10).
- [editor.md](editor.md): level editor (`-editor`), format and folder of level mods.
- [launcher.md](launcher.md): the launcher (anvil), its pages, files and switches.
- [installer.md](installer.md): Setup, bekannte Spielfassungen, Bauen und Veröffentlichen.
- [macos.md](macos.md): nativer macOS-Build (SDL2 über anvil, DLS-Musik), Aufbau der Plattformschicht, Stand.
- [linux.md](linux.md): native Linux build (SDL2 through anvil) with the launcher, what is tested.

## Stand und Belege

- [performance.md](performance.md): frame time at 3840x2160, drawing and showing, measured.
- [progress.md](progress.md): Fortschritt je Bereich (erzeugt von `tools/progress.py`, englisch).
- [original-vergleich.md](original-vergleich.md): Messung gegen das laufende Original.
- [durchspielen.md](durchspielen.md): Autopilot, Routen, Stand je Level, offene Befunde, `-showcase`.
- [loesungsweg.md](loesungsweg.md): Weg je Level, Übersicht über die Teildateien in [loesungsweg/](loesungsweg).
