#pragma once
// Sehr kleiner Interpreter für 32-Bit-x86 (Karte 3487). Er rechnet Funktionen aus der Gruntz.exe des Spielers nach,
// die nur Zahlen zusammensetzen (assets/exe_minimap.h). Die Datei wird dabei nur als Daten gelesen: nichts wird
// geladen oder ausgeführt, jeder Zugriff geht gegen die eingetragenen Blöcke, jeder unbekannte Befehl bricht ab.
// Befehlsaufbau nach Intel 64 and IA-32 Architectures Software Developer's Manual, Band 2.
//
// Verstanden werden (32 Bit, mit 66h-Vorsatz nur mov und stos): mov, lea, push, pop, add, adc, sub, cmp, or, xor,
// test, inc, dec, shl, shr, sar, stos/rep stos, call, jmp, jcc, ret, nop.
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

namespace gruntz {

class MiniX86 {
public:
    enum Reg { EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI };

    // Nur lesbarer Bereich: len Bytes aus data, dahinter Nullen bis size. Nur aus code-Bereichen werden Befehle geholt.
    // data muss so lange leben wie der Interpreter.
    void map(uint32_t base, const uint8_t* data, size_t len, size_t size, bool code);
    // Beschreibbarer, mit Nullen gefüllter Bereich.
    void map_rw(uint32_t base, size_t size);

    // Feste Werte für 32-Bit-Zugriffe auf diese Adressen (vor den Bereichen).
    std::map<uint32_t, uint32_t> overrides;
    uint32_t reg[8] = {};

    // Ruft die Funktion bei entry mit args (erstes Argument bei [esp+4]) auf und läuft bis zu ihrem ret. Der Stapel
    // muss als beschreibbarer Bereich bei esp liegen. false bei unbekanntem Befehl, Zugriff außerhalb der Bereiche
    // oder mehr als max_steps Schritten.
    bool call(uint32_t entry, const std::vector<uint32_t>& args, int max_steps);

    bool read(uint32_t addr, int bytes, uint32_t& value) const;

    // Aufzeichnungen aller Aufrufe: gelesene feste Adressen (ohne Register) und das erste rep stos.
    std::set<uint32_t> absolute_reads;
    uint32_t first_fill_at = 0, first_fill_bytes = 0;

private:
    struct Block {
        uint32_t base = 0;
        const uint8_t* data = nullptr;
        size_t len = 0, size = 0;
        bool code = false;
        std::vector<uint8_t> rw;
    };
    struct Operand {
        bool is_reg = false;
        int reg = 0;
        uint32_t addr = 0;
        bool absolute = false;
    };

    bool write(uint32_t addr, int bytes, uint32_t value);
    bool fetch(int bytes, uint32_t& value);
    bool modrm(Operand& rm, int& reg_field);
    bool load(const Operand& o, int bytes, uint32_t& value);
    bool store(const Operand& o, int bytes, uint32_t value);
    bool push(uint32_t value);
    bool pop(uint32_t& value);
    bool alu(int op, uint32_t a, uint32_t b, uint32_t& result);
    bool shift(int op, uint32_t& value, uint32_t count);
    bool condition(int cc, bool& taken) const;
    bool step();

    std::vector<Block> blocks_;
    uint32_t eip_ = 0;
    bool cf_ = false, zf_ = false, sf_ = false, of_ = false;
};

}  // namespace gruntz
