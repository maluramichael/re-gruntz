#include "audio/sound_table.h"

#include <cstdlib>
#include <sstream>

#include "assets/rez_archive.h"

namespace gruntz {
namespace {

bool starts_with(const std::string& s, const char* prefix) {
    const std::string p(prefix);
    return s.size() >= p.size() && s.compare(0, p.size(), p) == 0;
}

std::string area_dir(int area) {
    return "AREA" + std::to_string(area);
}

// Variantenlisten aus Dizgruntled data/GruntVoices.ts und den genannten Controllern (MIT).
const VoiceSet kVoices[] = {
    // SelectGrunt: SELECT_VOICES
    {"VOICES/ACKNOWLEDGE/SELECTGRUNT", {"1J", "1K", "1A", "1B", "1C", "1D", "1E", "1F", "1G", "1H", "1I"}},
    // SelectAngry: ANGRY_SELECT_VOICES
    {"VOICES/ACKNOWLEDGE/SELECTGRUNT", {"2A", "2B", "2C", "2D", "2E", "2G", "2H", "2J"}},
    // SelectFuming: LITERALLY_FUMING_SELECT_VOICES
    {"VOICES/ACKNOWLEDGE/SELECTGRUNT", {"3A", "3B", "3C", "3D"}},
    // GoodCommand: GOOD_COMMAND_VOICES
    {"VOICES/ACKNOWLEDGE/GOODCOMMAND", {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J"}},
    // AttackCommand: ATTACK_COMMAND_VOICES
    {"VOICES/ACKNOWLEDGE/COMMANDATTACK", {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L"}},
    // BadCommand: BAD_COMMAND_VOICES
    {"VOICES/ACKNOWLEDGE/BADCOMMAND", {"E", "F", "G", "H", "I", "J", "K", "A", "B", "C", "D"}},
    // Entrance: ENTRY_VOICES
    {"VOICES/ENTRANCEZ/", {"TWOG",   "ONED",   "TWOH",   "ONEE",   "ONEF",   "ONEG",   "ONEH", "ONEI", "ONEJ",
                           "THREEA", "THREEB", "THREEC", "THREED", "THREEE", "THREEF", "TWOA", "TWOB", "TWOC",
                           "ONEA",   "TWOD",   "ONEA2",  "TWOE",   "ONEB",   "TWOF",   "ONEC"}},
    // Exit: EXIT_VOICES
    {"VOICES/EXITZ/",
     {"ONEE", "THREEA", "THREEB", "THREEC", "THREED", "THREEE", "TWOA", "TWOC", "TWOD", "TWOE", "ONEA", "ONEB", "ONEC",
      "ONED"}},
    // EnemySees: AIController
    {"VOICES/ENEMYDETECT/ENEMYSEES", {"A", "B", "C", "E", "F", "G", "H", "I", "J"}},
    // SecretSwitch: SwitchController
    {"VOICES/SECRETSWITCH/SECRETSWITCH", {"A", "B", "C", "D", "E", "F", "G", "H"}},
    // SecretSpot: WormholeTriggerController
    {"VOICES/SECRETSPOT/SECRETSPOT", {"A", "B", "C", "D", "E", "F", "G"}},
    // DamageTile: SPIKEZ_VOICES
    {"VOICES/DAMAGETILE/DAMAGE", {"A", "B", "C", "D", "F", "G", "I", "J", "K"}},
    // DeathExplode: DeathController
    {"VOICES/DEATHZ/EXPLODE", {"A", "B", "C", "D", "E", "F"}},
    // DeathHole: TileController
    {"VOICES/DEATHZ/HOLE", {"A", "B", "C", "D"}},
    // DeathGoo: GOO_DEATH_VOICES (Dizgruntled führt einige doppelt, das ändert nur die Gewichtung)
    {"VOICES/GRUNTZ/NORMALGRUNT/DEATH",
     {"X", "D", "Y", "E", "Z", "F", "Z1", "G", "Z2", "H", "I", "J", "K", "L", "M", "N", "O", "P",
      "Q", "R", "S", "U", "A", "V", "B",  "W", "C",  "Q", "R", "S", "U", "A", "V", "B", "W", "C"}},
    // DeathKaraoke: KARAOKE_DEATH_VOICES. Dizgruntled (DeathController) nennt VOICES/GRUNTZ/NORMALGRUNT/DEATH/
    // KARAOKE, das gibt es im Archiv nicht; die Dateien liegen unter VOICES/DEATHZ/KARAOKEA..I (belegt).
    {"VOICES/DEATHZ/KARAOKE", {"A", "B", "C", "D", "E", "F", "G", "H", "I"}},
    // BombItem: BOMB_VOICES
    {"VOICES/GRUNTZ/BOMBGRUNT/ITEM", {"A", "B", "C", "D", "E", "F", "G", "H", "I"}},
    // BrickItem: BRICK_VOICES
    {"VOICES/GRUNTZ/BRICKGRUNT/ITEM",
     {"J", "K", "L", "M", "N", "O", "P", "Q", "R", "A", "B", "C", "D", "E", "F", "G", "H", "I"}},
    // GauntletzItem: GAUNTLETZ_VOICES
    {"VOICES/GRUNTZ/GAUNTLETZGRUNT/ITEM",
     {"O", "P", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N"}},
    // GooberItem: GOOBER_VOICES
    {"VOICES/GRUNTZ/GOOBERGRUNT/ITEM",
     {"N1", "N3", "O2", "O3", "P1", "P2", "P3", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "M"}},
    // ShovelItem: SHOVEL_VOICES
    {"VOICES/GRUNTZ/SHOVELGRUNT/ITEM", {"H1", "H2", "I1", "I2", "L",  "M",  "N",  "O",  "D",  "E",
                                        "F1", "F2", "F3", "F4", "F5", "F6", "F7", "G1", "G2", "G3"}},
    // SpyItem: SPY_VOICES
    {"VOICES/GRUNTZ/SPYGRUNT/ITEM", {"L", "M", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K"}},
    // WandItem: WAND_VOICES
    {"VOICES/GRUNTZ/WANDGRUNT/ITEM",
     {"1D", "1D1", "1E",  "1E1", "1F",  "1F1", "2A", "2A2", "2A3", "2B", "2B1", "2C",  "2C1",
      "1A", "2D",  "1A2", "2D1", "1A3", "2E",  "1B", "2E1", "1B1", "2F", "1C",  "2F2", "1C1"}},
    // ToobSplash: TOOB_SPLASH_VOICES
    {"VOICES/GRUNTZ/TOOBGRUNT/ITEM", {"A", "B", "C", "D", "E", "F"}},
    // KingJoy: FortController.kingDance
    {"VOICES/GRUNTZ/WARLORDZGRUNTSP/JOY", {"A", "B1", "B2", "C", "D", "E", "F", "G"}},
    // FortPanic: ATTRIBUTEZ.TXT [SG1088] WARLORDZMULTIPLAYER_PANIC. The group also names V1 to V10, which are not in
    // the
    // archive; the original ends a group at the first missing file (0x0051c420).
    {"VOICES/GRUNTZ/WARLORDZGRUNTMP/PANIC", {"A", "B", "C", "D", "E"}},
};
static_assert(sizeof(kVoices) / sizeof(kVoices[0]) == size_t(Voice::Count), "Stimmtabelle passt nicht zu Voice");

// Gruntz.exe SetSoundIntervals 0x004dc090, checked at every start in 0x0041f950. LEVEL is the folder of the area.
// DEATHZUNFREEZE1A stands there twice, probably meant as 1A and 2A; 2A has no limit in the original.
struct SoundInterval {
    const char* name;
    uint32_t ms;
};
constexpr SoundInterval kSoundIntervals[] = {
    {"GAME/SOUNDZ/PYRAMIDMOVE", 100},
    {"GAME/SOUNDZ/TELEPORTEROPEN", 1000},
    {"GAME/SOUNDZ/TELEPORTERCLOSE", 1000},
    {"GAME/SOUNDZ/TELEPORTERALL", 4000},
    {"GAME/SOUNDZ/BRICKBREAK", 100},
    {"GAME/SOUNDZ/EXPLOSION1", 100},
    {"LEVEL/SOUNDZ/DEATHBRIDGEMOVE", 100},
    {"LEVEL/SOUNDZ/WATERBRIDGEMOVE", 100},
    {"LEVEL/SOUNDZ/ROCKBREAK", 100},
    {"LEVEL/SOUNDZ/LAVAGEYSER", 100},
    {"LEVEL/SOUNDZ/TRAPDOORCLOSE", 100},
    {"LEVEL/SOUNDZ/TRAPDOOROPEN", 100},
    {"LEVEL/SOUNDZ/CANDLEIGNITE", 100},
    {"LEVEL/SOUNDZ/CANDLEUP", 100},
    {"LEVEL/SOUNDZ/CANDLEDOWN", 100},
    {"LEVEL/SOUNDZ/GOLFBALLAIR2", 250},
    {"LEVEL/SOUNDZ/GOLFBALLHOLE", 250},
    {"LEVEL/SOUNDZ/GOLFBALLSINK", 250},
    {"LEVEL/SOUNDZ/OUTLETHAZARD", 100},
    {"LEVEL/SOUNDZ/CLOUDHAZARDMOVE", 10000},
    {"LEVEL/SOUNDZ/CLOUDHAZARDKILL", 3000},
    {"LEVEL/SOUNDZ/PLANEHAZARDFLY", 5000},
    {"GRUNTZ/SOUNDZ/DEATHZ/DEATHZFREEZE1A", 100},
    {"GRUNTZ/SOUNDZ/DEATHZ/DEATHZFREEZE2A", 100},
    {"GRUNTZ/SOUNDZ/DEATHZ/DEATHZUNFREEZE1A", 100},
    {"GRUNTZ/SOUNDZ/DEATHZ/RESSURECT", 100},
    {"GRUNTZ/SOUNDZ/DEATHZ/DEATHZSQUASH1A", 100},
    {"GRUNTZ/SOUNDZ/DEATHZ/DEATHZELECTROCUTE1A", 1000},
    {"GRUNTZ/SOUNDZ/NERFGUNGRUNT/NERFGUNZGRUNTP1AS1", 1000},
    {"GRUNTZ/SOUNDZ/GUNHATGRUNT/GUNHATGRUNTP1AS1", 1000},
    {"GRUNTZ/SOUNDZ/WELDERGRUNT/WELDERZGRUNTP1AS1", 1000},
};

}  // namespace

LevelMusic level_music(int area, int level) {
    const std::string dir = area_dir(area) + "/MIDIZ/";
    // FUN_004da230 der Exe: bei einem Questz-Level aus dem Menü (level + 1) % 2.
    const char* parity = (level % 2) ? "0" : "1";
    return {dir + "INTRO" + parity + ".XMI", dir + "AMBIENT" + parity + ".XMI"};
}

LevelMusic level_music_for_path(const std::string& wwd_path) {
    const std::string p = normalize_rez_path(wwd_path);
    // TRAINING1 bis 4 laufen im Original als Level 37 bis 40 (Befehlstabelle bei 0x486210).
    const size_t a = p.find("AREA"), l = p.find("/LEVEL"), t = p.find("/TRAINING");
    if (a == std::string::npos || (l == std::string::npos && t == std::string::npos)) return {};
    const int area = std::atoi(p.c_str() + a + 4);
    const int number = l != std::string::npos ? std::atoi(p.c_str() + l + 6) : std::atoi(p.c_str() + t + 9);
    const int level = l != std::string::npos || number < 1 ? number : 36 + number;
    if (area < 1 || level < 1) return {};
    return level_music(area, level);
}

const VoiceSet& voice_set(Voice v) {
    return kVoices[size_t(v) < size_t(Voice::Count) ? size_t(v) : 0];
}

std::string voice_path(Voice v, uint32_t pick) {
    const VoiceSet& s = voice_set(v);
    return std::string(s.prefix) + s.variants[pick % s.variants.size()];
}

std::string pickup_voice_path(const std::string& name, uint32_t pick) {
    return "VOICES/PICKUPZ/" + name + "PICKUP" + ((pick % 2) ? "B" : "A");
}

std::string megaphone_voice_path(const std::string& name, uint32_t pick) {
    return "VOICES/MEGAPHONEZ/" + name + "PHONEZ" + ((pick % 2) ? "B" : "A");
}

std::string area_trigger_voice_path(int group, int variant) {
    static const char* const groups[] = {"CONFUSED", "SCARED", "TIMING"};
    if (group < 0 || group > 2 || variant < 0 || variant > 25) return {};
    return std::string("VOICES/AREATRIGGER/") + groups[group] + char('A' + variant);
}

std::string death_sound_path(const std::string& kind, uint32_t pick) {
    const std::string base = "GRUNTZ/SOUNDZ/DEATHZ/DEATHZ";
    if (kind == "HOLE") return base + "HOLEZ1" + ((pick % 2) ? "B" : "A");
    if (kind == "SINK") return base + "SINK1" + char('A' + pick % 3);
    static const char* const single[] = {"EXPLODE", "MELT", "FALL", "SQUASH", "BURN", "SHATTER", "ELECTROCUTE"};
    for (const char* k : single)
        if (kind == k) return base + k + "1A";
    return {};
}

std::string area_sound_path(int area, const std::string& name) {
    return area_dir(area) + "/SOUNDZ/" + name;
}

std::string static_hazard_sound_path(int area) {
    // Dizgruntled data/AreaInfo.ts staticHazardSound; Gebiete 1, 2, 6 und 7 haben keins.
    switch (area) {
        case 3:
        case 8:
            return area_sound_path(area, "LAVAGEYSER");
        case 4:
            return area_sound_path(area, "CANDLEUP");
        case 5:
            return area_sound_path(area, "TRAPDOOROPEN");
        default:
            return {};
    }
}

std::string ambient_sound_path(int area, const std::string& wwd_sound) {
    std::string s = normalize_rez_path(wwd_sound);
    if (starts_with(s, "LEVEL_")) s = s.substr(6);
    if (!starts_with(s, "AMBIENT_")) return {};
    s = s.substr(8);
    // "AREA6LOOP" (LEVEL24): unter diesem Namen liegt nichts im Archiv, das Original bleibt still (siehe
    // sound_table.h).
    if (starts_with(s, "AREA") && s.size() > 4 && s.compare(s.size() - 4, 4, "LOOP") == 0) return {};
    return area_dir(area) + "/SOUNDZ/AMBIENT/" + s;
}

float ambient_volume(int damage) {
    return float(damage) / 100.0f * 0.2f;
}

std::vector<std::string> animation_event_sounds(const std::string& event, int area) {
    std::vector<std::string> out;
    std::istringstream words(event);
    std::string w;
    while (words >> w) {
        std::string rest, dir;
        if (starts_with(w, "GAME_")) {
            dir = "GAME/SOUNDZ/";
            rest = w.substr(5);
        } else if (starts_with(w, "LEVEL_")) {
            dir = area_dir(area) + "/SOUNDZ/";
            rest = w.substr(6);
        } else if (starts_with(w, "GRUNTZ_")) {
            dir = "GRUNTZ/SOUNDZ/";
            rest = w.substr(7);
        } else {
            continue;
        }
        for (char& c : rest)
            if (c == '_') c = '/';
        out.push_back(normalize_rez_path(dir + rest));
    }
    return out;
}

uint32_t sound_min_interval_ms(const std::string& path) {
    const size_t slash = path.find('/'), dot = path.rfind('.');
    if (slash == std::string::npos) return 0;
    const std::string folder = starts_with(path, "AREA") ? "LEVEL" : path.substr(0, slash);
    const std::string name = folder + path.substr(slash, dot == std::string::npos ? dot : dot - slash);
    for (const SoundInterval& s : kSoundIntervals)
        if (name == s.name) return s.ms;
    return 0;
}

}  // namespace gruntz
