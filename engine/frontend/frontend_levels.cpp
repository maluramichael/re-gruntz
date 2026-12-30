// Paths and names of the levels, and the lists of own levels and Battlez maps.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <exception>

#include "assets/rez_archive.h"
#include "assets/world.h"
#include "core/file.h"
#include "core/log.h"
#include "frontend/button.h"
#include "frontend/frontend.h"

namespace gruntz {

namespace {

// Texte in Gruntz.exe (Stringtabelle).
constexpr uint32_t kTextLevel1 = 33143, kTextTraining1 = 33175;

// Levelnamen, wie das Spiel sie zeigt. Die WWD-Köpfe tragen nur "Gruntz - Level Set n"; die Namen stehen in der
// Stringtabelle von Gruntz.exe (33143 bis 33174 Level 1 bis 32, 33175 bis 33178 Training). Diese Liste ist nur der
// Ersatz ohne Exe: Dizgruntled client/src/ui/Menu.tsx (MIT), Reihenfolge Training 1 bis 4, dann Level 1 bis 32.
const char* const kLevelNames[36] = {
    "Basic Controlz",
    "Toolz and Toyz",
    "Combat Exercisez",
    "Pyramidz, Bridgez, and Switchez",
    "The giant rock",
    "Holy shovelz!",
    "Gruntz, start your enginez",
    "I get by with a little help from my friendz",
    "Spyz like us",
    "Brick layerz have all the fun",
    "The Grunt that was left behind",
    "I want a rock right now!",
    "Toobin it",
    "La la la la la bomba",
    "Now who put that warpstone piece there?!",
    "Guardz!  There's a thief on the premisez!",
    "Just wing it",
    "Candlez and cupcakez and bombz, oh my!",
    "You take the high road and I'll take the low",
    "The intersection",
    "Swordz akimbo",
    "I've always wanted to be a welder",
    "Back from the dead and into the pool",
    "Keep your eye on the ball",
    "You should never play near electrical outletz!",
    "Pay no attention to the grunt with the shield",
    "The big split up",
    "With four Gruntz, you can take on the world!",
    "Come back with a friend",
    "Save that squeak toy!",
    "Golf anyone?",
    "Where's my buddy?",
    "Use those sponge gunz!",
    "Would you like some holez to go with that?",
    "Could someone get those purple switchez for me?",
    "The final battle",
};

// Index in kLevelNames aus dem Pfad (TRAININGn -> n - 1, LEVELn -> n + 3), sonst -1.
int level_name_index(const std::string& normalized) {
    const size_t slash = normalized.find_last_of('/');
    const std::string file = normalized.substr(slash == std::string::npos ? 0 : slash + 1);
    auto number = [&](const char* prefix) {
        const size_t n = std::char_traits<char>::length(prefix);
        if (file.compare(0, n, prefix) != 0) return -1;
        int v = 0;
        for (size_t i = n; i < file.size() && file[i] >= '0' && file[i] <= '9'; ++i) v = v * 10 + (file[i] - '0');
        return v;
    };
    const int t = number("TRAINING");
    if (t >= 1 && t <= 4) return t - 1;
    const int l = number("LEVEL");
    if (l >= 1 && l <= 32) return l + 3;
    return -1;
}

}  // namespace

std::string Frontend::level_path(int area, int stage) {
    // Belegt an den Verzeichnissen: AREA1/WORLDZ/TRAINING1..4, AREAn/WORLDZ/LEVEL(4n-3)..LEVEL(4n).
    if (area == 0) return "AREA1/WORLDZ/TRAINING" + std::to_string(stage) + ".WWD";
    return "AREA" + std::to_string(area) + "/WORLDZ/LEVEL" + std::to_string((area - 1) * 4 + stage) + ".WWD";
}

std::string Frontend::level_name(const std::string& path) {
    const std::string key = normalize_rez_path(path);
    auto it = level_names_.find(key);
    if (it != level_names_.end()) return it->second;
    std::string name;
    const int index = level_name_index(key);
    if (index >= 0) {
        // kLevelNames: erst Training 1 bis 4, dann Level 1 bis 32.
        name = exe_text(index < 4 ? kTextTraining1 + uint32_t(index) : kTextLevel1 + uint32_t(index - 4));
        if (name.empty()) name = kLevelNames[index];
        level_names_[key] = name;
        return name;
    }
    try {
        if (data_.find(key)) name = WwdLevel::decode(data_.load(key)).name;
    } catch (const std::exception& ex) {
        log_line("Frontend: Levelname nicht lesbar: %s (%s)", key.c_str(), ex.what());
    }
    if (name.empty()) {
        const size_t slash = key.find_last_of('/');
        name = key.substr(slash == std::string::npos ? 0 : slash + 1);
        if (name.size() > 4) name.resize(name.size() - 4);
    }
    level_names_[key] = name;
    return name;
}

void Frontend::scan_custom_levels() {
    custom_paths_.clear();
    custom_areas_.clear();
    if (custom_dir_.empty()) return;
    for (const std::string& name : list_files(custom_dir_, "*.wwd")) {
        const std::string path = path_join(custom_dir_, name);
        try {
            const std::vector<uint8_t> bytes = read_file(path);
            const WwdLevel w = WwdLevel::decode(ByteView{bytes.data(), bytes.size()});
            if (w.name.find("Battlez") != std::string::npos) continue;
            int area = 1;
            const std::string set = normalize_rez_path(w.image_sets[0]);
            if (set.compare(0, 4, "AREA") == 0 && set.size() > 4 && set[4] >= '1' && set[4] <= '8') area = set[4] - '0';
            custom_paths_.push_back(path);
            custom_areas_.push_back(area);
        } catch (const std::exception& ex) {
            log_line("Frontend: eigenes Level nicht lesbar: %s (%s)", path.c_str(), ex.what());
        }
        if (int(custom_paths_.size()) >= kCustomMax) break;
    }
}

void Frontend::scan_battlez_levels() {
    scan_maps(data_, "GAME/BATTLEZ", battlez_paths_, battlez_areas_);
}

const std::vector<std::string>& Frontend::net_maps() {
    // The maps of the archives alone: the other machine does not have the mods.
    if (net_maps_.empty()) scan_maps(data_.without_mods(), "GAME/MULTI", net_maps_, net_map_areas_);
    return net_maps_;
}

void Frontend::scan_maps(const GameData& data, const char* dir, std::vector<std::string>& paths,
                         std::vector<int>& areas) {
    // Die Übungskarte zuerst, dann nach der Zahl im Kopf ("Gruntz - Battlez n"); GAME/MULTI hat dieselben Karten.
    struct Entry {
        int order;
        std::string path;
        int area;
    };
    std::vector<Entry> found;
    paths.clear();
    areas.clear();
    for (const RezEntry* e : data.list(dir)) {
        if (e->path.size() < 4 || e->path.compare(e->path.size() - 4, 4, ".WWD") != 0) continue;
        try {
            const ByteView bytes = data.data(*e);
            const WwdLevel w = WwdLevel::decode(bytes);
            int n = 0;
            const size_t at = w.name.find("Battlez");
            if (at != std::string::npos) n = std::atoi(w.name.c_str() + at + 7);
            const bool training = e->path.find("/TRAINING.") != std::string::npos;
            int area = 1;
            const std::string set = normalize_rez_path(w.image_sets[0]);
            if (set.compare(0, 4, "AREA") == 0 && set.size() > 4 && set[4] >= '1' && set[4] <= '8') area = set[4] - '0';
            found.push_back(Entry{training ? 0 : n + 1, e->path, area});
        } catch (const std::exception& ex) {
            log_line("Frontend: Battlez-Karte nicht lesbar: %s (%s)", e->path.c_str(), ex.what());
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const Entry& a, const Entry& b) { return a.order < b.order; });
    for (const Entry& f : found) {
        paths.push_back(f.path);
        areas.push_back(f.area);
    }
}

}  // namespace gruntz
