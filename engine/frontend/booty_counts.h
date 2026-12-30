#pragma once
// The numbers of the booty screen: of one level, or summed over the four levels of an area.
#include <optional>
#include <string>

namespace gruntz {

struct BootyCounts {
    int time_ms = 0;
    int survivors = 0;
    int deaths = 0;
    int tools = 0, tools_total = 0;
    int toys = 0, toys_total = 0;
    int powerups = 0, powerups_total = 0;
    int coins = 0, coins_total = 0;
    int secrets = 0, secrets_total = 0;

    BootyCounts& operator+=(const BootyCounts& o);
    // One line of progress.ini: all numbers with spaces between them.
    std::string to_text() const;
    // Empty for a line that does not hold all numbers.
    static std::optional<BootyCounts> from_text(const std::string& text);
};

}  // namespace gruntz
