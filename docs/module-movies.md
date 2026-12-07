# Filme (Smacker, Karte 3265)

Stand 06.12.2026. Eigener Smacker-Decoder (`engine/assets/smacker.{h,cpp}`) und Wiedergabe (`engine/flow/movie_play.{h,cpp}`, Session). `SMACKW32.DLL` wird nicht benutzt.

## Wo die Filme liegen (belegt)

- Auf der CD unter `MOVIEZ/`: `GRUNTZ.FEC` (119.597.073 Byte, 640x480) und `GRUNTZLO.FEC` (50.809.193 Byte, 320x240). Im installierten Spielordner liegen sie nicht. `Gruntz.exe` sucht sie auf dem CD-Laufwerk (Zeichenketten `%c:\MOVIEZ\%s`, `Gruntz.FEC`, `GruntzLo.FEC`, dazu "FEC File Version: %d.%d", "Opened FEC File %s", "Smacker Video Window" und die Smacker-Importe aus `smackw32.dll`).
- FEC-Kopf: `FEC` 0x01, dann big-endian 1, 3, 1 (Version 1.3) und eine Zahl (HI 21, LO 16). Danach folgt eine verschleierte Tabelle, deren Aufbau nicht ausgewertet ist. Die Smacker-Dateien stehen unverschlüsselt dahinter, mit gut 1 KB Abstand. `find_smacker_movies` sucht deshalb die Köpfe `SMK2`/`SMK4` der Reihe nach und springt jeweils um die Größe aus dem Smacker-Kopf weiter.
- Inhalt beider Dateien: drei Filme, alle `SMK2` mit 15 Bildern je Sekunde (66,66 ms) und komprimiertem 16-Bit-Stereoton mit 22.050 Hz. Film 0: 587 Bilder (39 s), Film 1: 2017 Bilder (134 s), Film 2: 772 Bilder (51 s). Das LO-Paket ist im ersten Film 10 Bilder länger.
- Zuordnung nach den Bildern, vermutet: 0 LOGO (Monolith-Logo mit Laser), 1 INTRO (Grunts auf der Wiese), 2 FINAL (Weltraum). Bilder: `<bilder>/re-gruntz/3265/`.

## Decoder

Nach der öffentlichen Formatbeschreibung (MultimediaWiki "Smacker"). ffmpeg `libavcodec/smacker.c` und `smackaud.c` dienten nur zum Nachlesen von Einzelheiten, übernommen ist nichts.

- Bitstrom mit dem niederwertigen Bit zuerst. Vier große Bäume (MMAP, MCLR, FULL, TYPE). Jeder hat zwei kleine 8-Bit-Bäume für das niedere und das hohe Byte und drei Escape-Werte. Deren Blätter liefern die zuletzt dekodierten Werte (Cache aus drei Werten, je Bild zurückgesetzt).
- Blockarten 0 MONO (zwei Farben, 16-Bit-Maske), 1 FULL (16 Pixel, SMK4 auch doppelt), 2 SKIP, 3 FILL. Lauflängen aus der Tabelle 1 bis 59, 128 bis 2048.
- Palette: 0x80 überspringt, 0x40 kopiert aus der alten Palette, sonst neue Farbe aus 6-Bit-Werten (`(v << 2) | (v >> 4)`).
- Ton: DPCM mit einem kleinen Baum je Kanal und Byte, Startwerte byteweise vertauscht. Unkomprimierter Ton wird ebenfalls gelesen.
- Falle beim Bau: In `lo.decode(b) | hi.decode(b) << 8` ist die Auswertungsreihenfolge in C++ nicht festgelegt. MSVC liest das hohe Byte zuerst, deshalb steht es in zwei Anweisungen.

## Wiedergabe

- Gesucht wird `MOVIEZ/GRUNTZ.FEC`, sonst `GRUNTZLO.FEC` (`find_movie_file`), zuerst im Spielordner, dann neben der Exe. Das Setup kopiert die Datei beim Installieren von der CD (jedes CD-Laufwerk mit `MOVIEZ\GRUNTZ.FEC`) oder aus dem Spielordner nach `<Installationsordner>\MOVIEZ` (`find_movie_source` in `setup/game_check`, still auch mit `/movies <ordner>`). Der Spielordner selbst wird nicht beschrieben, er kann unter Program Files liegen. Beim Deinstallieren wird die Kopie wieder entfernt. Fehlt die Datei, sind die Filmknöpfe gesperrt und es läuft kein Film.
- Beim normalen Start laufen LOGO und INTRO nur, wenn "Skip Intro Movies" aus ist (Karte 3424, Projektinhaber 06.12.2026): Einstellung in `options.ini` (`skip_intro`, Vorgabe an), auf der Optionsseite (vierte Zeile ON/OFF) und im Launcher (Haken); Startschalter `-skipintro` (immer überspringen) und `-intro` (Original-Modus, Filme laufen) gehen vor der Einstellung (`play_startup_movies`). Nie im Hintergrundmodus und nicht mit `-level` oder `-menu`. Esc oder Klick überspringt einen laufenden Film. Das Original hat dafür die Option "Skip Logo Movies".
- Moviez im Menü: INTRO, FINAL, LOGO; FINAL erst nach dem Sieg in Level 32 (`completed` in `progress.ini`, Karte 3456). Nach dem Sieg in Level 32 läuft FINAL vor dem Bootybildschirm (Reihenfolge vermutet).
- Bild im Takt der Bildrate, gleichmäßig aufs Bild gestreckt (nächster Nachbar), Ränder schwarz. Der Ton wird beim Start ganz dekodiert (Intro: rund 12 MB) und als ein Stück über `SoundSink::play_clip` gespielt. Klick oder Esc überspringt. Die Menümusik pausiert während des Films.

## Prüfung

- `movie_smacker_decode`: drei Filme gefunden, je ein Bild mit 200 bis 256 Farben, Tonlänge gleich Filmlänge.
- `movie_audio_matches_reference`: Der Ton aller drei Filme gleicht Probe für Probe der Dekodierung durch ffmpeg 7.1.1. Referenz ist `tests/data/movie_audio_ref.txt` mit Probenzahl, CRC32 gesamt und je Sekunde; nur Prüfsummen, kein Ton aus dem Spiel.
- `movie_video_matches_reference`: Jedes der 3376 Bilder gleicht als RGB der Dekodierung durch ffmpeg (Adler-32 je Bild aus `-f framecrc`, `tests/data/movie_video_ref.txt`). Der Abgleich fand zwei Fehler: 6-Bit-Farben werden als `(v << 2) | (v >> 4)` erweitert, nicht gerundet; bei mehreren Blättern mit demselben Escape-Wert gilt das letzte.
- `setup_find_movie_source`: GRUNTZ.FEC vor GRUNTZLO.FEC, Orte in der übergebenen Reihenfolge. Von Hand still installiert mit `/movies` (06.12.2026): Kopie nach `MOVIEZ` (119.597.073 Byte), die Engine fand sie neben sich, als der Spielordner keine hatte; Deinstallation entfernte sie wieder.
- `feature_menu_moviez`: INTRO wählbar, nach 2 s bei Bild 30, Esc führt zurück.
- Die Filmtests werden übersprungen, wenn die Filmdatei fehlt (CI, XP-Testrechner).
- Nicht geprüft: Lauf auf XP-Testrechner (XP), Geschwindigkeit des Decoders auf alter Hardware. Angehört wurde der Ton nicht, er ist aber probengleich mit ffmpeg.

## Offen

- FEC-Tabelle und die Namen darin, Dateien zwischen den Filmen (rund 1 KB).
- Zwischenfilme an weiteren Stellen (die Exe nennt `INTRO0`, `INTRO1`, `GAME_MOVIE`).
