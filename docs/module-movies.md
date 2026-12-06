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
- Palette: 0x80 überspringt, 0x40 kopiert aus der alten Palette, sonst neue Farbe aus 6-Bit-Werten (auf 8 Bit gerundet).
- Ton: DPCM mit einem kleinen Baum je Kanal und Byte, Startwerte byteweise vertauscht. Unkomprimierter Ton wird ebenfalls gelesen.
- Falle beim Bau: In `lo.decode(b) | hi.decode(b) << 8` ist die Auswertungsreihenfolge in C++ nicht festgelegt. MSVC liest das hohe Byte zuerst, deshalb steht es in zwei Anweisungen.

## Wiedergabe

- Die Datei wird unter `<Spielordner>/MOVIEZ/GRUNTZ.FEC` gesucht, sonst `GRUNTZLO.FEC` (`find_movie_file`). Sie muss von der CD dorthin kopiert werden. Fehlt sie, sind die Filmknöpfe gesperrt und es läuft kein Film.
- Beim normalen Start laufen LOGO und INTRO, nicht im Hintergrundmodus und nicht mit `-level` oder `-menu`. Das Original hat dafür die Option "Skip Logo Movies", die hier fehlt.
- Moviez im Menü: INTRO, FINAL, LOGO. Nach dem Sieg in Level 32 läuft FINAL vor dem Bootybildschirm (Reihenfolge vermutet).
- Bild im Takt der Bildrate, gleichmäßig aufs Bild gestreckt (nächster Nachbar), Ränder schwarz. Der Ton wird beim Start ganz dekodiert (Intro: rund 12 MB) und als ein Stück über `SoundSink::play_clip` gespielt. Klick oder Esc überspringt. Die Menümusik pausiert während des Films.

## Prüfung

- `movie_smacker_decode`: drei Filme gefunden, je ein Bild mit 200 bis 256 Farben, Tonlänge gleich Filmlänge.
- `feature_menu_moviez`: INTRO wählbar, nach 2 s bei Bild 30, Esc führt zurück.
- Beide werden übersprungen, wenn die Filmdatei fehlt (CI, XP-Testrechner).
- Nicht geprüft: Ton angehört (Drosselung, kein Ton auf Build-Rechner), Lauf auf XP-Testrechner (XP), Geschwindigkeit des Decoders auf alter Hardware.

## Offen

- Setup kopiert `MOVIEZ` nicht von der CD.
- FEC-Tabelle und die Namen darin, Dateien zwischen den Filmen (rund 1 KB).
- Option "Skip Logo Movies", Zwischenfilme an weiteren Stellen (die Exe nennt `INTRO0`, `INTRO1`, `GAME_MOVIE`).
