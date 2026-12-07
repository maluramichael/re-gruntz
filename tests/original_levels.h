#pragma once
// Die 36 Level der Vergleiche mit dem Original (docs/original-vergleich.md): 0 bis 3 Training, danach Level 1 bis 32.
#include <string>

namespace gruntz::test {

constexpr int kOriginalLevels = 36;

// Ordnername der Aufnahme: T1 bis T4, 01 bis 32.
inline std::string original_key(int i) {
    if (i < 4) return "T" + std::to_string(i + 1);
    const int n = i - 3;
    return std::string(n < 10 ? "0" : "") + std::to_string(n);
}

inline std::string original_level_path(int i) {
    if (i < 4) return "AREA1/WORLDZ/TRAINING" + std::to_string(i + 1) + ".WWD";
    const int n = i - 3;
    return "AREA" + std::to_string((n - 1) / 4 + 1) + "/WORLDZ/LEVEL" + std::to_string(n) + ".WWD";
}

}  // namespace gruntz::test
