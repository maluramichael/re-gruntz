#include "frontend/booty_counts.h"

#include <algorithm>
#include <sstream>

namespace gruntz {

namespace {

// Order of the numbers in progress.ini, new ones only at the end.
constexpr int BootyCounts::* kFields[] = {
    &BootyCounts::time_ms,        &BootyCounts::survivors, &BootyCounts::deaths,      &BootyCounts::tools,
    &BootyCounts::tools_total,    &BootyCounts::toys,      &BootyCounts::toys_total,  &BootyCounts::powerups,
    &BootyCounts::powerups_total, &BootyCounts::coins,     &BootyCounts::coins_total, &BootyCounts::secrets,
    &BootyCounts::secrets_total};

constexpr int kLargest = 100000000;  // keeps the sum of four levels inside an int

}  // namespace

BootyCounts& BootyCounts::operator+=(const BootyCounts& o) {
    for (int BootyCounts::* const f : kFields) this->*f += o.*f;
    return *this;
}

std::string BootyCounts::to_text() const {
    std::string out;
    for (int BootyCounts::* const f : kFields) out += (out.empty() ? "" : " ") + std::to_string(this->*f);
    return out;
}

std::optional<BootyCounts> BootyCounts::from_text(const std::string& text) {
    std::istringstream in(text);
    BootyCounts c;
    for (int BootyCounts::* const f : kFields) {
        if (!(in >> c.*f)) return std::nullopt;
        c.*f = (std::min)((std::max)(c.*f, 0), kLargest);
    }
    return c;
}

}  // namespace gruntz
