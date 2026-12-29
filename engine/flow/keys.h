#pragma once
// Tastencodes für die Tastenbelegung im Level (Karte 3442, Hilfe "Hot Keyz"). Es sind die Windows-Tastencodes (VK_*),
// hier als Zahlen, damit die Spielschicht ohne Windows-Header auskommt und Tests Tasten ohne Fenster auslösen können.
// Buchstaben und Ziffern gelten als ihr Großbuchstabe bzw. Ziffernzeichen ('A', '1').
namespace gruntz::key {
constexpr int Back = 0x08, Tab = 0x09, Enter = 0x0D, Esc = 0x1B, Space = 0x20;
constexpr int kDelete = 0x2E;
constexpr int Up = 0x26, Down = 0x28;  // Pfeiltasten (Menü)
constexpr int kArrowLeft = 0x25, kArrowRight = 0x27;
constexpr int kFKeyBase = 0x6F;  // F1 = kFKeyBase + 1 ... F12
constexpr int Num0 = 0x60, Num1 = 0x61, Num2 = 0x62, Num3 = 0x63, Num4 = 0x64, Num5 = 0x65, Num6 = 0x66, Num7 = 0x67,
              Num8 = 0x68, Num9 = 0x69, NumMultiply = 0x6A, NumDecimal = 0x6E, NumDivide = 0x6F, NumLock = 0x90;
constexpr int F1 = 0x70, F2 = 0x71, F3 = 0x72, F5 = 0x74, F8 = 0x77, F9 = 0x78;
// Diese vier stehen für das getippte Zeichen '[' ']' '-' '+', egal auf welcher Taste es liegt (Karte 3515,
// platform/window.h take_keys). Die Zahlen sind die der US-Belegung: VK_OEM_4, VK_OEM_6, VK_OEM_MINUS, VK_OEM_PLUS.
constexpr int BracketLeft = 0xDB, BracketRight = 0xDD, Minus = 0xBD, Plus = 0xBB;
constexpr int NumAdd = 0x6B, NumSubtract = 0x6D;
constexpr int kSemicolon = 0xBA, kPeriod = 0xBE;  // VK_OEM_1, VK_OEM_PERIOD
}  // namespace gruntz::key
