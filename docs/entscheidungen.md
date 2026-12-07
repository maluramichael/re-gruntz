# Entscheidungen ohne Rückfrage

Entscheidungen, die beim Bauen selbst getroffen wurden, mit Begründung. Neueste oben. Wer eine anders haben will, ändert sie; sie sind alle umkehrbar.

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
| Die Funktion "Sidebar: coins, secret letters and time" bleibt offen | Sie ist weder in der Spielhilfe noch in den Aufnahmen des Originals zu finden, sie bleibt offen statt erfunden zu werden |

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
| In "Toolz", "Toyz", "Powerupz" zählt nur, was vom Boden aufgehoben wird, nichts aus der Grunt-Maschine | Die Hilfe spricht von "found". Vermutet |
| Bootybildschirm: acht Zahlen in zwei Spalten, WARP-Zeile des Gebiets darunter, "PERFECT!" oben links | Die Lage im Original ist nicht gesehen |
| WARP-Buchstaben eines Gebiets sind die Vereinigung der vier Level, gespeichert wird nur bei einem Sieg; statt der Cheatcodes des Originals steht eine Meldung | Die Engine hat keine Cheats |
| Destruct wirkt beim ersten Klick, ohne Rückfrage | Die Hilfe sagt "If you left-click the Destruct Button ... all of your Gruntz will self destruct"; ob das Original warnt (`DestructButtonWarningDelay`, sieben Knopfbilder), ist nicht geprüft |
| "Easy Mode" fehlt weiterhin | Die Hilfe nennt nur den Schalter, keine Wirkung; `EasyDifficulty` in ATTRIBUTEZ gehört zu den Computerspielern in Battlez |
| Über einer ausspionierten Spielzeugkiste steht das kleine Symbol ihres Spielzeugs, bis die Kiste weg ist | Die Hilfe sagt, der Spion sehe den Inhalt, nicht wie. Vermutet |
| Die Übersichtskarte zeigt vorerst die mittlere Kachelfarbe statt der Originalfarben | Projektinhaber hat "beim Start berechnen" gewählt. v0.2.0 hat dafür die Farbfunktionen der Spieler-Exe in einem kleinen x86-Interpreter ablaufen lassen. Das ist Ausführen von Exe-Code und widerspricht `CLAUDE.md`; reines Auslesen der Werte reicht nicht (Karte 3493). Bis zu einer Entscheidung ist der Interpreter entfernt, ein `git revert` holt ihn zurück. Der Branch `keep/minimap-farben` bleibt lokal |
| Solange ein Grunt gebacken ist, schickt ein Linksklick niemanden auf den eigenen Erschaffungspunkt | Der Doppelklick setzt den Grunt dort ab; sonst zerquetscht er den, der gerade dorthin geschickt wurde. Der Rechtsklick läuft weiterhin hin |
| Linksklick mit der Hand lässt die gewählten Gruntz laufen | Die Spielhilfe nennt fürs Laufen nur die rechte Taste, der Klick mit der Hand tut im Original sonst nichts Erkennbares. Vermutet |
| Im Zeitraffer (`-speed` über 1) ist das Spiel stumm | Ton läuft nicht schneller mit; stumm ist einfacher und sicherer als nachträglich auszurichten |
| Der Warpstein-Träger nimmt kein Werkzeug auf | Sonst wäre der Stein weg und das Level unlösbar. Die Hilfe sagt, er könne ihn nur tragen. Vermutet |
| Release v0.2.0 erst nach der Maus-Karte | Davor zündete ein Linksklick auf Boden die Bombe des eigenen Grunts |

## Offen, braucht eine Entscheidung

Originalfarben der Übersichtskarte, drei Wege (bitte mit Namen antworten):

- **Interpreter** (Empfehlung): den Interpreter zurückholen und in `CLAUDE.md` ausdrücklich erlauben, dass die Engine die Farben mit Funktionen aus der Exe des Spielers nachrechnet. Nichts vom Original kommt ins Repo.
- **Positionstabelle**: im Repo steht, an welchen Stellen der Exe 1.01 die Konstanten liegen und welche Farbe in welchen Kachelbereich gehört. Nichts wird ausgeführt, keine Farbwerte im Repo, aber eine verdichtete Beschreibung der acht Originalfunktionen. Passt nur zu diesem Build.
- **Mittelfarbe**: bei der mittleren Kachelfarbe bleiben (heutiger Stand).
