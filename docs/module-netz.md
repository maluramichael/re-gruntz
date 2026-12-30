# Modul netz: Mehrspieler über das Netz (Karte 3440)

Stand 07.12.2026. Bis zu vier Spieler spielen eine Battlez-Karte, jeder Platz ist ein Mensch, ein Computer oder leer. Eigenes Lockstep über TCP (Winsock 2). Mit dem Netzspiel des Originals (DirectPlay) ist das nicht kompatibel und soll es nicht sein. Belegt ist vom Original nur der Befund aus Karte 3406: DirectPlay mit Lockstep und Out-of-Sync-Prüfung, Host-Dialog mit Spielername und Spielname, Start-Dialog mit vier Plätzen, Spieler rauswerfen. Alles Weitere hier ist eigene Festlegung.

Geprüft ist es unter Windows 11 in einem Prozess und mit zwei Prozessen auf 127.0.0.1. **Nicht geprüft:** zwei Rechner im LAN, Windows XP, die Firewall-Abfrage beim ersten Host, Ruckeln und Verzögerung einer echten Leitung.

## Bedienung

- Hauptmenü MULTIPLAYER, dann HOST oder JOIN.
- HOST: Name tippen, Karte anklicken (die acht Karten aus `GAME/MULTI`, byteidentisch zu `GAME/BATTLEZ` ohne die Übung, danach die [eigenen Karten](#maps-of-the-custom-folder-gru-7629); ab neun Karten blättert MORE MAPZ). Es folgt die Lobby.
- JOIN: ein offenes Spiel aus der Liste anklicken (siehe [Open games](#open-games-the-list-in-the-game-gru-7082)), oder Name und Adresse tippen (`192.0.2.20` oder `192.0.2.20:28800`), CONNECT oder Enter. Tippen geht mit Buchstaben, Ziffern, Punkt, Minus, Doppelpunkt (Adresse) bzw. Leerzeichen (Name) und Rückschritt.
- Lobby: Der Host wechselt mit Klick die Karte, MaxGruntz und die Plätze 2 bis 4 (OPEN, COMPUTER EASY, NORMAL, DIFFICULT, NONE). Klick auf einen Mitspieler wirft ihn raus. START geht, sobald mindestens ein Gegner da ist; offene Plätze bleiben leer.
- Startschalter: `-host` (mit `-level GAME/MULTI/<Karte>` oder `-level CUSTOM/<Datei>`, Unterstrich statt Leerzeichen), `-join <adresse[:port]>`, `-port`, `-name`, `-lobby`. Im Launcher auf der Seite Online.
- Der Host braucht den TCP-Port (Vorgabe 28800) offen, Windows fragt beim ersten Mal nach. Für Spieler aus dem Internet muss der Router des Hosts diesen TCP-Port weiterleiten.

## Aufbau

```
engine/net     Link (TCP oder Speicher), Protokoll, MatchHost und MatchClient (Lobby und Lockstep)
               kennt weder Spiel noch Fenster
engine/flow    net_game (Befehle übersetzen, Spiel als net::Simulation), session_net (Menü, Start, Ende),
               online_lobby and session_online (list of open games), chat and session_chat (chat lines)
engine/game    Befehle mit Team, Befehlssenke, Prüfsumme, mehrere Menschen
```

Ablauf eines Befehls: Die Oberfläche ruft wie immer `Game::select`, `command_move` usw. auf. Im Netzspiel hat das Spiel eine Senke (`set_command_sink`): die Funktion ändert nichts, sondern reicht den Befehl weiter. Der Mitspieler schickt ihn an den Host. Der Host legt ihn in den nächsten Zug. Alle Rechner, auch der Host, führen ihn vor diesem Zug mit `Game::apply` aus.

## Lockstep

- Stern um den Host. Ein Zug sind 100 ms Spielzeit (10 Schritte zu 10 ms).
- Der Host erzeugt einen Zug, wenn seine eigene Rechnung ihn braucht, und schickt ihn an alle. Niemand rechnet einen Zug, den er nicht hat.
- Ein Befehl wirkt also nach dem Hin- und Rückweg plus höchstens einem Zug (beim Host selbst: höchstens ein Zug).
- Der Host läuft einem Mitspieler höchstens 20 Züge (2 s) voraus, dann wartet er und das Spiel zeigt "Waiting for <Name>...". Wer Züge auf Halde hat, rechnet schneller, bis sie abgebaut sind.
- Nach jedem Zug meldet der Mitspieler `Ack` mit seiner Prüfsumme. Der Host vergleicht sie mit der eigenen desselben Zugs. Weichen sie ab, beendet er die Partie für alle: "Out of sync. The game was ended."
- Vor dem ersten Zug vergleicht der Host die Prüfsumme des frisch geladenen Levels. Weicht sie ab, wird der Mitspieler getrennt ("different version").

## Leitung und Nachrichten

Eine Nachricht auf TCP ist 2 Byte Länge (little-endian, 1 bis 4096) und der Inhalt. Das erste Byte ist die Art. Zahlen little-endian, Zeichenketten als Längenbyte und druckbares ASCII.

| Art | Richtung | Inhalt |
|---|---|---|
| 1 Hello | an den Host | u32 Kennung `RGZ1`, u16 Protokollversion (`kProtocolVersion`), Name (bis 16) |
| 2 Welcome | vom Host | u8 eigener Platz |
| 3 Lobby | vom Host | Karte (bis 80), u8 MaxGruntz (1 bis 15), je Platz u8 Art und Name, u32 Größe und u32 FNV-1a der Kartendatei |
| 4 Start | vom Host | wie Lobby |
| 5 Ready | an den Host | u32 Prüfsumme des geladenen Levels |
| 6 Input | an den Host | u8 Anzahl, je Befehl u8 Team, u8 Art, u8 add, vier i32 |
| 7 Turn | vom Host | u32 Zugnummer, dann wie Input |
| 8 Ack | an den Host | u32 Zugnummer, u32 Prüfsumme |
| 9 Desync | vom Host | u32 Zugnummer |
| 10 Left | vom Host | u8 Platz, der gegangen ist |
| 11 Bye | beide | u8 Grund (voll, läuft schon, Version, rausgeworfen, Karte, Daten, Zeit ...) |
| 12 Ping | both | u32 clock of the sender |
| 13 Pong | both | u32 the stamp of the Ping, sent back at once |
| 14 MapCheck | to the host | u32 size and u32 FNV-1a from the Lobby message, u8 whether the own map is the same |
| 15 Chat | both | u8 seat, text (1 to 80 characters). The host passes it on with the seat of the connection it came from, see [Chat](#chat-gru-7631) |

Die Befehlsart ist der Buchstabe aus `GameCommand::Kind` (S, R, C, M, U, T, G, D, X, Z, H, W, K, Q). Neu ist Q (Resign, aufgeben).

## Fristen

| Wartet auf | Frist |
|---|---|
| Hello nach der Verbindung (Host) | 5 s |
| Welcome (Mitspieler) | 10 s |
| Ready nach Start (Host) | 60 s |
| erster Zug (bereiter Mitspieler) | 90 s |
| Quittung, während der Host deshalb steht | 20 s |
| irgendetwas vom Host, während Züge fehlen | 30 s |

Wer das Fenster festhält oder verschiebt, hält unter Windows seine Hauptschleife an. Das übrige Netzspiel wartet dann; nach 20 s bzw. 30 s wird getrennt.

## Misstrauen gegenüber dem Gegenüber

- `decode` prüft Länge, Anzahl, Art, Team, Platz, Zeichen und lehnt auch Überhang ab. Jeder Verstoß trennt die Verbindung, nichts wirft nach außen.
- Das Team eines Befehls setzt der Host nach dem Platz der Verbindung; was im Paket steht, zählt nicht.
- The same holds for the seat of a chat line. One player gets at most one line per 0.5 s through, and 10 at once; the host drops the rest without a word. A chat line does not count as a sign of life of the host.
- `Game::valid_command` prüft Art und Werte (Koordinaten im Level, Plätze 0 bis 11, Öfen). Der Host trennt, wer Unmögliches schickt; ein Mitspieler trennt, wenn der Zug des Hosts Unmögliches enthält.
- Die Spiellogik lehnt fremde Gruntz, Erschaffungspunkte, Öfen und Maschinenplätze ab.
- Grenzen: 32 Befehle je Spieler und Zug (der Rest wartet), 256 wartende, 8 Verbindungen ohne Anmeldung, 4096 Byte je Nachricht, 256 KB Puffer je Verbindung.
- Vom Gegenüber wird nichts auf die Platte geschrieben. Die Karte muss im eigenen Archiv unter `GAME/MULTI` oder `GAME/BATTLEZ` oder im eigenen Ordner `Custom` liegen und nach Größe und Prüfsumme gleich sein, sonst lehnt der Mitspieler ab. Der Name vom Host wird nur mit den Dateinamen im eigenen Ordner `Custom` verglichen und nie Teil eines Pfads.

Nicht abgedeckt: Verschlüsselung, Anmeldung mit Kennwort, Schutz gegen Mitlesen. Wer die Adresse kennt und einen offenen Platz findet, kommt herein; der Host kann ihn rauswerfen. Ein zugelassener Mitspieler mit verändertem Programm kann alles sehen (jeder rechnet das ganze Spiel) und mit vielen Befehlen die Wegsuche belasten.

## Chat (GRU-7631)

Enter opens a line in the lobby and in the running match, Enter again sends it, Esc closes it without sending. Everybody reads `name: text` in the colour of the player. While the line is open, no key and no click on the box reaches the menu or the hotkeys of the level; the match goes on, and the mouse still works beside the box. There is no chat in single player.

Chat runs beside the lockstep: it is no command, is not part of a turn and does not change the checksum, so it also works while the match waits for a player. What somebody writes is never put into the log or into the match report.

What the original does, read in the program (`Gruntz.exe` 1.01, not watched running):

| In the original | Source |
|---|---|
| Enter opens the box. While it is open it takes every key, Esc closes it and throws the text away, Enter sends and closes. Enter on an empty line does nothing | `0x004cbcf0`, `0x00421e40`, `0x00421d70` |
| At most 80 characters, Backspace deletes the last one, the caret blinks every 200 ms | `0x00421d70`, `0x00421e70` |
| The box is the picture `GAME/IMAGEZ/CHATBOX` at the bottom left of the playfield, the wide one with the side bar folded; black text of 12 pixels, of a long text the end is visible; clicks on it are swallowed | `0x00420f50`, `0x00420540`, `0x004218f0`, `0x00421150` |
| The line goes to all players as `name: text`, the sender sees it at once | `0x004bb180` |
| The others hear `GAME/SOUNDZ/CHAT` in the level, not in the lobby | `0x004b9740` |
| Lines stand at the top left of the playfield, at most 8, wrapped, in the colour of the player (orange, green, blue, red) with a black shadow. The oldest goes after 5 s, after 3 s while four or more stand there | `0x00421bb0`, `0x00421cd0`, `0x004222b0`, the times at `0x0048478b` |

Our own choice:

- The lobby of the original is a Windows dialog with an edit field, a Send button and a list that stays (`0x004be430`, `0x004bb3d0`). Here the lobby uses the same box and the same lines as the level, they go away there too, and `Enter: chat` stands at the bottom right.
- In the lobby Enter still presses a button that was chosen with the arrow keys.
- Only printable ASCII, because our fonts and the protocol have nothing else. The original takes every character from 0x20.
- Our font `TINY.FNT` instead of Arial, which not every system has.
- The limit against floods, see [Misstrauen gegenüber dem Gegenüber](#misstrauen-gegenüber-dem-gegenüber).
- The original also opens the box in single player, for cheat words, and shows stars while Ctrl is held (`0x004205d0`, `0x004220b0`). Not built.

Code: `engine/flow/chat.*` (line, list, drawing), `engine/flow/session_chat.cpp` (keys, when it is there), `Match::chat` and `MatchHost::relay_chat` in `engine/net/match.cpp`, `Window::take_text`.

## Maps of the Custom folder (GRU-7629)

The host can choose a level of `<game folder>/Custom`. Its name on the wire is `CUSTOM/<file name>` (`engine/assets/custom_levels.*`). Nothing is transferred: every player needs the same file in the own folder.

- **Listed** is a `.wwd` file that can be read, has "Battlez" in the name in its header (the same rule as for the archive), tiles of 32 pixels, and a creation point for team 0 and at least one more team. File names have to be plain ASCII and at most 72 characters long, extension included. A broken file is left out, the log names it without its folder.
- **The same check on both sides:** `own_net_map` (`engine/flow/net_game.*`) finds the file, checks it and gives size and hash, for the host and for the players. Upper and lower case of the file name do not matter.
- **In the lobby** the host sends size and hash with the map, and each player answers with `MapCheck`. Without the file the player reads `Put <name> into your Custom folder.`, with another file that it differs. The host sees `NO MAP` on that seat and cannot start until the player has the file, is removed, or another map is chosen. The player's game looks again every 2 s, so nobody has to join again.
- **At the start** every player checks once more. A file changed since then ends the match for that player with the same message. A player who has not answered yet does not hold up the start.

## Mehrere Menschen in der Spiellogik

- Drei verschiedene "Teams": das Team eines Befehls (`GameCommand::team`), die Regel "hier spielt ein Mensch" (`Game::is_human`, Questz: Team 0, Battlez: Platz ohne Computer) und das lokale Team (`set_local_team`). Das lokale Team ist reine Anzeige und liegt in `Game`, nicht in `Game::Impl`; die Regeln können es nicht lesen.
- Auswahl und Grunt-Maschine gibt es je Team.
- Die Partie endet, wenn kein Mensch oder höchstens ein Team übrig ist. Jeder sieht aus seiner Sicht Sieg oder Niederlage. Wer ausscheidet, während andere weiterspielen, schaut zu ("You are out. Press Esc to leave.").
- Wer die Partie verlässt oder die Verbindung verliert, dessen Team gibt auf (Befehl Resign in einem Zug): seine Gruntz sprengen sich.
- Verlässt der Host die Partie, endet sie für alle.
- Antworten auf Befehle (Stimmen) hört nur, wer befohlen hat; den Blick des Spions in die Kiste sieht nur sein Team.

## Im Netzspiel abgeschaltet

Pause, Speichern, Laden, Neustart, Kontrollpunkt, Destruct, Hilfebücher, `-speed`, `-record` und die Skripthilfen `teleport` und `give`. Die Knöpfe der Seitenleiste dafür sind noch gezeichnet, tun aber nichts. Rückfrage, Optionz und Hilfe halten das Spiel nicht an.

Die Auswahl kommt erst mit einem Zug an. Wer innerhalb dieser Zeit (im LAN gut 0,1 s) nach der Auswahl mit links klickt, gibt noch einen Laufbefehl statt des Werkzeugbefehls.

## Prüfsumme

FNV-1a über Spielzeit, Zufallsgenerator, Aufgabenwarteschlange (Anzahl und laufende Nummer), Kacheln, Gruntz (Platz, Weg, Aktion, Leben, Ausdauer, Werkzeug, Spielzeug, Powerup, KI), Gegenstände, Pfützen, Erschaffungspunkte, Forts, Geschosse, Zeitbomben, Wurmlöcher, Kugeln, Schleime, Ziegel, Schalter und je Team Brunnen, Öfen, Statistik, Flüche, Auswahl und Maschine. Nicht enthalten: Ereignisse, Bildänderungen, alles Lokale. Was nicht drin ist, fällt erst auf, wenn es sich auf etwas davon auswirkt. Wer der Spiellogik neuen Zustand gibt, nimmt ihn in `Game::checksum` auf.

## Tests

| Datei | Prüft | Spieldaten |
|---|---|---|
| `tests/test_net.cpp` | Protokoll samt abgeschnittener, überlanger und zufälliger Pakete; Lockstep mit einer Ersatzsimulation über Speicher (3000 Züge, drei Spieler) und TCP auf 127.0.0.1 (1000 Züge); Abweichung, Weggang, Rauswurf, volle Lobby, feindliche Gegenüber, Warten und Trennen; chat with a false seat and a flood | nein, läuft auf GitHub |
| `tests/test_multiplayer.cpp` | fremde Gruntz, fünf Spielstände mit verschiedenem lokalem Team über 900 Züge gleich, Partieende, Befehlssenke | ja |
| `tests/test_net_session.cpp`, `tests/test_net_chat.cpp` | zwei Sessions in einem Prozess vom Menü bis zur Statistik, über Speicher und TCP, Out of sync, Verlassen, abweichende Karte, Textfelder, maps of the Custom folder (same, missing, changed; `net_custom_map_files` with broken files and hostile names needs no game data), chat in lobby and level (`flow_net_chat_...`) | ja |

Die Tests lauschen nur auf 127.0.0.1. Die Engine tut das im Hintergrundmodus ebenfalls, erzwungen an der Stelle, die den Port öffnet.



## When joining fails (GRU-7148)

The player stays on the JOIN page with the list. The reason stands at the bottom until the next click or key. A long one moves BACK up and takes the place of the last rows. Whoever was already in the lobby of the host goes back to MULTIPLAYER as before.

On macOS an address of the home network that fails at once with errno 65 (`EHOSTUNREACH`) means that the system blocks the program, see [macos.md](macos.md#local-network). The game says so (`blocks_local_network` in `engine/net/tcp.h`).

## Lobby-Server (Sitzungsliste, Karte 3780)

Ein kleiner UDP-Server zeigt an, wer gerade ein Netzspiel hostet. Er leitet nie Spielverkehr weiter; die Spieler verbinden sich danach direkt per IP (TCP, wie oben). Er speichert nichts auf der Platte.

- **Ablauf:** Der Host meldet seine Sitzung an (`Register`) und frischt sie alle 10 s auf, nach 30 s ohne Lebenszeichen fällt sie aus der Liste. Spieler holen die Liste in Seiten zu 8 (`List`, `Listing`) und lassen sich beim Beitreten vermitteln (`Join`, `JoinInfo`, `Introduce`: der Host bekommt die Adresse des Spielers und schickt ihm ein Paket, damit hinter NAT das Loch aufgeht).
- **Protokoll:** Die Pakete liegen in anvil (`re/lobby_protocol.h`, `re/wire.h`), `engine/net/lobby_protocol.h` legt nur die Werte dieses Spiels fest (`kSpec`) und reicht durch. Ein Datagramm bis 1200 Byte, little-endian, Kennung `GZLB`, Vorgabeport UDP 26201. Eigenes Protokoll, kein Nachbau des abgeschalteten Online-Dienstes des Originals. `SessionInfo` trägt Schlüssel, Spielerzahl, Höchstzahl, Spielart (`mode`, 1 = Battlez), Programmfassung und Namen.
- **Schutz:** Rate-Limit je Adresse (Vorgabe 10 je Sekunde, 30 auf einmal), höchstens 512 Sitzungen und 4 je Adresse, Namen auf 32 Byte gekürzt und von Steuerzeichen befreit, Listenanfragen mindestens 128 Byte (kleiner Verstärkungsfaktor bei gefälschtem Absender), ändern oder abmelden nur mit dem Schlüssel und von derselben Adresse. Adressen stehen im Protokoll mit unkenntlich gemachtem letzten Teil.
- **Logik und Programm:** Anmelden, Ablauf, Seiten, Vermittlung, Schutz und die Serverschleife (Optionen, `-health`, `-help`) stammen aus dem gemeinsamen Lobby-Kern in anvil (`re/lobby.h`, `re/lobby_server.h`, Handbuch 40, Karte 3814). Das Spiel liefert nur sein Protokoll als Adapter `LobbyProtocol` in `engine/net/lobby.h` und `lobby.cpp` (Kennung prüfen, Pakete lesen und schreiben, Namen säubern) und `lobby_server/main.cpp` (`re::lobby::serve`). Die Pakete sind seit dem Umbau unverändert.
- **Container:** `lobby_server/Dockerfile` (Alpine, statisch gelinkt, gestrippt, Laufstufe `FROM ${BASE}` auf dem gemeinsamen Base-Image der Lobby-Server, nur das Programm, Benutzer 65534). Einstellungen nur über Umgebungsvariablen `GRUNTZ_LOBBY_*` (Liste in `lobby_server/main.cpp` und `gruntz-lobby -help`). Image 219 kB, auf dem Game-Master-Server gemessen. Der Baukontext enthält zusätzlich `CMakeLists.txt`: daraus liest die Baustufe den anvil-Tag und klont anvil von GitHub.
- **Betrieb:** Auf dem Game-Master-Server gehört der Dienst `gruntz-lobby` in dessen gemeinsame compose-Datei (Image `gruntz-lobby`, UDP 26201, wie die anderen Dienste mit `read_only`, `cap_drop: ALL`, Speicher- und CPU-Grenze) und das Spiel in `games/re-gruntz/game.env` (`SERVICE=gruntz-lobby`, `IMAGE=gruntz-lobby`, `DOCKERFILE=lobby_server/Dockerfile`, `CONTEXT_PATHS="lobby_server engine/net CMakeLists.txt"`, `BASE_ARG=BASE`, `PORT=26201`). Die Firewall des Servers braucht UDP 26201. Ausprobieren allein: `docker compose -f lobby_server/compose.yaml up -d --build` aus der Wurzel des Repos.
- **HTTP port (optional):** `GRUNTZ_LOBBY_HTTP=8080` (or `-http [ip:]port`) opens a small TCP port for the internal network of the server, not to be published: `GET /health` (JSON with the version, `gzlb-1`, set in `lobby_server/main.cpp`), `GET /metrics` (Prometheus text, names `gm_lobby_*`), `GET /hosts` (the list without addresses). `LobbyProtocol::describe` (`engine/net/lobby.cpp`) decides which fields a host shows in `/hosts`: name, game type, players, maximum; never address, port or key (test `lobby_hosts_page_without_addresses`).
- **Prüfung:** `tests/test_lobby.cpp` prüft die ganze Logik ohne Socket (Anmelden, Auffrischen, Ablauf, Seiten, Vermittlung, Missbrauch, Kennung); gegen den laufenden Server `uv run --no-project python -I lobby_server/probe.py <host> [port]` (anmelden, Liste, vermitteln, abmelden). Der Probelauf gegen den Server fand einen Fehler, den die Tests nicht sahen: Die Kennung stand noch auf der des Vorbilds, Client und Server im Test sprachen sie gleich. Seitdem prüft ein Test die Bytes.

## Open games: the list in the game (GRU-7082)

- **Host:** as long as the lobby is open, the game is on the lobby server with name ("player, map"), players, maximum (players and open seats) and mode. A change goes out at once, the refresh follows the interval of the server. The game leaves the list when the match starts, when the host goes back or when the program ends. If that last packet gets lost, the server drops the entry after 30 s.
- **JOIN:** the list is below the address field and refreshes every 3 s, 8 rows, with more games the last one is MORE GAMES. Full games are grey. Games with another version of the game protocol are not shown.
- **Setting:** `lobby_server` in `options.ini` (launcher, page Online), default `games.devnetik.de:26201`, `none` asks no server. The switch `-lobby <host[:port]>|none` goes first. The server is asked only while the JOIN page or an own lobby is open.
- **Background mode** asks no server, unless `-lobby` names one on `127.0.0.1` (enforced in `OnlineLobby::set_server`).
- **No answer:** after 4 questions (about 4 s) the JOIN page and the lobby of the host say so, and the game asks on every 5 s. Joining by address does not need the server.
- **Player name:** `player_name` in `options.ini`, written when it is typed on the JOIN or HOST page or saved in the launcher. The switch `-name` goes first and is not written by itself.
- **Addresses of players** appear neither on screen nor in the log, also not when somebody types one.

**Behind a router the introduction of the server does not help.** `Join` and `Introduce` open a way for UDP: the server knows the UDP port of the host, and the host sends a UDP packet to the player. A router keeps UDP and TCP mappings apart, so the TCP connection to the host still finds a closed port. This follows from how routers work, it was not measured with two routers. So the game does not use `Join`, which would only hand the address of the player to the host. The host has to forward the TCP port; the lobby of the host says so, and so does the message when a game of the list does not answer.

**TCP port in the list:** the server lists the UDP port a host reports from, which is of no use for TCP. The packets stay as they are, so `game_version`, which the server passes on unread, carries the TCP port in the upper and `kProtocolVersion` in the lower 16 bits (`pack_game_version` in `engine/net/lobby_client.h`).

## Games in the home network (GRU-7095)

Two players behind the same router see each other on the lobby server with the public address, which many routers do not lead back inside (reasoned, not measured). So the game also looks in the local network itself, with or without a lobby server (`engine/net/lan.*`).

- **Port:** UDP 28801, next to the TCP port 28800 of a game. It is fixed, also when the host uses another TCP port. A second host on the same computer gets no port and is not found this way.
- **Question:** while the JOIN page is shown or a connection is being tried, the player sends the `List` packet of the lobby protocol once a second to 255.255.255.255 and to the /24 broadcast of each own address (a computer with several adapters sends the first over one of them only). A host that has answered once is also asked directly: a Wi-Fi does not repeat a lost broadcast, but it does repeat a lost packet to one computer.
- **Answer:** while the lobby is open, the host answers with a `Listing` of one entry, the same data as on the lobby server. Two fields mean something else here: `id` is the number of the game on the lobby server (0: not listed), `ip` a random number of the host, so a host heard over two ways is listed once. The address to connect to is the sender of the answer. No packet of the lobby server changed.
- **One list:** games of the home network come first and are marked LAN. A game of the server with the same number, player and version is left out.
- **Forgetting:** a host that closes its game tells the players who asked (a `Listing` without an entry; older versions ignore it). Without that word a game is forgotten after 12 s of silence, and not at all while the lobby server still lists it. Otherwise the entry would change to the public address, which does not work inside the home network.
- **Untrusted:** questions shorter than 128 bytes get nothing, so the answer is smaller than the question. Answers need the number of the question, and at most 32 games are kept.
- **Firewall:** the host takes packets from others, as it does for TCP. The player only gets answers to its own broadcast, which the Windows firewall lets through by default (not tried on two computers).
- **Background mode** searches only once a test sets a port, then only on 127.0.0.1.


| File | |
|---|---|
| `engine/core/lobby_setting.*` | checks the setting, for engine and launcher |
| `engine/net/udp.*`, `host_lookup.*` | socket connected to the server and open socket for the home network; name lookup in a thread, as it may take seconds |
| `engine/net/lan.*` | host and search in the home network |
| `engine/net/lobby_client.*` | list, report, refresh, withdraw, silent server |
| `engine/flow/online_lobby.*` | from the setting to the list, asks only when needed |
| `engine/flow/session_online.cpp`, `engine/frontend/join_page.cpp` | own game, texts, JOIN page |

Tests: `tests/test_lan.cpp` (found, silent, closed, forgotten, broken and foreign packets), and `tests/test_online_lobby.cpp`, the client against the real server logic in memory, and two sessions with a server on 127.0.0.1 (listed, joined from the list, gone, server silent, port closed). By hand with programs: `gruntz-lobby -bind 127.0.0.1 -port 26299`, then `gruntz -background -host -lobby 127.0.0.1:26299` and `gruntz -background -menu join -lobby 127.0.0.1:26299 -script "t=3000:button GAME1"`.

## Latency for the performance display (GRU-7137)

Every 500 ms the host pings each player and each player pings the host; the other side answers when it next polls, so the figure includes up to one frame on each side. Pings do not reset the silence timeout of a player. The display (anvil `re/perf.h`) shows it per player, with the messages per second (`engine/flow/session_net.cpp`, `report_network`).

## Anonymous match report (GRU-7184)

We do this only to find problems: connections that break off, high ping, a version or a system that fails. **Off unless the player ticks "Send an anonymous match report"** on the Online page of the launcher (`match_report = 1` in `options.ini`, switch `-matchreport`). Only the host of a network game sends it, once, over UDP to the lobby server. Games alone, against the computer only, hidden runs (except to a server on the same computer) and `lobby = none` send nothing. The record also goes to the log of the game.

```
game: gruntz
game version: 0.3.0
mode: battlez
players: 2
duration: 7 min
average ping: 45 ms
worst ping (95 %): 90 ms
lost packets: 0 %
ended: finished
system: Windows
report format: 1
```

- `ended`: `connection lost` if a connection broke or the match failed (timeout, out of sync, another version or map) after the start, else `finished` if the result stood, else `host left`. A player who just leaves does not count.
- `lost packets` is always 0: the game runs over TCP and cannot see them.
- Ping is what the performance display measures, so it includes up to a frame on each side.
- No names, no addresses, no identifier. The lobby server sees the sender's address as with every packet, does not store it and only counts. What the record holds and what the server does with it: <https://games.devnetik.de/match-report> and [anvil docs/match-report.md](https://github.com/maluramichael/anvil/blob/master/docs/match-report.md).

Code: `engine/flow/match_reporter.*` (what is sent), `Session::end_report` (when), `tests/test_net_session.cpp` `flow_net_match_report`.

## Offen

- Test mit zwei Rechnern, Test unter Windows XP.
- Die eigene Adresse zeigt die Lobby nicht an.
- Kein Spielname, keine Suche im LAN.
- Die letzte Adresse merkt sich niemand: die Liste der offenen Spiele ersetzt das Tippen. Den Port merkt sich nur der Launcher.
- Hello trägt keine Programmfassung, nur die Protokollversion (`kProtocolVersion`). Sie wird bei Regeländerungen von Hand hochgezählt (6 seit GRU-7631, die Liste steht in `engine/net/protocol.h`); vergisst das jemand, fällt es erst als "Out of sync" auf.
