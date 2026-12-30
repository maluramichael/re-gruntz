#include "game/items.h"

#include <cstring>

namespace gruntz {
namespace {

// Dizgruntled client/src/logic/Pickup.ts (MIT).
const char* const kTools[] = {"BOMB",   "BOOMERANG",    "BRICK",  "CLUB",    "GAUNTLETZ", "GLOVEZ",
                              "GOOBER", "GRAVITYBOOTZ", "GUNHAT", "NERFGUN", "ROCK",      "SHIELD",
                              "SHOVEL", "SPRING",       "SPY",    "SWORD",   "TIMEBOMB",  "TOOB",
                              "WAND",   "WARPSTONE",    "WELDER", "WINGZ"};
const char* const kToys[] = {"BABYWALKER", "BEACHBALL", "BIGWHEEL", "GOKART",    "JACKINTHEBOX",
                             "JUMPROPE",   "POGOSTICK", "SCROLL",   "SQUEAKTOY", "YOYO"};
const char* const kPowerups[] = {"GHOST",      "SUPERSPEED", "INVULNERABILITY", "CONVERSION",
                                 "DEATHTOUCH", "ROIDZ",      "REACTIVEARMOR"};
const char* const kCurses[] = {"BLACKSCREEN", "MINICAM", "RANDOMCOLORZ", "SCREENSHAKE"};
const char* const kRewards[] = {"COIN", "SECRETW", "SECRETA", "SECRETR", "SECRETP"};
const char* const kUtilities[] = {"MEGAPHONEZ", "HEALTH1", "HEALTH2", "HEALTH3", "STOPWATCH", "TOYBOX", "TIMEBOMB"};

template <size_t N>
bool contains(const char* const (&list)[N], const std::string& s) {
    for (const char* e : list)
        if (s == e) return true;
    return false;
}

// Dizgruntled client/src/data/GruntInfo.ts ToolInfos (MIT). Bei mehreren Werten (attackDelay [300, 430])
// gilt hier der erste.
//   name, damage, rate, recharge, itemRecharge, attackDelay, attackIdleDelay, struckDelay, deathDuration
// Abweichend davon: BOMB recharge nach ATTRIBUTEZ [BOMBGRUNT] AttackDowntime, SPRING rate nach [SPRINGGRUNT]
// TimePerTile.
const ToolInfo kToolInfos[] = {
    {"NORMAL", 1, 600, 2000, 0, 290, 350, 430, 0},       {"REAPER", 100, 800, 0, 0, 700, 700, 430, 0},
    {"HAREKRISHNA", 0, 600, 0, 0, 600, 400, 430, 0},     {"BOMB", 1, 600, 2000, 0, 1500, 450, 430, 0},
    {"BOOMERANG", 6, 600, 6000, 0, 400, 320, 240, 0},    {"BRICK", 4, 600, 2500, 15000, 430, 230, 420, 3200},
    {"CLUB", 8, 600, 3500, 0, 370, 350, 550, 0},         {"GAUNTLETZ", 5, 600, 2750, 2750, 300, 300, 430, 0},
    {"GLOVEZ", 1, 600, 2000, 0, 200, 280, 430, 0},       {"GOOBER", 2, 600, 2250, 2250, 250, 270, 590, 2730},
    {"GRAVITYBOOTZ", 3, 600, 2250, 0, 475, 475, 430, 0}, {"GUNHAT", 10, 600, 10000, 0, 360, 200, 310, 1200},
    {"NERFGUN", 1, 600, 5000, 0, 350, 350, 430, 0},      {"ROCK", 8, 600, 8000, 0, 300, 340, 490, 2310},
    {"SHIELD", 1, 600, 2000, 0, 300, 300, 430, 0},       {"SHOVEL", 6, 600, 3000, 3000, 300, 330, 480, 1400},
    {"SPRING", 5, 800, 2750, 0, 525, 525, 1900, 0},      {"SPY", 4, 500, 2500, 5000, 325, 325, 430, 0},
    {"SWORD", 10, 600, 4000, 0, 300, 300, 430, 2100},    {"TIMEBOMB", 0, 600, 8000, 0, 700, 700, 430, 0},
    {"TOOB", 2, 600, 2250, 0, 340, 340, 430, 0},         {"TOOBWATER", 2, 1000, 2250, 0, 340, 340, 430, 0},
    {"WAND", 0, 600, 2000, 15000, 500, 500, 430, 0},     {"WARPSTONEZ", 0, 800, 2000, 0, 0, 0, 430, 0},
    {"WELDER", 20, 600, 15000, 0, 250, 250, 430, 2250},  {"WINGZ", 2, 600, 5000, 0, 450, 450, 430, 3150},
};

const char* const kColors[] = {"ORANGE", "GREEN", "DKGREEN", "YELLOW", "PURPLE", "PINK",  "HOTPINK", "RED",
                               "DKBLUE", "BLUE",  "CYAN",    "TURQ",   "DKRED",  "BLACK", "WHITE"};
const char* const kTeamColors[] = {"ORANGE", "GREEN", "BLUE", "RED"};
const char* const kAi[] = {"",       "DumbChaser", "SmartChaser", "HitAndRun", "Defender", "PostGuard", "ObjectGuard",
                           "Bomber", "Brick",      "Gauntletz",   "Goober",    "Shovel",   "TimeBomb",  "ToolThief",
                           "Toyer",  "Wand",       "Scroll"};

bool ends_with(const std::string& s, const char* suffix) {
    const size_t n = std::strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

}  // namespace

const ToyInfo* toy_info(const std::string& toy) {
    static const ToyInfo kToyInfos[] = {
        {"BABYWALKER", 5000, 2080, 1200, 1}, {"BEACHBALL", 25000, 2080, 0, 0},    {"BIGWHEEL", 15000, 2080, 600, 3},
        {"GOKART", 20000, 2080, 600, 4},     {"JACKINTHEBOX", 20000, 2080, 0, 0}, {"JUMPROPE", 15000, 2080, 0, 0},
        {"POGOSTICK", 10000, 2080, 600, 2},  {"SCROLL", 4200, 1700, 0, 0},        {"SQUEAKTOY", 10000, 2080, 0, 0},
        {"YOYO", 5000, 2080, 0, 0},
    };
    for (const ToyInfo& t : kToyInfos)
        if (toy == t.name) return &t;
    return nullptr;
}

const ToolInfo& tool_info(const std::string& tool) {
    const std::string key = tool.compare(0, 9, "WARPSTONE") == 0 ? "WARPSTONEZ" : tool;  // gesetzt heißt er WARPSTONE
    for (const ToolInfo& t : kToolInfos)
        if (key == t.name) return t;
    return kToolInfos[0];
}

std::string pickup_item(int32_t index) {
    // Dizgruntled Pickup.ts getPickupItem, Bereichsgrenzen wörtlich übernommen.
    if (index <= 0) return "";
    if (index < 23) return kTools[index - 1];
    if (index < 33) return kToys[index - 23];
    if (index == 50) return "MEGAPHONEZ";
    if (index < 50) return "";
    if (index < 54) return kUtilities[index - 50];
    if (index < 61) return kPowerups[index - 54];
    if (index < 75) return index - 61 < 4 ? kCurses[index - 61] : "";
    if (index == 75) return "STOPWATCH";
    if (index == 80) return "COIN";
    if (index == 85) return "TOYBOX";
    if (index >= 89 && index < 94) return kRewards[index - 89];
    if (index < 94) return "";
    return "TIMEBOMB";
}

int32_t pickup_index(const std::string& item) {
    if (item.empty()) return 0;
    for (int32_t i = 1; i < 100; ++i)
        if (pickup_item(i) == item) return i;
    return 0;
}

std::string pickup_item_from_image(const std::string& image_ref) {
    // Letzter Pfadteil, ohne Präfix "GAME_": "INGAMEICONZ_TOOLZ_GAUNTLETZ".
    std::string g = image_ref;
    const size_t slash = g.find_last_of("/\\");
    if (slash != std::string::npos) g = g.substr(slash + 1);
    if (g.compare(0, 5, "GAME_") == 0) g = g.substr(5);
    std::vector<std::string> parts;
    size_t start = 0;
    for (;;) {
        const size_t p = g.find('_', start);
        parts.push_back(g.substr(start, p == std::string::npos ? std::string::npos : p - start));
        if (p == std::string::npos) break;
        start = p + 1;
    }
    // parts[0] = INGAMEICONZ, [1] = Art, [2] = Gegenstand
    if (parts.size() < 2) return g;  // TOYBOX
    const std::string& type = parts[1];
    if (parts.size() < 3 || parts[2].empty()) return type;
    const std::string& item = parts[2];
    if (type == "TOOLZ") {
        const bool cut = ends_with(item, "Z") && item != "GAUNTLETZ" && item != "GLOVEZ" && item != "GRAVITYBOOTZ" &&
                         item != "WINGZ";
        return cut ? item.substr(0, item.size() - 1) : item;
    }
    if (type == "TOYZ") return item.substr(0, item.size() - 1);
    return item;
}

bool is_warpstone(const std::string& item) {
    return item.compare(0, 9, "WARPSTONE") == 0;
}

ItemType item_type(const std::string& item) {
    if (item.empty()) return ItemType::None;
    if (contains(kTools, item) || is_warpstone(item)) return ItemType::Tool;
    if (contains(kToys, item)) return ItemType::Toy;
    if (contains(kPowerups, item)) return ItemType::Powerup;
    if (contains(kUtilities, item)) return ItemType::Utility;
    if (contains(kCurses, item)) return ItemType::Curse;
    return ItemType::Reward;
}

bool mod_may_give(const std::string& item, ItemType type) {
    return pickup_index(item) > 0 && item != "WARPSTONE" && item_type(item) == type;
}

std::string tool_from_index(int32_t index) {
    if (index < 1 || index > int32_t(sizeof(kTools) / sizeof(kTools[0]))) return "";
    return kTools[index - 1];
}

std::string toy_from_index(int32_t index) {
    const int32_t i = index - 23;
    if (i < 0 || i >= int32_t(sizeof(kToys) / sizeof(kToys[0]))) return "";
    return kToys[i];
}

bool is_water_tool(const std::string& tool) {
    return tool == "TOOB" || tool == "TOOBWATER" || tool == "WINGZ";
}

std::string pickup_voice_name(const std::string& item) {
    static const char* const map[][2] = {
        {"BEACHBALL", "BEACHBALLZ"},
        {"BIGWHEEL", "BIGWHEELZ"},
        {"BOOMERANG", "BOOMERANGZ"},
        {"BOMB", "BOMBZ"},
        {"BRICK", "BRICKZ"},
        {"GOOBER", "GOOBERZ"},
        {"GUNHAT", "GUNHATZ"},
        {"JUMPROPE", "JUMPROPEZ"},
        {"POGOSTICK", "POGOSTICKZ"},
        {"ROCK", "ROCKZ"},
        {"SCROLL", "SCROLLZ"},
        {"SHIELD", "SHIELDZ"},
        {"SHOVEL", "SHOVELZ"},
        {"SPRING", "SPRINGZ"},
        {"SPY", "SPYZ"},
        {"TOOB", "TOOBZ"},
        {"TIMEBOMB", "TIMEBOMBZ"},
        {"WAND", "WANDZ"},
        {"WARPSTONEZ1", "WARPSTONE"},
        {"WARPSTONEZ2", "WARPSTONE"},
        {"WARPSTONEZ3", "WARPSTONE"},
        {"WARPSTONEZ4", "WARPSTONE"},
        {"WELDER", "WELDERZ"},
        {"SWORD", "SWORDZ"},
        {"BABYWALKER", "BABYWALKERZ"},
        {"GOKART", "GOKARTZ"},
        {"YOYO", "YOYOZ"},
        {"HEALTH1", "ZAPCAN"},
        {"HEALTH2", "ZAP2LITRE"},
        {"HEALTH3", "ZAPKEG"},
    };
    for (const auto& m : map)
        if (item == m[0]) return m[1];
    return item;
}

const char* color_name(int32_t index) {
    return index >= 0 && index < int32_t(sizeof(kColors) / sizeof(kColors[0])) ? kColors[index] : "";
}
const char* palette_color_name(int32_t index) {
    static const char* const kPalette[] = {"ORANGE",  "GREEN",    "BLUE",   "RED",     "PURPLE", "YELLOW",
                                           "HOTPINK", "BLACK",    "DKBLUE", "DKGREEN", "TURQ",   "DKRED",
                                           "PINK",    "DKYELLOW", "GREY",   "CYAN",    "WHITE"};
    return index >= 0 && index < int32_t(sizeof(kPalette) / sizeof(kPalette[0])) ? kPalette[index] : "";
}
const char* team_color_name(int32_t team) {
    return team >= 0 && team < 4 ? kTeamColors[team] : "";
}
const char* spell_color_name(int32_t spell) {
    static const char* const kSpellColors[] = {"WHITE", "GREEN", "ORANGE", "PINK", "BLUE", "RED"};
    return spell >= 1 && spell <= 6 ? kSpellColors[spell - 1] : "";
}
const char* ai_name(int32_t index) {
    return index > 0 && index < int32_t(sizeof(kAi) / sizeof(kAi[0])) ? kAi[index] : "";
}
const char* ai_tool(const std::string& ai) {
    static const char* const map[][2] = {{"Bomber", "BOMB"},   {"Brick", "BRICK"},   {"Gauntletz", "GAUNTLETZ"},
                                         {"Goober", "GOOBER"}, {"Shovel", "SHOVEL"}, {"TimeBomb", "TIMEBOMB"},
                                         {"Wand", "WAND"}};
    for (const auto& m : map)
        if (ai == m[0]) return m[1];
    return "";
}

// Dizgruntled client/src/data/GruntVoices.ts (MIT).
const VoiceSet& voices_select() {
    static const VoiceSet v{"VOICES/ACKNOWLEDGE/SELECTGRUNT",
                            {"1J", "1K", "1A", "1B", "1C", "1D", "1E", "1F", "1G", "1H", "1I"}};
    return v;
}
const VoiceSet& voices_good_command() {
    static const VoiceSet v{"VOICES/ACKNOWLEDGE/GOODCOMMAND", {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J"}};
    return v;
}
const VoiceSet& voices_bad_command() {
    static const VoiceSet v{"VOICES/ACKNOWLEDGE/BADCOMMAND", {"E", "F", "G", "H", "I", "J", "K", "A", "B", "C", "D"}};
    return v;
}
const VoiceSet& voices_attack_command() {
    static const VoiceSet v{"VOICES/ACKNOWLEDGE/COMMANDATTACK",
                            {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L"}};
    return v;
}
const VoiceSet& voices_entry() {
    static const VoiceSet v{"VOICES/ENTRANCEZ/",
                            {"TWOG",   "ONED",   "TWOH",   "ONEE",   "ONEF",   "ONEG",   "ONEH", "ONEI", "ONEJ",
                             "THREEA", "THREEB", "THREEC", "THREED", "THREEE", "THREEF", "TWOA", "TWOB", "TWOC",
                             "ONEA",   "TWOD",   "ONEA2",  "TWOE",   "ONEB",   "TWOF",   "ONEC"}};
    return v;
}
const VoiceSet& voices_exit() {
    static const VoiceSet v{"VOICES/EXITZ/",
                            {"ONEE", "THREEA", "THREEB", "THREEC", "THREED", "THREEE", "TWOA", "TWOC", "TWOD", "TWOE",
                             "ONEA", "ONEB", "ONEC", "ONED"}};
    return v;
}
const VoiceSet& voices_goo_death() {
    static const VoiceSet v{"VOICES/GRUNTZ/NORMALGRUNT/DEATH",
                            {"X", "D", "Y", "E", "Z", "F", "Z1", "G", "Z2", "H", "I", "J", "K", "L",
                             "M", "N", "O", "P", "Q", "R", "S",  "U", "A",  "V", "B", "W", "C"}};
    return v;
}
const VoiceSet& voices_spikez() {
    static const VoiceSet v{"VOICES/DAMAGETILE/DAMAGE", {"A", "B", "C", "D", "F", "G", "I", "J", "K"}};
    return v;
}
const VoiceSet& voices_gauntletz() {
    static const VoiceSet v{"VOICES/GRUNTZ/GAUNTLETZGRUNT/ITEM",
                            {"O", "P", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N"}};
    return v;
}
const VoiceSet& voices_shovel() {
    static const VoiceSet v{"VOICES/GRUNTZ/SHOVELGRUNT/ITEM",
                            {"H1", "H2", "I1", "I2", "L",  "M",  "N",  "O",  "D",  "E",
                             "F1", "F2", "F3", "F4", "F5", "F6", "F7", "G1", "G2", "G3"}};
    return v;
}

}  // namespace gruntz
