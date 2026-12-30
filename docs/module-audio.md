# Modul audio: Ton, Stimmen, Musik (Meilenstein 5)

Ordner `engine/audio/`, Test `tests/test_audio.cpp`. WAV, Mischer und Tonausgabe kommen aus anvil (DirectSound 8 unter Windows, sonst SDL2), die Musik geht über `midiOut` (winmm), kein Miles (`MSS32.DLL` bleibt unbenutzt), kein Code aus `Gruntz.exe`.

## Aufbau

| Datei | Inhalt |
|---|---|
| `re/wave.h` (anvil) | `re::decode_wave` (a whole WAV as `re::SoundClip`, 16 bit interleaved), `re::WaveInfo::parse` (head and chunks), `re::encode_wav` (test files) |
| `mixer_config.h` | `mixer_config()`: the settings of `re::Mixer` (anvil, `re/mixer.h`) for device, recorder and tests: 22050 Hz, 32 sounds. The mixer knows no device and is thread safe |
| `audio_device.h/.cpp` | `AudioDevice`: `ClipCache` and `re::Mixer` behind `re::AudioOutput` (anvil, `re/audio_output.h`), mixed about 100 ms ahead. Without a sound card and with `GRUNTZ_BACKGROUND` it runs on silently. `position_ms` is what is audible: mixed minus `latency_seconds()` |
| `clip_cache.h/.cpp` | `ClipCache`: the WAV files of the archives, decoded once per path, a missing one logged once. No sound device; used by `AudioDevice` and the video recorder |
| `xmi.h/.cpp` | `xmi_to_smf`: XMI (Miles Extended MIDI) nach Standard-MIDI Format 0 |
| `midi.h/.cpp` | `MidiSong::parse` (SMF 0/1, Running Status, Tempo, SMPTE), `MidiSequencer` (Abspiellogik ohne Gerät: Schleife, Intro dann Thema, FOR/NEXT, Lautstärke über Controller 7, hängende Noten abschalten) |
| `music_player.h/.cpp` | `MusicPlayer`: `midiOutOpen(MIDI_MAPPER)` und `midiOutShortMsg`, eigener Taktgeber-Faden alle 2 ms nach der Leistungsuhr, `timeBeginPeriod(1)`; ohne MIDI-Gerät still weiter |
| `sound_table.h/.cpp` | Welche Musik und welche Töne wann: Levelmusik, Stimmen, Geräusche, Ambient-Objekte, ANI-Ereignisse |
| `re/lock.h`, `re/com_ptr.h` (anvil) | `re::Lock`/`re::LockGuard` (XP-tauglich), besitzender `re::ComPtr` |

Abhängigkeiten: `audio` → `assets` (nur `GameData`, `normalize_rez_path`) → `core`. `audio` kennt weder `scene` noch `game`.

## API (Kurzfassung)

```cpp
#include "audio/audio_device.h"
#include "audio/music_player.h"
#include "audio/sound_table.h"

GameData data(dir);
AudioDevice audio(data);                         // wirft nie wegen fehlender Soundkarte
re::SoundHandle h = audio.play("GAME/SOUNDZ/FLAGRISE", 1.0f);          // mit oder ohne .WAV
re::SoundHandle loop = audio.play("AREA1/SOUNDZ/AMBIENT/WATER", 0.2f, true);  // Schleife
audio.set_volume(loop, 0.1f); audio.set_pan(loop, -0.5f);
audio.stop(loop); audio.playing(h); audio.stop_all(); audio.set_master_volume(0.8f);
audio.play(voice_path(Voice::SelectGrunt, rand()));                 // Stimme aus GRUNTZ.VRZ

MusicPlayer music(data);                         // wirft nie wegen fehlendem MIDI-Gerät
const LevelMusic m = level_music_for_path("AREA1/WORLDZ/LEVEL1.WWD");
music.play_intro_then(m.intro, m.theme);         // Intro einmal, Thema in Schleife
music.play("STATEZ/MENU/MIDIZ/CHORD", false); music.stop(); music.set_volume(0.7f);
```

- `play` gibt 0 zurück, wenn die Datei fehlt oder unlesbar ist (einmal je Pfad ins Log), das Spiel läuft weiter. Kennungen werden nicht wiederverwendet; ein ausgespielter Ton meldet `playing() == false`.
- Ein `update()` im Spielfaden ist nicht nötig: Ton und Musik haben je einen eigenen Faden. Alle Aufrufe sind fadensicher.
- Sind mehr als 32 Töne aktiv, verdrängt ein neuer den ältesten ohne Schleife.
- `re::Mixer` lässt sich ohne Gerät benutzen (`render` in einen Puffer), `MidiSequencer` ohne MIDI-Ausgabe (`advance` mit eigener Senke).

### sound_table.h

| Funktion | Ergebnis | Herkunft |
|---|---|---|
| `level_music(area, level)`, `level_music_for_path(wwd)` | `AREAn/MIDIZ/INTRO<i>.XMI`, `AMBIENT<i>.XMI`, i = (level + 1) % 2, Training als Level 37 bis 40 | Exe `FUN_004da230`, an allen 36 Leveln des laufenden Originals bestätigt ([original-vergleich.md](original-vergleich.md)); Dizgruntled `game/Game.ts` rechnet `id%2` |
| `music::kMenuChord` usw. | übrige XMI | nach Datei- und Ordnernamen, vermutet |
| `voice_path(Voice, pick)` | 26 Stimmgruppen, 323 Dateien: Auswahl (normal, ärgerlich ab 3, wütend ab 5 Klicks), Befehl gut/schlecht/Angriff, Erscheinen, Ausgang, Gegner entdeckt, Geheimnisse, Stacheln, Tode, Werkzeuge, Schwimmring, König, Panik des Warlords | Dizgruntled `data/GruntVoices.ts`, `game/CommandController.ts`, Controller |
| `pickup_voice_path`, `megaphone_voice_path`, `area_trigger_voice_path` | `VOICES/PICKUPZ/<X>PICKUP<A/B>`, `VOICES/MEGAPHONEZ/<X>PHONEZ<A/B>`, `VOICES/AREATRIGGER/<CONFUSED/SCARED/TIMING><A..>` | Dizgruntled `PickupController`, `VoiceController` |
| `sound::k...` | 23 Geräusche (Flagge, Schalter, Teleporter, Schatz, Ausgang, Booty-Schleife, Menü) | Dizgruntled-Controller, `kSelect`, `kBadSelect`, `kMenuLoop` nach Namen vermutet |
| `death_sound_path(kind, pick)` | `GRUNTZ/SOUNDZ/DEATHZ/DEATHZ<ART>1A`, HOLE und SINK mit Varianten | Dizgruntled `DeathController`, `TileController`; ELECTROCUTE nach ANI-Ereignis |
| `static_hazard_sound_path(area)` | Gebiete 3, 8 LAVAGEYSER, 4 CANDLEUP, 5 TRAPDOOROPEN | Dizgruntled `data/AreaInfo.ts` |
| `ambient_sound_path(area, wwd.sound)`, `ambient_volume(damage)` | `AREAn/SOUNDZ/AMBIENT/<NAME>`, Lautstärke `damage/100*0,2` | Dizgruntled `buildLogic.ts` GlobalAmbientSound, `views/SoundView.ts` |
| `animation_event_sounds(event, area)` | Tonpfade aus dem Ereignistext eines ANI-Bilds | belegt am Archiv, siehe unten |

Ambient-Objekte (`GlobalAmbientSound`): `move_rect.left/top` = Spielzeit min/max, `right/bottom` = Pausenzeit min/max in ms; Pause 0 heißt Dauerschleife (Dizgruntled `SoundController`, `SoundView`). Die Lautstärke nach Abstand zur Bildmitte rechnet Dizgruntled `SoundManager.flush` aus dem Rechteck `min_x..max_x`, `min_y..max_y`; das gehört in die Spiellogik und ist hier nicht eingebaut.

## Formatbefunde

### WAV (belegt, gezählt in `audio_wav_formats`)

| Archiv | Anzahl | Format |
|---|---|---|
| GRUNTZ.REZ | 513 | PCM 8 Bit mono 22050 Hz |
| GRUNTZ.REZ | 5 | PCM 16 Bit stereo 22050 Hz |
| GRUNTZ.REZ | 2 | PCM 16 Bit mono 22050 Hz |
| GRUNTZ.REZ | 2 | PCM 8 Bit mono 11025 Hz |
| GRUNTZ.REZ | 1 | PCM 8 Bit stereo 22050 Hz |
| GRUNTZ.VRZ | 1517 | PCM 8 Bit mono 22050 Hz |

Alle 2040 Dateien sind RIFF/WAVE mit Formatkennung 1 (PCM), kein ADPCM, keine anderen Kennungen. Blockfolge `fmt ` `data`, bei zwei Dateien `fmt ` `fact` `data`. Zusammen 4846 s, die längste ist `AREA6/SOUNDZ/AMBIENT/AMBIENT6LOOP.WAV` mit 20,1 s. Deshalb mischt der Mischer in 22050 Hz: 2038 von 2040 Dateien müssen nicht umgerechnet werden. Die Menümusik liegt als WAV vor (`STATEZ/MENU/SOUNDZ/MENU.WAV`, 1,4 MB), Titel ebenso (`STATEZ/ATTRACT/SOUNDZ/TITLE*.WAV`).

### XMI (belegt, alle 37 in `audio_xmi_to_smf`)

- Aufbau: `FORM XDIR` mit `INFO` (u16 LE Zahl der Stücke), dann `CAT XMID` mit je einem `FORM XMID` je Stück, darin `TIMB` und `EVNT`. IFF-Längen big-endian. Alle 37 Dateien: genau ein Stück, alle mit `TIMB`, keine mit `RBRN`.
- Ereignisse: Pausen als Summe von Bytes unter 0x80, Note On mit Anschlag und Dauer (VLQ) statt Note Off, kein Running Status. Meta: SMPTE-Versatz (0x54), Taktart (0x58), Tempo (0x51), Endmarke; die beiden MONOLITH-Dateien zusätzlich Port (0x21) und Tonart (0x59). Kein SysEx.
- Jede Datei hat genau ein Tempo-Ereignis am Anfang (375.000 bis 789.473 µs je Viertel), keine Controller 116/117 (FOR/NEXT). Controller: 0, 32 (Bank), 7 (Lautstärke), 10 (Balance), in AREA5/AMBIENT1 auch 1.
- Zeitbasis: ein XMI-Takt ist 1/120 s, unabhängig vom gespeicherten Tempo. Vermutet, aber durch zwei unabhängige Quellen gestützt (ScummVM `midiparser_xmidi.cpp` setzt 60 PPQN und Tempo fest auf 500.000; OpenClaw `XmiFile.cpp` kommt rechnerisch auf dieselben 120 Hz). Das Ergebnis passt: Intros 6,7 bis 11,7 s, Themen 148,6 bis 226,5 s (Liste im Testlauf). Die SMF trägt 60 PPQN und Tempo 500.000, ein SMF-Takt ist ein XMI-Takt.
- Einige Stücke sind doppelt: AREA3/AMBIENT0 = AREA6/AMBIENT1, AREA4/AMBIENT0 = AREA7/AMBIENT0, AREA5/AMBIENT1 = AREA1/AMBIENT0 = CREDITZ/PLAY, AREA4/INTRO0 = AREA7/INTRO0 und weitere (gleiche Länge und Notenzahl, teils bytegleich).
- Die vorab gewandelten MIDs in Dizgruntled (`client/assets/music/A1_A0.MID` ...) haben 97 PPQN und andere Längen als unsere Wandlung; die Zuordnung zu den XMI ist dort nicht eindeutig (z. B. `A7_I2` statt `A7_I1`). Sie wurden nur zum Vergleich gelesen.

Quellen fürs Formatwissen, nur gelesen, kein Code übernommen: ModdingWiki "XMI Format" (https://moddingwiki.shikadi.net/wiki/XMI_Format), ScummVM `audio/midiparser_xmidi.cpp` (GPL), OpenClaw `libwap/XmiFile.cpp` (im GPL-Projekt). SMF nach der MIDI-1.0-Spezifikation (Standard MIDI Files 1.0).

### ANI-Ereignisse (belegt)

515 Bilder in 660 ANI tragen ein Ereignis mit zusammen 651 Tonnamen, alle 651 finden ihre WAV. Schema wie bei Bildverweisen: `GAME_X` = `GAME/SOUNDZ/X`, `LEVEL_X` = `AREAn/SOUNDZ/X` (Gebiet des Levels), `GRUNTZ_A_B` = `GRUNTZ/SOUNDZ/A/B` (`GRUNTZ_WARLORDZ_KING_HEADTURN` = `GRUNTZ/SOUNDZ/WARLORDZ/KING/HEADTURN`). Mehrere Namen in einem Ereignis sind mit Leerzeichen getrennt, z. B. `LEVEL_BIRDHAZARDFLY1 LEVEL_BIRDHAZARDFLY2 ...`; dass das Spiel einen davon zufällig wählt, ist vermutet. Häufigstes Ereignis: `GRUNTZ_NORMALGRUNT_EYEBLINK` (27 Bilder). Damit kommen Schritte und Werkzeuggeräusche aus den Animationen, nicht aus einer eigenen Tabelle.

### Ambient-Objekte (belegt)

231 `GlobalAmbientSound`-Objekte in allen 61 Leveln, alle finden ihre WAV, 184 davon als Dauerschleife. Zwei Objekte in AREA6 nennen `LEVEL_AMBIENT_AREA6LOOP`, im Archiv liegt nur `AMBIENT6LOOP`; `ambient_sound_path` lenkt um (Dizgruntled `getWorldRez.ts` beschreibt dieselbe Lücke). Mehrspielerlevel unter `GAME/` nutzen Gebietsgeräusche; das Gebiet ergibt sich aus ihrem `LEVEL`-Bildverweis.

### Abweichung von Dizgruntled (belegt)

`DeathController` nennt für den Karaoke-Tod `VOICES/GRUNTZ/NORMALGRUNT/DEATH/KARAOKE<A..I>`, die Dateien liegen aber unter `VOICES/DEATHZ/KARAOKE<A..I>`. Die Tabelle nimmt den Archivpfad.

## Music on Linux

Windows plays through `midiOut`, macOS through Apple's DLS synthesizer. Linux has neither, so `engine/audio/sf2_synth_linux.cpp` plays the sequencer's messages with [TinySoundFont](https://github.com/schellingb/TinySoundFont) and the sounds of `TimGM6mb.sf2`. The build fetches both (`cmake/LinuxMusic.cmake`) and puts the SoundFont next to `gruntz`, so the player installs and looks for nothing. Licences: [THIRD_PARTY.md](../THIRD_PARTY.md).

- The music has its own SDL device (44100 Hz). Its callback moves the sequencer in steps of 2 ms, there is no clock thread.
- Level: -3 dB, with a soft limit above 0.7 of full scale. Measured on all 37 pieces without the limit, the short ones (MONOLITH, CURSE, CHORD, intros) peak at up to 4.6 times full scale at that gain. The level pieces stay about 3 dB below the DLS synthesizer with the `gm.dls` of Windows. Nobody has listened to it yet.
- Without the SoundFont the sequencer runs silently and the log says why.
- Tests: `tests/test_music_linux.cpp` (`sf2_note`, `sf2_level_music`, `sf2_loud_piece`): the output of the callback's path is not silent and not cut off.
- The video recorder (`app/recorder.cpp`) still needs a DLS bank and records no music on Linux.
- Not chosen: FluidSynth (LGPL, a new library to install, sounds only from a distro package); GeneralUser GS (32 MB, its license asks not to link to the download); FluidR3 GM (MIT, 148 MB).

## Prüfung

`uv run --no-project python -I tools/build.py` baut mit `/W4 /WX` sauber und lässt alle Tests laufen. `tests/test_audio.cpp` hat 5 Fälle mit 47 Prüfungen, gegen die echten Archive und ohne Tongerät:

- `audio_wav_formats`: alle 523 + 1517 WAV lesbar und nach 16 Bit gewandelt, Formatzählung wie oben, kaputte WAV wird abgelehnt.
- `audio_xmi_to_smf`: alle 37 XMI zu gültigem SMF (Format 0, eine Spur, 60 PPQN, Endmarke), je Note On genau ein Note Off, Länge = Takte/120, alle zwischen 1 und 300 s, Intros unter 15 s, Themen über 2 min. Schreibt die AREA1- und Menüstücke als `.MID` nach `.local/audio/` zum Anhören.
- `audio_mixer`: zwei künstliche Töne gemischt = Summe der Einzeltöne (exakt), mono/stereo, Balance, Schleife nahtlos, Ende, 11025 Hz doppelt so lang, Begrenzung, Höchstzahl. Dann echte Töne (`SELECTGRUNT1A` aus VRZ, `FLAGRISE` und die Booty-Schleife aus REZ): Mischung = Summe, als `.local/audio/mix_test.wav` geschrieben und wieder gelesen.
- `audio_sequencer`: AREA1 Intro spielt 8,66 s mit allen 106 Noten, danach das Thema in Schleife mit allen 918 Noten je Durchlauf, Lautstärke über Controller 7, Stopp ohne hängende Noten, FOR/NEXT mit 2 Durchläufen und endlos an einer handgebauten SMF.
- `audio_sound_table`: jeder Pfad der Tabellen liegt im Archiv (323 Stimmen, alle Geräusche und Musik), alle Ambient-Objekte und alle ANI-Ereignisse aufgelöst.

Gerätepfad auf dem Entwicklungsrechner (Windows 11) kurz geprüft: `gruntz.exe -music AREA1/MIDIZ/INTRO1 -sound GAME/SOUNDZ/FLAGRISE -quit 2` öffnet DirectSound und den MIDI-Mapper, schreibt 2,0 s ohne Aussetzer (Log heute: `Audio: 2.0 s delivered, 0 underruns`), beendet sich mit 0. Angehört wurde nichts. `dumpbin /imports` zeigt nur `DSOUND.dll` (`DirectSoundCreate8`) und `WINMM.dll` (`midiOut*`, `timeBeginPeriod/timeEndPeriod`) zusätzlich, beides auf XP SP3 vorhanden.

## Offene Punkte

- Erledigt (Karte 3267, 06.12.2026): ANI-Ereignistöne auch für Levelobjekte und Effekte (`LevelPlay::object_animation_sounds`, Objekte im Bild und zwei Kacheln darum, `LevelView::animated_in`). Über alle 32 Level an der Startkamera in 6 s: 244 Objekttöne in 8 Leveln, alle Dateien vorhanden (Test `feature_object_sounds`).
- Geprüft und offen gelassen (Karte 3267): Für `VOICES/DEATH<KING|...>`, `VOICES/CURSOR`, `VOICES/GIVETOY`, `VOICES/CHECKPOINT`, `VOICES/ENEMYSELECT` nennt Dizgruntled keinen Anlass (nur auskommentierte Hinweise in `InputController.ts`), eine Zuordnung wäre geraten. Ebenso die `TIMB`-Blöcke und die Musikzuordnung: ohne Vergleich mit dem Original nicht belegbar.
- Hörprobe auf dem XP-Testrechner (XP, echte Soundkarte, "Microsoft GS Wavetable SW Synth") steht aus: Klang, Tempo der Musik, Latenz.
- Instrumente: Die XMI tragen `TIMB`-Blöcke (Bank/Patch für Miles). Wir schicken nur die Program-Change- und Bank-Controller der Stücke an den GM-Synthesizer; ob Gruntz eigene Klänge (DLS) mitbringt, ist nicht untersucht.
- Ob das Original zwischen Thema-Wiederholungen eine Pause macht, ist offen (Dizgruntled wartet 1 s, wir spielen nahtlos).
- Raumklang nach Abstand zur Kamera (Dizgruntled `SoundManager.flush`) gehört in die Spiellogik; `set_volume`/`set_pan` sind dafür da.
- Welche Stimme bei welchem Werkzeug genau kommt (Werkzeug benutzen, Aufheben aller Spielzeuge, Stimmen der Warlords unter `VOICES/DEATH<KING|NAPOLEAN|PATTON|VIKING>`, `VOICES/CURSOR`, `VOICES/GIVETOY`, `VOICES/CHECKPOINT`, `VOICES/ENEMYSELECT`), ist nur teilweise erfasst; die Tabelle deckt die Fälle aus Dizgruntled ab.
- `music::kCurse` (31 s) und die Zuordnung der Menü- und Abspannmusik sind nach Namen vermutet.

## Integration

- `engine/CMakeLists.txt` links `anvil::audio` (WAV, mixer), `anvil::win32` (DirectSound) or `anvil::sdl`, and `winmm` for the music.
- `app/main.cpp`: nur zwei Optionen zum Ausprobieren, `-music <xmi>` (Schleife) und `-sound <wav>` (Schleife), sonst unverändert. Für das Spiel: `AudioDevice` und `MusicPlayer` nach dem Fenster anlegen, beim Levelstart `music.play_intro_then(level_music_for_path(path))`, `GlobalAmbientSound`-Objekte über `ambient_sound_path` starten, ANI-Ereignisse beim Bildwechsel über `animation_event_sounds` abspielen, Stimmen bei Auswahl und Befehl über `voice_path`.
- Prüfdateien schreibt der Test nach `.local/audio/` (gitignored).

### Stand nach der Integration (engine/flow, `docs/module-flow.md`)

- Dieses Paket ist unverändert. `app/audio_sink` legt `AudioDevice` und `MusicPlayer` einmal an (`DeviceSink`): XMI über MIDI, WAV-Musik (Titel, Menü, Booty) als Tonschleife mit Lautstärke 0,7.
- Levelmusik über `level_music_for_path`, Frontend-Musik aus `Frontend::music`, Menütöne aus `take_sounds`, Spielereignisse (`Sound`, `Voice`) aus `Game::take_events`, ANI-Ereignistöne der Grunts über `animation_event_sounds`, `GlobalAmbientSound` über `ambient_sound_path`/`ambient_volume` mit Spiel- und Pausenzeit. `voice_path` und die Tabellen `sound::k...` braucht die Integration nicht direkt, die Logik nennt ihre Pfade selbst.
- XP-Testrechner (XP SP3, 30.11.2026): DirectSound 22050 Hz und MIDI-Mapper öffnen ohne Fehler (Log `Ton: DirectSound`, `Musik: MIDI`); die Hörprobe steht weiter aus.
- `-music` und `-sound` laufen weiter über `app/preview.cpp`.
