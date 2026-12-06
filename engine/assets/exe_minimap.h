#pragma once
// Kachelfarben der Übersichtskarte, zur Laufzeit aus der Gruntz.exe im Spielordner nachgerechnet (Karte 3487). Die
// Farben des Originals stehen nicht im Repo: je Gebiet setzt eine Funktion der Exe je Kachelnummer eine Farbe, die
// Engine rechnet sie mit einem kleinen Interpreter nach (assets/x86_mini.h). Nichts wird geladen oder ausgeführt.
//
// Es stehen keine Adressen im Code. Gesucht wird die Verteilerfunktion an ihrer Form: eine Sprungtabelle mit acht
// Fällen (Gebiet 1 bis 8), die zuerst die Farbtabelle im Objekt leert (erstes rep stos, daraus Lage und Größe) und
// dann je Gebiet eine Funktion ruft, die Farben im Pixelformat der Grafikkarte einträgt. Das Format steht in
// globalen Variablen in der Folge rot/grün/blau Verschiebung, rot/grün/blau Verlust (die Verschiebung für Blau wird
// nie gelesen). Je Farbanteil ein Lauf, in dem die beiden anderen Anteile herausfallen, liefert die vollen 8 Bit.
//
// In Gruntz.exe 1.01 beginnt der Verteiler bei 0x4a3c80 (Ghidra FUN_004a3c80). Gegen andere Fassungen (1.00) ist die
// Suche nicht geprüft; passt etwas nicht, ist das Ergebnis leer und die Karte nimmt die mittlere Kachelfarbe.
#include <cstdint>
#include <vector>

namespace gruntz {

// Farben (0x00RRGGBB) je Kachelnummer für Gebiet 1 bis 8; Kacheln ohne Eintrag sind schwarz. Leer, wenn die Exe nicht
// passt (anderes Gebiet, keine oder fremde Datei, unbekannter Befehl).
std::vector<uint32_t> exe_minimap_colors(const std::vector<uint8_t>& exe, int area);

}  // namespace gruntz
