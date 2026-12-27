#pragma once
// Damages files at places from a fixed seed and checks how a reader answers: it succeeds, or it throws an exception
// with a message. Pattern: re-nfsu tests/test_broken_files.cpp. GRUNTZ_TEST_BROKEN_ROUNDS sets how often each file is
// damaged.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <iterator>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

#include "check.h"
#include "core/bytes.h"

namespace gruntz::test {

using FileBytes = std::vector<uint8_t>;

inline ByteView view_of(const FileBytes& bytes) {
    return ByteView(bytes.data(), bytes.size());
}

class Dice {
public:
    explicit Dice(uint32_t seed) : state_(seed) {}
    uint32_t next() {  // xorshift32 (Marsaglia)
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return state_;
    }
    size_t below(size_t limit) { return limit == 0 ? 0 : (next() >> 8) % limit; }

private:
    uint32_t state_;
};

inline int damage_rounds(int normal) {
    const char* text = std::getenv("GRUNTZ_TEST_BROKEN_ROUNDS");
    return text ? std::atoi(text) : normal;
}

// Overwrites 1, 2 or 4 bytes with a value that is likely to hurt: a limit, a random one or a neighbour of the old one.
inline void damage_value(FileBytes& bytes, size_t at, Dice& dice) {
    static constexpr uint32_t kNasty[] = {0,      1,       2,          0x7f,       0xff,      0x7fff,
                                          0xffff, 0x10000, 0x7fffffff, 0x80000000, 0xffffffff};
    static constexpr size_t kWidths[] = {1, 2, 4};
    const size_t width = (std::min)(kWidths[dice.below(std::size(kWidths))], bytes.size() - at);
    uint32_t value = 0;
    std::memcpy(&value, bytes.data() + at, width);
    switch (dice.below(3)) {
        case 0:
            value = kNasty[dice.below(std::size(kNasty))];
            break;
        case 1:
            value = dice.next();
            break;
        default:
            value += uint32_t(dice.below(9)) - 4u;
            break;
    }
    std::memcpy(bytes.data() + at, &value, width);
}

// Running out of memory is no answer to a broken file: then a size from the file was believed.
inline void expect_answer(const std::string& what, const std::function<void()>& read) {
    try {
        read();
    } catch (const std::bad_alloc&) {
        check(false, what + ": a size from the file was allocated unchecked");
    } catch (const std::length_error&) {
        check(false, what + ": a size from the file was allocated unchecked");
    } catch (const std::exception& e) {
        if (!*e.what()) check(false, what + ": an exception without a message");
    }
}

inline void expect_refused(const std::string& what, const std::function<void()>& read) {
    bool refused = false;
    expect_answer(what, [&] {
        try {
            read();
        } catch (const std::bad_alloc&) {
            throw;
        } catch (const std::length_error&) {
            throw;
        } catch (const std::exception&) {
            refused = true;
        }
    });
    check(refused, what + " is refused");
}

struct Damage {
    int rounds;
    size_t head;  // half of the damage falls into this many bytes at the start
};

// Damages one to four values per round and cuts off the end now and then.
inline void read_damaged(const std::string& name, const FileBytes& good, const Damage& damage,
                         const std::function<void(const FileBytes&)>& read) {
    Dice dice(0x7654321u);
    for (int round = 0; round < damage.rounds; ++round) {
        FileBytes bytes = good;
        for (size_t left = dice.below(4) + 1; left > 0; --left) {
            const size_t reach = dice.below(2) == 0 ? (std::min)(damage.head, bytes.size()) : bytes.size();
            damage_value(bytes, dice.below(reach), dice);
        }
        if (dice.below(8) == 0) bytes.resize(dice.below(bytes.size()));
        expect_answer(name + " round " + std::to_string(round), [&] { read(bytes); });
    }
    check(true, name + ": " + std::to_string(damage.rounds) + " damaged versions read");
}

}  // namespace gruntz::test
