#include "assets/x86_mini.h"

#include <utility>

namespace gruntz {

namespace {
// Rücksprungadresse des äußersten Aufrufs; dort liegt nie Code.
constexpr uint32_t kDone = 0xFFFFFFF0u;
// Rechenart in der Reihenfolge der Befehlsgruppe 80h bis 83h.
enum { kAdd, kOr, kAdc, kSbb, kAnd, kSub, kXor, kCmp };
}  // namespace

void MiniX86::map(uint32_t base, const uint8_t* data, size_t len, size_t size, bool code) {
    Block b;
    b.base = base;
    b.data = data;
    b.len = len < size ? len : size;
    b.size = size;
    b.code = code;
    blocks_.push_back(std::move(b));
}

void MiniX86::map_rw(uint32_t base, size_t size) {
    Block b;
    b.base = base;
    b.size = size;
    b.rw.assign(size, 0);
    blocks_.push_back(std::move(b));
}

bool MiniX86::read(uint32_t addr, int bytes, uint32_t& value) const {
    if (bytes == 4) {
        const auto o = overrides.find(addr);
        if (o != overrides.end()) {
            value = o->second;
            return true;
        }
    }
    for (const Block& b : blocks_) {
        if (addr < b.base || uint64_t(addr - b.base) + uint64_t(bytes) > b.size) continue;
        const size_t at = addr - b.base;
        value = 0;
        for (int i = bytes - 1; i >= 0; --i) {
            const size_t p = at + size_t(i);
            const uint8_t byte = !b.rw.empty() ? b.rw[p] : p < b.len ? b.data[p] : uint8_t(0);
            value = value << 8 | byte;
        }
        return true;
    }
    return false;
}

bool MiniX86::write(uint32_t addr, int bytes, uint32_t value) {
    for (Block& b : blocks_) {
        if (b.rw.empty() || addr < b.base || uint64_t(addr - b.base) + uint64_t(bytes) > b.size) continue;
        for (int i = 0; i < bytes; ++i) b.rw[addr - b.base + size_t(i)] = uint8_t(value >> (8 * i));
        return true;
    }
    return false;
}

bool MiniX86::fetch(int bytes, uint32_t& value) {
    for (const Block& b : blocks_) {
        if (!b.code || eip_ < b.base || uint64_t(eip_ - b.base) + uint64_t(bytes) > b.len) continue;
        value = 0;
        for (int i = bytes - 1; i >= 0; --i) value = value << 8 | b.data[eip_ - b.base + size_t(i)];
        eip_ += uint32_t(bytes);
        return true;
    }
    return false;
}

bool MiniX86::modrm(Operand& rm, int& reg_field) {
    uint32_t m = 0;
    if (!fetch(1, m)) return false;
    const int mod = int(m >> 6), low = int(m & 7);
    reg_field = int(m >> 3 & 7);
    rm = Operand();
    if (mod == 3) {
        rm.is_reg = true;
        rm.reg = low;
        return true;
    }
    uint32_t addr = 0, disp = 0;
    bool base_used = false, index_used = false;
    int base = low;
    if (low == ESP) {  // SIB-Byte
        uint32_t sib = 0;
        if (!fetch(1, sib)) return false;
        const int index = int(sib >> 3 & 7);
        base = int(sib & 7);
        if (index != ESP) {
            addr += reg[index] << (sib >> 6);
            index_used = true;
        }
    }
    if (!(mod == 0 && base == EBP)) {
        addr += reg[base];
        base_used = true;
    }
    if (mod == 1) {
        if (!fetch(1, disp)) return false;
        addr += uint32_t(int32_t(int8_t(disp)));
    } else if (mod == 2 || !base_used) {
        if (!fetch(4, disp)) return false;
        addr += disp;
    }
    rm.addr = addr;
    rm.absolute = !base_used && !index_used;
    return true;
}

bool MiniX86::load(const Operand& o, int bytes, uint32_t& value) {
    if (o.is_reg) {
        value = bytes == 2 ? reg[o.reg] & 0xFFFFu : reg[o.reg];
        return true;
    }
    if (o.absolute) absolute_reads.insert(o.addr);
    return read(o.addr, bytes, value);
}

bool MiniX86::store(const Operand& o, int bytes, uint32_t value) {
    if (!o.is_reg) return write(o.addr, bytes, value);
    reg[o.reg] = bytes == 2 ? (reg[o.reg] & 0xFFFF0000u) | (value & 0xFFFFu) : value;
    return true;
}

bool MiniX86::push(uint32_t value) {
    reg[ESP] -= 4;
    return write(reg[ESP], 4, value);
}

bool MiniX86::pop(uint32_t& value) {
    if (!read(reg[ESP], 4, value)) return false;
    reg[ESP] += 4;
    return true;
}

bool MiniX86::alu(int op, uint32_t a, uint32_t b, uint32_t& result) {
    switch (op) {
        case kAdd:
        case kAdc: {
            const uint64_t wide = uint64_t(a) + b + (op == kAdc && cf_ ? 1 : 0);
            result = uint32_t(wide);
            cf_ = (wide >> 32) != 0;
            of_ = ((~(a ^ b) & (a ^ result)) >> 31) != 0;
            break;
        }
        case kSub:
        case kCmp:
            result = a - b;
            cf_ = a < b;
            of_ = (((a ^ b) & (a ^ result)) >> 31) != 0;
            break;
        case kOr:
        case kAnd:
        case kXor:
            result = op == kOr ? a | b : op == kAnd ? a & b : a ^ b;
            cf_ = of_ = false;
            break;
        default:
            return false;
    }
    zf_ = result == 0;
    sf_ = (result >> 31) != 0;
    return true;
}

// op: 4 shl, 5 shr, 7 sar (Zählung der Gruppe D3h).
bool MiniX86::shift(int op, uint32_t& value, uint32_t count) {
    if (op != 4 && op != 5 && op != 7) return false;
    count &= 31;
    if (!count) return true;
    if (op == 4) {
        cf_ = (value >> (32 - count) & 1) != 0;
        value <<= count;
        of_ = ((value >> 31) != 0) != cf_;
    } else {
        cf_ = (value >> (count - 1) & 1) != 0;
        of_ = op == 5 && (value >> 31) != 0;
        const uint32_t sign = op == 7 && (value >> 31) ? ~(0xFFFFFFFFu >> count) : 0;
        value = value >> count | sign;
    }
    zf_ = value == 0;
    sf_ = (value >> 31) != 0;
    return true;
}

bool MiniX86::condition(int cc, bool& taken) const {
    switch (cc >> 1) {
        case 0:
            taken = of_;
            break;
        case 1:
            taken = cf_;
            break;
        case 2:
            taken = zf_;
            break;
        case 3:
            taken = cf_ || zf_;
            break;
        case 4:
            taken = sf_;
            break;
        case 6:
            taken = sf_ != of_;
            break;
        case 7:
            taken = zf_ || sf_ != of_;
            break;
        default:
            return false;  // Parität wird nicht mitgeführt
    }
    if (cc & 1) taken = !taken;
    return true;
}

bool MiniX86::step() {
    uint32_t op = 0, imm = 0, a = 0, b = 0, result = 0;
    Operand rm;
    int r = 0, bytes = 4;
    bool rep = false;
    if (!fetch(1, op)) return false;
    if (op == 0x66) {
        bytes = 2;
        if (!fetch(1, op)) return false;
    }
    if (op == 0xF3) {
        rep = true;
        if (!fetch(1, op)) return false;
        if (op == 0x66) {
            bytes = 2;
            if (!fetch(1, op)) return false;
        }
        if (op != 0xAB) return false;
    }
    if (bytes == 2 && op != 0x89 && op != 0x8B && op != 0xC7 && op != 0xAB) return false;

    // Rechenbefehle r/m,r (01h ...) und r,r/m (03h ...).
    if (op < 0x40 && ((op & 7) == 1 || (op & 7) == 3)) {
        const int kind = int(op >> 3);
        if (!modrm(rm, r) || !load(rm, 4, a)) return false;
        if ((op & 7) == 1) {
            if (!alu(kind, a, reg[r], result)) return false;
            return kind == kCmp || store(rm, 4, result);
        }
        if (!alu(kind, reg[r], a, result)) return false;
        if (kind != kCmp) reg[r] = result;
        return true;
    }
    if (op >= 0x40 && op < 0x50) {  // inc/dec r32, CF bleibt
        const bool carry = cf_;
        uint32_t& v = reg[op & 7];
        if (!alu(op < 0x48 ? kAdd : kSub, v, 1, v)) return false;
        cf_ = carry;
        return true;
    }
    if (op >= 0x50 && op < 0x58) return push(reg[op & 7]);
    if (op >= 0x58 && op < 0x60) {
        if (!pop(a)) return false;
        reg[op & 7] = a;
        return true;
    }
    if (op >= 0x70 && op < 0x80) {
        bool taken = false;
        if (!fetch(1, imm) || !condition(int(op & 15), taken)) return false;
        if (taken) eip_ += uint32_t(int32_t(int8_t(imm)));
        return true;
    }
    if (op >= 0xB8 && op < 0xC0) {
        if (!fetch(4, imm)) return false;
        reg[op & 7] = imm;
        return true;
    }
    switch (op) {
        case 0x0F: {  // nur jcc mit langer Distanz
            bool taken = false;
            if (!fetch(1, op) || (op & 0xF0) != 0x80 || !fetch(4, imm) || !condition(int(op & 15), taken)) return false;
            if (taken) eip_ += imm;
            return true;
        }
        case 0x68:
            return fetch(4, imm) && push(imm);
        case 0x6A:
            return fetch(1, imm) && push(uint32_t(int32_t(int8_t(imm))));
        case 0x81:
        case 0x83:
            if (!modrm(rm, r) || !fetch(op == 0x81 ? 4 : 1, imm) || !load(rm, 4, a)) return false;
            if (op == 0x83) imm = uint32_t(int32_t(int8_t(imm)));
            if (!alu(r, a, imm, result)) return false;
            return r == kCmp || store(rm, 4, result);
        case 0x85:
            return modrm(rm, r) && load(rm, 4, a) && alu(kAnd, a, reg[r], result);
        case 0x89:
            return modrm(rm, r) && store(rm, bytes, reg[r]);
        case 0x8B:
            if (!modrm(rm, r) || !load(rm, bytes, a)) return false;
            b = bytes == 2 ? (reg[r] & 0xFFFF0000u) | a : a;
            reg[r] = b;
            return true;
        case 0x8D:
            if (!modrm(rm, r) || rm.is_reg) return false;
            reg[r] = rm.addr;
            return true;
        case 0x90:
            return true;
        case 0xA1: {
            if (!fetch(4, imm)) return false;
            Operand abs;
            abs.addr = imm;
            abs.absolute = true;
            if (!load(abs, 4, a)) return false;
            reg[EAX] = a;
            return true;
        }
        case 0xAB: {  // stos, Richtung aufwärts
            const uint32_t count = rep ? reg[ECX] : 1;
            if (count > 0x10000) return false;
            if (rep && !first_fill_bytes) {
                first_fill_at = reg[EDI];
                first_fill_bytes = count * uint32_t(bytes);
            }
            for (uint32_t i = 0; i < count; ++i) {
                if (!write(reg[EDI], bytes, reg[EAX])) return false;
                reg[EDI] += uint32_t(bytes);
            }
            if (rep) reg[ECX] = 0;
            return true;
        }
        case 0xC1:
        case 0xD1:
        case 0xD3:
            if (!modrm(rm, r) || !load(rm, 4, a)) return false;
            imm = op == 0xD1 ? 1 : reg[ECX];
            if (op == 0xC1 && !fetch(1, imm)) return false;
            return shift(r, a, imm) && store(rm, 4, a);
        case 0xC2:
        case 0xC3:
            imm = 0;
            if ((op == 0xC2 && !fetch(2, imm)) || !pop(a)) return false;
            reg[ESP] += imm;
            eip_ = a;
            return true;
        case 0xC7:
            if (!modrm(rm, r) || r != 0 || !fetch(bytes, imm)) return false;
            return store(rm, bytes, imm);
        case 0xE8:
            if (!fetch(4, imm) || !push(eip_)) return false;
            eip_ += imm;
            return true;
        case 0xE9:
            if (!fetch(4, imm)) return false;
            eip_ += imm;
            return true;
        case 0xEB:
            if (!fetch(1, imm)) return false;
            eip_ += uint32_t(int32_t(int8_t(imm)));
            return true;
        case 0xFF:  // nur jmp r/m32 (Sprungtabelle)
            if (!modrm(rm, r) || r != 4 || !load(rm, 4, a)) return false;
            eip_ = a;
            return true;
        default:
            return false;
    }
}

bool MiniX86::call(uint32_t entry, const std::vector<uint32_t>& args, int max_steps) {
    for (size_t i = args.size(); i > 0; --i)
        if (!push(args[i - 1])) return false;
    if (!push(kDone)) return false;
    eip_ = entry;
    for (int i = 0; i < max_steps; ++i) {
        if (!step()) return false;
        if (eip_ == kDone) return true;
    }
    return false;
}

}  // namespace gruntz
