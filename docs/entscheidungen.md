# Entscheidungen ohne Rückfrage

Entscheidungen, die beim Bauen selbst getroffen wurden, mit Begründung. Neueste oben. Wer eine anders haben will, ändert sie; sie sind alle umkehrbar.

## macOS-Build (15.12.2026, Karte 3327)

Entschieden beim Bauen, ohne Rückfrage.

| Entscheidung | Begründung |
|---|---|
| Fenster als Adapter `window_sdl.cpp` auf `re::sdl::Window` (anvil), Mausrad, Zeichentasten und Tempotasten über `SDL_AddEventWatch` | anvil liefert Bild, Vollbild und Maus, aber kein Rad und keine getippten Zeichen; ein eigener Beobachter braucht keinen neuen anvil-Tag. Der Ausbau von anvil (Rad, Zeichen) ist ein Vorschlag für den Playbook-Eingang |
| Das Bild geht in Fenstergröße an anvil, `present` streckt selbst auf das Zielrechteck von `fit_view` | Das Spiel passt das Bild selbst ein (die Ansicht wächst mit dem Fenster), anvil würde sonst ein zweites Mal einpassen |
| Musik über den DLS-Synthesizer von Apple (AudioToolbox) mit demselben Sequenzer, Taktgeber als `std::thread` | macOS hat kein `midiOut`; der DLS-Synthesizer mit der Klangbank des Systems braucht keine eigene Datei. Es klingt anders als der Microsoft-Synthesizer unter Windows (nicht verglichen) |
| Ohne Setup, Launcher und die Win32-Testfälle | Beide Programme sind Win32; ein App-Bundle mit Icon ist eine eigene Karte |
| Cmd zählt nicht als Strg im Spiel | Das Original kennt kein Cmd; Strg und Option bleiben, was sie sind (Option+Enter, Alt+Enter und Cmd+Enter schalten das Vollbild) |

## Funktionsliste und Laufvergleich (11.12.2026)

Entschieden vom Projektinhaber am 11.12.2026.

| Entscheidung | Begründung |
|---|---|
| Die Funktion "Sidebar: coins, secret letters and time" ist aus der Liste gestrichen (158 statt 159 Funktionen) | Im Original nicht belegt: weder in der Spielhilfe noch in den Aufnahmen des Originals zu finden |
| Für die Level 07, 14, 23, 24, 25 und 28 wählt der Vergleich des ersten Laufbefehls neue Ziele und nimmt das Original neu auf (`docs/original-vergleich.md`) | Bei den alten Zielen kam in keinem der beiden Spiele ein Grunt heil an, sie sagten nichts über die Engine |

## Originalfarben der Übersichtskarte (07.12.2026, Karte 3493)

Entschieden vom Projektinhaber am 07.12.2026. Ins öffentliche Repo darf je Gebiet, an welchen Byte-Positionen der `Gruntz.exe` 1.01 die Farbkonstanten liegen und welche Farbe in welchen Kachelbereich gehört. Die Engine liest nur dort. Nicht erlaubt bleibt, Code der Exe auszuführen oder zu deuten, ebenso Farbwerte oder Bytes der Exe im Repo.

| Entscheidung | Begründung |
|---|---|
| Positionstabelle `engine/assets/exe_minimap_table.inc`: je Farbe eine Dateistelle für Rot, Grün und Blau, dazu Kachelbereiche mit der Nummer der Farbe. Eine Formel für alle (`R<<16 \| G<<8 \| B`) | Die Tabelle bleibt reine Daten, die Engine braucht keine Rechenschritte je Eintrag |
| Wo der Compiler für einen Anteil keine Konstante lädt, zeigt die Tabelle auf ein Byte derselben Funktion, das in diesem Build den passenden Wert hat (vom Generator geprüft, vom Prüfwert gedeckt) | So sehen alle Einträge gleich aus, kein Farbwert steht in der Tabelle und der Leser braucht keinen Sonderfall |
| Ein Prüfwert (FNV-1a, 64 Bit) über die Bytes der acht Funktionen; weicht er ab, liefert der Leser nichts und die Karte nimmt die mittlere Kachelfarbe | Die Stellen passen nur zu diesem Build. 1.00 von der CD fällt so sicher zurück, statt falsche Bytes als Farben zu zeigen |
| Der Generator bleibt außerhalb des Repos (`.local/minimap-gen/gen.py`) | Er liest Disassembly der Exe; ins Repo gehört nur sein Ergebnis |

Die acht Funktionen in eigenen Worten (Befund an 1.01): Ein Verteiler (`FUN_004a3c80`) bekommt die Gebietsnummer, leert im Kartenobjekt eine Tabelle aus 500 16-Bit-Werten (ein Wert je Kachelnummer) und ruft die Funktion des Gebiets: `0x4a3db0`, `0x4a4880`, `0x4a5300`, `0x4a5d80`, `0x4a67c0`, `0x4a7250`, `0x4a7d40`, `0x4a88f0`. Jede läuft ohne Verzweigung durch. Sie baut ihre Farben aus Byte-Konstanten zusammen, bringt dabei jeden Anteil in das Pixelformat der Grafikkarte (um den Verlust nach rechts, um die Lage des Kanals nach links, Blau nur nach rechts, dann ODER) und trägt sie ein: einzeln, paarweise, als wiederholtes Füllen oder über eine kleine Hilfsfunktion, die einen Bereich von der ersten bis einschließlich der letzten Kachel füllt. Teilwerte rechnet der Compiler einmal und verwendet sie über Register und Stapelplätze in mehreren Farben, deshalb reicht eine Suche nach Bytemustern nicht.

So ist die Tabelle entstanden: `gen.py` disassembliert die acht Funktionen mit `dumpbin`, verfolgt für jeden eingetragenen Wert, aus welcher Konstante jeder Anteil stammt, und bricht bei allem ab, was nicht Laden, die Pixelformat-Folge desselben Kanals, ODER oder Umkopieren ist. Überschreibt ein späterer Eintrag einen früheren, steht nur der letzte in der Tabelle. Zur Gegenprobe liest es allein mit der fertigen Tabelle die Bytes der Exe und vergleicht mit der lokalen Referenz `.local/minimap-ref.txt`: 4000 von 4000 Werten gleich, 165 Farben in 381 Bereichen. Die Referenz stammt aus dem früheren Interpreter (v0.2.0), nicht aus Bildern des laufenden Originals.

## Vorlauf vom Ladebildschirm (07.12.2026, Karte 3536)

| Entscheidung | Begründung |
|---|---|
| Selbstlaufende Brücken und Fallen beginnen jedes Level mit fest 3000 ms Vorlauf (`Game::kLoadingLeadMs`), auch nach Neustart und Laden | Im Original ist der Vorlauf die Zeit, die der Ladebildschirm auf den Klick wartet, also je nach Spieler und Ladedauer anders. Fest bleibt der Ablauf in Spielständen, Netzspiel und Tests derselbe. 3000 ms ist kein Wert des Spiels, sondern gerundet die Mitte der zwei Messungen am Original (2375 ms in 07, 3517 ms in 21). Folge: In der Aufnahme von 07 sind die Brücken der Engine rund 0,6 s weiter, der Grunt ertrinkt einen Schritt früher. 2380 ms träfe diese Aufnahme; die Zahl der gleichen Level ist mit 2380, 3000 und 3520 dieselbe (30) |
| Nicht an die Wartezeit im eigenen Ladebildschirm gekoppelt | Das wäre dem Original näher, die Wartezeit müsste dann mit in den Spielstand und im Netzspiel vom Host kommen. Auf Wunsch nachrüstbar |
| In Battlez kein Vorlauf | Dort nicht geprüft; die Exe überspringt im Mehrspielermodus anscheinend das Warten (vermutet) |
| Spielstände aus Versionen davor laufen anders | Sie spielen die Befehle gegen die neuen Takte nach |

## Schrittzeit beim Laufen (07.12.2026, Karte 3537)

| Entscheidung | Begründung |
|---|---|
| Die Rechenregel der Exe läuft im 10-ms-Takt der Engine: 600 ms je Schritt nach rechts oder unten, 580 ms nur nach links oder oben (andere `TimePerTile` entsprechend) | Das Original verwirft den Überhang je Schritt, seine Schrittzeit hängt deshalb an der Bildrate (590,6 und 571,9 ms plus Rest bis zum nächsten Bild). Ein krummer Wert nach der Messung hätte nur die Bildrate des Versuchsaufbaus nachgebildet |
| Spielstände aus Versionen davor werden nicht umgerechnet | Ein Spielstand ist die Folge der Befehle, das Nachspielen läuft mit der neuen Schrittzeit und kann anders ausgehen. Im Netzspiel braucht es dieselbe Fassung auf beiden Seiten |

## Leiste, Side Tabz, Grunt-Kamera (07.12.2026, Karte 3512)

| Entscheidung | Begründung |
|---|---|
| Linksklick auf eine Statz-Zeile oder einen Side Tab wählt den Grunt auch aus, nicht nur zentrieren | Die Hilfe nennt nur das Zentrieren; `Gruntz.exe` wählt dabei aus (statisch gelesen), und die Grunt-Kamera hängt an der Auswahl |
| Scrollen (Pfeiltasten, Bildrand) beendet die Grunt-Kamera | Am Original nicht belegt. Sonst würde die Kamera jedes Scrollen sofort zurücksetzen |
| Mit AltGr (Strg+Alt) gibt es keine Tasten und kein Strg, nur die Zeichen `[ ] - +` (Karte 3515) | Sonst wiese AltGr+8 auf deutscher Tastatur Gruppe 8 zu. Strg+Alt zusammen ist nirgends belegt |
| In der Pause zentriert der Klick nur | Ein Auswahlbefehl in stehender Zeit ist am Original nicht geprüft |
| Die Seite der Leiste wird nur bis zum Programmende gemerkt | Das Original merkt sie in der Registry; eine neue Einstellung in `options.ini` bräuchte auch ein Feld im Launcher |
| Das eingeklappte Bild lässt sich nicht verschieben | Nicht verlangt; das Original kann es |

## Mehrspieler über das Netz (07.12.2026, Karte 3440)

| Entscheidung | Begründung |
|---|---|
| Kein Netzspiel mit dem Original: eigenes Lockstep über TCP statt DirectPlay | DirectPlay ist abgekündigt, sein Protokoll und das Spielprotokoll darüber sind nicht beschrieben; Kompatibilität ist nicht Ziel. Übertragen werden nur Befehle, das Spiel ist deterministisch |
| Stern um den Host: er ordnet die Befehle in Züge, alle rechnen dieselben Züge | Einfacher als jeder mit jedem, nur der Host braucht einen offenen Port. Preis: geht der Host, endet die Partie für alle |
| Zug 100 ms, der Host höchstens 2 s voraus, Port 28800 | Im LAN kaum zu spüren, hält Pakete klein; die Werte sind nicht auf einer echten Leitung erprobt |
| Nach jedem Zug Prüfsumme an den Host, bei Abweichung Ende der Partie ohne Reparatur | Ein auseinandergelaufenes Spiel weiterzuspielen hilft niemandem |
| Die Karte muss im eigenen Archiv liegen und byteidentisch sein, eigene Karten stehen nicht zur Wahl | Vom Gegenüber wird nichts auf die Platte geschrieben |
| Eine Partie mit mehreren Menschen endet, wenn kein Mensch oder höchstens ein Team übrig ist; wer ausscheidet, schaut zu | Das Original ist dazu nicht beobachtet. Vermutet |
| Wer geht oder die Verbindung verliert, dessen Team gibt auf: seine Gruntz sprengen sich | Wie beim eroberten Fort; herrenlose Gruntz blieben sonst stehen |
| Keine Pause, kein Speichern, kein Neustart, kein Destruct, keine Hilfebücher im Netzspiel; die Knöpfe bleiben gezeichnet | Alles davon hielte die anderen an oder ließe die Stände auseinanderlaufen. Eine gemeinsame Pause wäre ein eigener Befehl |
| HOST und JOIN als eigene Menüseiten mit Textfeldern; Klick auf einen Platz schaltet ihn weiter bzw. wirft den Spieler raus; kein Spielname | Das Original nutzt Windows-Dialoge. Ohne Spielsuche braucht es keinen Spielnamen |
| Im Hintergrundmodus lauscht der Host nur auf 127.0.0.1 | Sonst fragt die Windows-Firewall mit einem Dialog nach |

## Nacht vom 06. auf den 07.12.2026

| Entscheidung | Begründung |
|---|---|
| "Secretz" gelten als gefunden, wenn ein eigener Grunt den geheimen Schalter drückt bzw. den unsichtbaren Auslöser des geheimen Teleporters betritt | Die Hilfe nennt beide als die Secretz, nicht den Zeitpunkt. Vermutet |
| In "Toolz", "Toyz", "Powerupz" zählt nur, was vom Boden aufgehoben wird, nichts aus der Grunt-Maschine | Proven since 2026-12-30: Gruntz.exe 1.01, 0x00465d50 (`module-frontend.md`, "Booty screen") |
| Booty screen: since 2026-12-30 the layout of the original, before that an own one with two columns | The places were read in the program (`module-frontend.md`, "Booty screen") |
| WARP-Buchstaben eines Gebiets sind die Vereinigung der vier Level, gespeichert wird nur bei einem Sieg; statt der Cheatcodes des Originals steht eine Meldung | Die Engine hat keine Cheats |
| Destruct wirkt beim ersten Klick, ohne Rückfrage | Die Hilfe sagt "If you left-click the Destruct Button ... all of your Gruntz will self destruct"; ob das Original warnt (`DestructButtonWarningDelay`, sieben Knopfbilder), ist nicht geprüft |
| Easy Mode nachgebaut, ab Werk aus (#3553) | Wirkung an der Exe belegt, nur Questz (Liste in `module-game.md`). Schalter im internen Menü und im Launcher (`easy_mode` in `options.ini`), gilt ab dem nächsten Levelstart, steht im Spielstand. Der Autopilot spielt ohne |
| Über einer ausspionierten Spielzeugkiste steht das kleine Symbol ihres Spielzeugs, bis die Kiste weg ist | Die Hilfe sagt, der Spion sehe den Inhalt, nicht wie. Vermutet |
| Die Übersichtskarte nahm bis zur Entscheidung vom 07.12.2026 (oben) die mittlere Kachelfarbe; heute ist sie nur noch der Rückfall | Gewählt war zuerst "beim Start berechnen". v0.2.0 hat dafür die Farbfunktionen der Spieler-Exe in einem kleinen x86-Interpreter ablaufen lassen. Das ist Ausführen von Exe-Code und widerspricht `AGENTS.md`, deshalb ist der Interpreter entfernt |
| Solange ein Grunt gebacken ist, schickt ein Linksklick niemanden auf den eigenen Erschaffungspunkt | Der Doppelklick setzt den Grunt dort ab; sonst zerquetscht er den, der gerade dorthin geschickt wurde. Der Rechtsklick läuft weiterhin hin |
| Linksklick mit der Hand lässt die gewählten Gruntz laufen | Die Spielhilfe nennt fürs Laufen nur die rechte Taste, der Klick mit der Hand tut im Original sonst nichts Erkennbares. Vermutet |
| Im Zeitraffer (`-speed` über 1) ist das Spiel stumm | Ton läuft nicht schneller mit; stumm ist einfacher und sicherer als nachträglich auszurichten |
| Der Warpstein-Träger nimmt kein Werkzeug auf | Sonst wäre der Stein weg und das Level unlösbar. Die Hilfe sagt, er könne ihn nur tragen. Vermutet |
| Release v0.2.0 erst nach der Maus-Karte | Davor zündete ein Linksklick auf Boden die Bombe des eigenen Grunts |
