# Gruntz: Steuerung laut Handbuch und Originaltexten

Stand: 08.12.2026. Recherche rein lesend, nichts heruntergeladen oder ausgeführt.

## Kurzfassung

- Das **gedruckte Handbuch** ist ein dünnes Heft (französische Microïds-Ausgabe, Scan auf archive.org). Es enthält **keine** Steuerungsbeschreibung, sondern verweist auf das Hilfe-Handbuch im Spiel (`GRUNTZ.HLP`, Startmenü "Manuel de GRUNTZ"). Steuerung, Werkzeuge und Spielzeuge stehen also nur in dieser WinHelp-Datei.
- `GRUNTZ.HLP` liegt auf der CD (ISO bei archive.org), war aber im Rahmen dieser Recherche **nicht lesbar** (siehe "Was nicht gelang"). Ein englischer Klartext des Handbuchs liegt laut Verzeichnis bei museo8bits, der Server war von hier aus nicht erreichbar.
- Belegt ist die Steuerung stattdessen durch die **Hilfeboxen aus dem Spiel selbst** (Texte der Original-Textdaten, IDs 33032 bis 33357, als Transkription auf gooroosgruntz.info) und durch Fanseiten. Das sind keine Handbuchseiten, aber Originalstrings von Monolith. Handbuch-Seitenzahlen gibt es deshalb nicht.
- **Antwort auf die Schaufel-Frage:** Mit Schaufel füllt ein **Linksklick auf das Loch** es zu (kein T nötig). Ein **Rechtsklick auf das Loch** lässt den Grunt hineinlaufen und sterben. Das Original warnt ausdrücklich davor. Der Nachbau-Teil "Rechtsklick läuft ins Loch" ist also originalgetreu, "Linksklick läuft ins Loch, erst T schaufelt" **nicht**.

## Quellen

| Kürzel | Quelle | Art |
|---|---|---|
| Q1 | https://archive.org/details/Gruntz (`gruntz_manual.pdf`, `gruntz_manual_djvu.txt`) | Gedrucktes Handbuch, französisch (Microïds 1999) |
| Q2 | https://archive.org/details/gruntz-pc (ISO, Dateilisting unter https://ia800608.us.archive.org/view_archive.php?archive=/28/items/gruntz-pc/Gruntz.iso) | CD-Inhalt: `GAME/GRUNTZ.HLP`, `GAME/GRUNTZ.CNT` |
| Q3 | https://gooroosgruntz.info/editor/HelpBoxez.html | Transkription der Hilfebox-Texte aus dem Spiel (IDs 33032 bis 33357), inoffiziell, Autor nicht genannt |
| Q4 | https://gooroosgruntz.info/editor/FunctionKeyz.html | Fanseite des Level-Editor-Handbuchs: Funktionstasten und Buchstaben-Hotkeys |
| Q5 | https://gooroosgruntz.info/editor/Index.html und `AppendixB/Toolz/*.html`, `AppendixB/Toyz/Toyz.html` | Fan-Handbuch für Level-Designer (Werkzeuge, Spielzeuge, Kampfwerte) |
| Q6 | https://gooroosgruntz.info/tipz.html | Fan-Tipps (Pattycakez, bearbeitet von GooRoo) |
| Q7 | https://en.wikipedia.org/wiki/Gruntz | Sekundärquelle |
| Q8 | https://grokipedia.com/page/Gruntz | Sekundärquelle, verweist auf `https://www.museo8bits.com/biblioteca/pc/manuales/gruntz/gruntz_manual_en.txt` (nicht erreichbar) |

Nicht gefunden: replacementdocs (kein Eintrag), GOG-Handbuch. Abandonia und speedrun.com (Handbuch von ORANGUTAN, Ressourcen-Seite https://www.speedrun.com/gruntz/resources) lieferten HTTP-Fehler bzw. 403 und blieben ungelesen. Die Wayback Machine war im Abruf-Werkzeug gesperrt.

## Was das gedruckte Handbuch enthält (Q1)

Der Text (französisch, Microïds) behandelt nur Installation, Menünavigation (Pfeiltasten, Eingabe, Esc), die Menüpunkte (Joueur Solo mit Quête- und Bazton-Modus, Multijoueur, Options, Aide, Quitter), eine Kurzbeschreibung der beiden Modi und die Gesundheitswarnung. Zum Spielen verweist er auf das Handbuch im Spiel:

- Menünavigation: "utilisez les flèches HAUT et BAS de votre clavier", "pressez la touche ENTREE pour valider votre choix", "pressez la touche ECHAP" zum Verlassen.
- Quête-Modus: Der Spieler muss "différents Outils et Jouets" einsetzen, die die Gruntz unterwegs aufsammeln. Wie, steht nicht im Heft.
- Das vollständige Handbuch liegt im Startmenü unter Programme, Microids, GRUNTZ, "Manuel de GRUNTZ" (das ist die Hilfedatei).

## Inhaltsverzeichnis der Hilfedatei (Q2, `GRUNTZ.CNT`)

Die Gliederung bestätigt, dass die Steuerung dort steht: Getting started (Story, Systemvoraussetzungen, Installation, Spielstart, Menünavigation), **Using the Mouse**, The Interface, **Hot Keys**, Tools, Toys, Power-ups, Cursors, Colored Bricks, Other Items, Spells, Enemy Gruntz, Hazards, Pyramids, Bridges, Arrows, Switches, Pressure Plates (nur Questz), Teleporters, Secrets, Abschluss eines Questz-Levels bzw. einer Welt, Abschluss eines Battlez-Spiels, Troubleshooting, Technical Support. Der Inhalt der Themen war nicht lesbar. Aus dem Abruf der Hilfedatei erkennbar waren nur Überschriften wie "Using the Mouse" und "Hot Keys", die Texte dazu (Scrollen, Linksklick, Doppelklick) nicht zuverlässig.

## 1. Werkzeuge benutzen, Schaufel und Loch

Belege (alle Q3, Originalstrings der Hilfeboxen):

- ID 33037: "Your mouse cursor will change when you can use a tool." und "To use the gauntletz, just move the mouse over something that looks breakable and left-click on it." Ein Werkzeug wird also **direkt per Linksklick auf das passende Ziel** benutzt, der Cursor zeigt an, wann das geht.
- ID 33061: "You can fill holez by using the shovel and left-clicking on them." und "Remember, never right-click on holez or your Grunt will walk into them and die!"
- ID 33063: "If you have shovelz, you can left-click to fill in holez, or to dig out moundz."
- ID 33091: Das Loch unter einem Erdhügel muss zugeschüttet werden, bevor man den Gegenstand aufhebt.
- Gegenprobe Q7 (Wikipedia): Befehle laufen über Auswählen, dann Rechtsklick (bewegen oder angreifen) oder Linksklick (Sonderaktionen wie Bomben legen oder Löcher graben).

Folgerung für Frage 1:

| Aktion | Original |
|---|---|
| Linksklick auf Loch, Grunt hat Schaufel | Grunt füllt das Loch (wird zum Erdhügel). Kein T nötig. |
| Rechtsklick auf Loch | Grunt läuft hinein und stirbt (Warnung in ID 33061). |
| Linksklick auf Erdhügel mit Schaufel | Hügel wird aufgegraben (ID 33063). |
| Gauntletz, Linksklick auf brechbaren Fels oder Ziegel | Wird zerschlagen (ID 33037). |
| Rechtsklick auf Gegner | Angriff (ID 33058: "You can attack an enemy Grunt by right-clicking on him."). |

Zur Rolle der Taste T (Q3, ID 33266): "pressing the 't' key is a shortcut for right-clicking on a Grunt and selecting his tool" (Y entsprechend für das Spielzeug). T ist also eine **Abkürzung für das Aktionsmenü** (Rechtsklick auf den eigenen Grunt, dort das Werkzeug-Symbol wählen), kein notwendiger Schritt für Schaufel und Gauntletz.

Einschränkung, nicht belegt: Ob eine Taktik "T drücken, dann Linksklick" bei der Schaufel etwas anderes macht als der direkte Linksklick, steht in den gefundenen Texten nicht. Für Werkzeuge mit explizitem Zielort (Bomben, Steinwurf, Zeitbomben, Schweißgerät) beschreiben die Hilfeboxen den Weg über das Aktionsmenü: Rechtsklick auf den Grunt, Symbol wählen, dann Linksklick auf das Ziel (IDs 33254, 33265, 33308, 33317, 33330). Welche Werkzeuge im Original genau "direkt per Linksklick" und welche "erst Aktionsmenü" laufen, ist nur für Gauntletz, Schaufel und Spionageausrüstung (ID 33243: "move the mouse over something that you want to spy and left-click on it") eindeutig belegt.

## 2. Maus und Tastatur

### Maus (Q3)

| Aktion | Beleg |
|---|---|
| Grunt auswählen | Linksklick auf ihn (ID 33032: "Select a Grunt by left-clicking on him, and then move him by right-clicking where you want to go.") |
| Bewegen | Rechtsklick auf das Ziel (ID 33032) |
| Angreifen | Rechtsklick auf den Gegner (ID 33058, Gauntletz vorher ausrüsten, danach kämpft der Grunt selbständig weiter) |
| Mehrfachauswahl | Linke Maustaste gedrückt halten und ein Rechteck aufziehen (ID 33249: "select multiple Gruntz by clicking the left mouse button somewhere, holding the button down, and drawing a rectangle") |
| Ctrl+Linksklick für Einzelauswahl | Nur in Q8 behauptet, **nicht belegt** (Sekundärquelle ohne Beleg) |
| Aktionsmenü | Rechtsklick auf den eigenen Grunt zeigt "his action optionz" mit Werkzeug- und Spielzeug-Symbol (ID 33047). Ein Linksklick außerhalb schließt das Menü. |
| Spielzeug benutzen | Rechtsklick auf Grunt, Linksklick auf das Spielzeug-Symbol, dann Linksklick auf Boden oder Gegner (IDs 33071, 33281, 33291) |
| Seitenreiter | Doppelklick auf einen eigenen Grunt legt einen kleinen Reiter an der Statusleiste an (ID 33329: "If you double-click on one of your Gruntz, a small side tab will appear"). Linksklick auf den Reiter springt zum Grunt, Rechtsklick entfernt ihn. |
| Scrollen | Mauszeiger an den Bildschirmrand oder Pfeiltasten (ID 33060: "move your cursor all the way to one of the four edges of your monitor or use the arrow keys") |
| Meldungen weg | Mausklick oder beliebige Taste (ID 33064) |
| Ausrüsten | Gegenstand im Ressourcen-Reiter anklicken und auf einen Grunt ziehen (ID 33274) |

Gruppen mit Tasten (Strg+Ziffer o. ä.): in keiner gefundenen Quelle erwähnt, **nicht belegt**.

### Tastatur

| Taste | Funktion | Quelle |
|---|---|---|
| T | Abkürzung für Rechtsklick auf den Grunt und Werkzeug wählen | Q3 ID 33266 |
| Y | Abkürzung für Rechtsklick auf den Grunt und Spielzeug wählen | Q3 ID 33266 |
| H | Ansicht springt zur Heimatburg (ExitTrigger) | Q4 |
| A, D, G, S | Rechte Spalte wechselt: A Ovenz-Panel, D Statz-Panel, G Spielmenü, S Ressourcen-Panel (Zuordnung der Namen nach Q4, Wortlaut dort unvollständig) | Q4 |
| F | Nur Battlez, Wirkung dem Autor von Q4 unbekannt | Q4 |
| F1 | Zeigt die Hotkey-Liste (Hilfe) | Q4 |
| F2, F3 | Speichern, Laden (10 Slots) | Q4 |
| F5 | Quick save in den zuletzt genutzten Slot (beim ersten Mal Slotauswahl) | Q4 |
| F8 | Letzten Spielstand wiederherstellen (Quick load) | Q4 |
| F12 | Screenshot als BMP im Spielordner | Q4 |
| F4, F6, F7, F9, F10, F11 | ohne Wirkung | Q4 |
| Eingabe | Fenster für Cheatcodes | Q4 |
| Esc | In den Menüs: Option oder Menü verlassen (Q1). Quit im Spiel: nur auf der F1-Seite des Nachbaus genannt, in den Quellen nicht belegt | Q1 |

Die Tastenliste in Q4 deckt sich mit der F1-Hilfeseite, die der Nachbau zeigt (T, Y, H, A/S/D/F/G, F2/F3, F5/F8, F12). Auf Seitenebene weicht Q4 nur darin ab, dass Q4 die Buchstaben A/D/G/S als Panel-Wechsel beschreibt.

### Kamera (Q3)

Scrollen über Bildschirmrand oder Pfeiltasten (ID 33060), H für Heimatburg (Q4), Linksklick auf den Seitenreiter springt zum Grunt (ID 33329).

## 3. Werkzeuge und Spielzeuge (Zusammenfassung aus Q3, Q5, Q6)

Ein Grunt trägt ein Werkzeug und ein Spielzeug gleichzeitig (Q3 ID 33285). Ein neues Werkzeug ersetzt das alte unwiderruflich (Q6: "giving one to a grunt that already has a tool discardz the previous tool"). Kampfwerte (Treffer von 20) stammen aus Q5.

### Werkzeuge

| Werkzeug | Wirkung und Ziel | Bedienung laut Quelle |
|---|---|---|
| Bare-handed (nichts) | Faustkampf, 1/20 Schaden | Rechtsklick auf Gegner |
| Gauntletz | Zerschlägt Felsen, Riesenfelsen und braune Ziegel. Goldene Ziegel widerstehen, rote Ziegel zerstören die Gauntletz, schwarze sind tödlich. 5/20 Schaden | Linksklick auf brechbares Ziel (Q3 33037) |
| Shovel (Schaufel) | Füllt Löcher (werden zu Erdhügeln), gräbt Erdhügel auf, gräbt Zeitbombe neben Riesenfels aus. 6/20 Schaden | Linksklick (Q3 33061, 33063). Rechtsklick auf Loch: Grunt fällt hinein |
| Club | Stärker als Schaufel und Gauntletz | Rechtsklick auf Gegner (Q3 33288) |
| Sword | Stärkste Nahkampfwaffe | Rechtsklick auf Gegner (Q3 33287 bis 33289) |
| Bomb | Einmalig, der Träger stirbt, Explosion zerstört Felsen, Grunts und Ziegel im Radius von einem Feld | Aktionsmenü, Bombe wählen, Linksklick auf das Ziel (Q3 33254, 33308) |
| Time Bomb | Zeitbombe wird abgelegt, auch in Felsen versteckt | Aktionsmenü oder Rechtsklick auf Gegner, Linksklick auf Zielort (Q3 33330) |
| Rock-thrower | Wirft Steine | Aktionsmenü, Stein wählen, Linksklick auf Ziel (Q3 33265) |
| Boomerang | Trifft mehrere Grunts, Werfer muss zum Fangen am selben Feld stehen | Q3 33268 |
| Bricklayer | Baut Ziegelmauern auf Ziegel-Pads | Q3 33246, 33274 |
| Boxing Glove | Stößt das Ziel zurück | Q3 33259 |
| Sponge Gun | Schießt auf Ziel in Reichweite, stößt Gegner zurück | Q3 33312 |
| Welder's Kit | Feuert auf Gegner | Rechtsklick auf Gegner oder Aktionsmenü, dann Linksklick (Q3 33317) |
| Goober/Straw | Saugt Goo-Pfützen auf (Linksklick), greift auch Gegner an | Q3 33040 |
| Shield | Halbiert normalen Schaden, blockt Schaden von Fäusten, Handschuhen und Schilden | Q3 33264 |
| Spy Gear | Zeigt, was unter Fels oder in Loch liegt und ob ein Ziegel brechbar ist | Linksklick auf das Objekt (Q3 33243) |
| Spring | Sprung über Stacheln, Löcher, Lücken von einem Feld. Auf Stacheln gelandet bricht die Feder | Q3 33269 |
| Wings | Fliegen über Wasser, Löcher und Stacheln bis die Flugleiste leer ist, auch als schwache Waffe | Q3 33262, 33307 |
| Gravity Boots | Laufen auf Stacheln ohne Schaden, widerstehen Rückstoß | Q3 33335 |
| Toob | Betreten von Wasser, geht bei Stacheln verloren | Q3 33251 |
| Magic Wand | Zaubert, kein Angriff, jeder Einsatz kostet Gesundheit | Q3 33341 |
| Gun Hat | Fernwaffe, Einzelheiten nicht gelesen | Q5 |
| Warpstone | Trägt ein Warpstein-Stück: Spielzeug ja, Angreifen und Werkzeug aufheben nein | Q3 33293 |

Werkzeugeinsatz kostet Ausdauer, angezeigt als blauer Balken, Roidz (Powerup) heben das auf (Q3 33306, 33340).

### Spielzeuge

| Spielzeug | Wirkung | Bedienung |
|---|---|---|
| Squeak Toy | Lenkt einen Gegner ab, man kommt vorbei | Aktionsmenü, Symbol, dann Linksklick auf Boden (Toybox) oder auf den Gegner (Q3 33071, 33281, 33046) |
| Beach Ball, Jack-in-the-Box, Jumprope, Yo-Yo | Ablenkung, dauern unterschiedlich lang (Beach Ball länger als Jack-in-the-Box) | wie Squeak Toy (Q3 33250, 33089, Q5) |
| Baby-Walker, Go-Kart, Monster Wheel, Pogo-stick | Mobile Spielzeuge: Wer sie bekommt, fährt oder hüpft zufällig herum, bis sie kaputtgehen | Einem Gegner geben (Q3 33244, 33294, 33316, Q5) |
| Scroll | Einmal-Zauber (Freeze, Health, Resurrection, Random Toyz, Teleport, Rolling Ballz), zählt als Spielzeug | Aktionsmenü, Scroll-Symbol (Q3 33271, Q5, Q6) |

Weitere Hinweise: Ein Spielzeug kann von einem Grunt zum anderen weitergegeben werden (Q6). Toy Boxes können Werkzeugdiebe ablenken (Q3 33280).

## Prüfung des Nachbaus

Laut den gefundenen Originaltexten ist der Nachbau an dieser Stelle **falsch**:

1. Linksklick auf ein Loch mit Schaufel muss das Loch zuschütten, nicht den Grunt hineinlaufen lassen (Q3 33061, 33063).
2. Nur der **Rechtsklick** auf ein Loch lässt ihn hineinlaufen (Q3 33061). Das ist ein bewusstes Risiko des Originals.
3. T ist nicht Voraussetzung für die Schaufel, sondern Abkürzung für das Aktionsmenü (Q3 33266). Es darf gerne zusätzlich funktionieren.
4. Die F1-Seite des Nachbaus ("linke Maustaste = Select grunt or use item") passt zum Original: Linksklick wählt aus oder benutzt ein Werkzeug, wenn der Cursor es anzeigt.

Vorbehalt: Die entscheidenden Sätze stammen aus den Hilfeboxen des Spiels (transkribiert auf einer Fanseite), nicht aus dem gedruckten Handbuch und nicht direkt aus `GRUNTZ.HLP`. Gegenprüfung bei Gelegenheit direkt in der Datei (siehe unten) oder im Original-Spiel.

## Was nicht gelang

- `GRUNTZ.HLP` (1,7 MB, WinHelp 3.x/4.0) wurde über das Datei-Listing der ISO bei archive.org lesend abgerufen. Das Verzeichnis, die Phrasentabelle und der Topic-Stream ließen sich öffnen, der Text liegt aber in einer zusätzlichen Kompression, die nicht zuverlässig entpackt wurde. Ein Hilfe-Dekompiler (z. B. helpdeco) auf der lokal vorhandenen ISO würde den Volltext liefern. Das war hier nicht vorgesehen (nichts ausführen).
- Der englische Klartext https://www.museo8bits.com/biblioteca/pc/manuales/gruntz/gruntz_manual_en.txt war nicht erreichbar (Verbindung abgelehnt). Falls er das gedruckte englische Handbuch ist, enthält er voraussichtlich ebenfalls nur das Kurzheft.
- Das PDF des (französischen) Handbuchs: https://archive.org/download/Gruntz/gruntz_manual.pdf

## Umsetzung im Nachbau (Karte 3757)

Stand: 09.12.2026. Belegt durch Tests, nicht durch das Original.

- Linksklick mit Schaufel auf ein offenes Loch benutzt das Werkzeug und füllt es (`mouse_shovel_left_click_fills_hole`, `mouse_shovel_training2_holes`: Schaufel in Training 2 mit Rechtsklick holen, dann Linksklick auf alle drei Löcher, sowohl nach dem Aufheben als auch währenddessen). Der Rechtsklick lässt den Grunt hineinlaufen.
- Gefunden und behoben: Hat der Grunt nach einem Werkzeugeinsatz noch keine Ausdauer (blauer Balken) und bekommt den nächsten Befehl auf ein passendes Ziel, lief er nach dem Muster aus Dizgruntled (`ToolController.useTool` gibt bei zu wenig Ausdauer `false` zurück) einfach hin, bei einem Loch also hinein. Jetzt wartet er neben dem Ziel, bis der Balken weg ist, und benutzt dann das Werkzeug (`mouse_shovel_waits_for_stamina`). Ob das Original dort wartet, ist vermutet (Hilfetext: er muss warten, bis er wieder kann).
- Offen: Der Fall aus dem Fehlerbericht (Klick auf ein Loch bei voller Ausdauer) ließ sich im Test nicht nachstellen; die Ausdauer ist die einzige gefundene Ursache. Tritt es weiter auf, bitte Level, Kachel und ob der Grunt gerade ein Werkzeug benutzt hatte angeben.
