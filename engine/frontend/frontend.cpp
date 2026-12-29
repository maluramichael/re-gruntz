#include "frontend/frontend.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>

#include "assets/exe_strings.h"
#include "assets/rez_archive.h"
#include "assets/world.h"
#include "core/file.h"
#include "core/game_options.h"
#include "core/log.h"
#include "frontend/button.h"
#include "frontend/pcx.h"
#include "scene/sprite_cache.h"

// Menüaufbau: Die Bilder unter STATEZ/MENU/IMAGEZ sind belegt (je Seite ein Bildersatz TITLE und je Knopf ein
// Bildersatz mit FRAME001 = normal, FRAME002 = hervorgehoben, FRAME003 = gesperrt, gesichtet als PNG,
// docs/module-frontend.md). Reihenfolge und Lage der Knöpfe sind für Hauptmenü, Einzelspieler, Questz, Gebiet und
// Mehrspieler an Aufnahmen des Originals gemessen (Karte 3465), ebenso Ladebildschirm und Versionsangabe. Vermutet
// sind der Hintergrund (abgedunkeltes Titelbild wie im Unity-Nachbau gruntz-unityverse, MainMenu.unity mit
// MenuBackground_01 = TITLE1), die Münze als Zeiger neben dem gewählten Knopf, Zeiten und die Zuordnung der Töne.

namespace gruntz {

namespace {
constexpr bool kEnabled = true;  // add_button, add_text_button: Eintrag wählbar

constexpr int kTitleMs = 5000;  // Wechsel der Titelbilder (vermutet)
// Lage der Überschrift und Abstände der Knöpfe (an fünf Seiten des Originals pixelgenau gemessen): Überschrift bei
// y 8, erster Knopf 20 darunter, danach je 10 Abstand; Höhen zählen auf gerade Zahlen abgerundet.
constexpr int kTitleTop = 8, kTitleGap = 20, kButtonGap = 10;
// Texte in Gruntz.exe (Stringtabelle).
constexpr uint32_t kTextContinue = 33064, kTextLevel1 = 33143, kTextTraining1 = 33175, kTextLoading = 33179,
                   kTextBattlez = 33182, kTextCustom = 33184, kTextTrainingStage1 = 33186, kTextArea1 = 33198;
constexpr int kBootyLockMs = 500;       // Bootybildschirm nimmt erst danach Klicks an (vermutet)
constexpr int kCreditsSpeed = 40;       // Abspann in Pixel je Sekunde (vermutet)
constexpr int kBackgroundPercent = 35;  // Helligkeit des Titelbilds hinter dem Menü (vermutet)
constexpr int kTextWidth = 600;         // größte Zeilenbreite für Namen und Abspann

const char kMenuImages[] = "STATEZ/MENU/IMAGEZ";
const char kSoundSelect[] = "STATEZ/MENU/SOUNDZ/SELECT.WAV";
const char kSoundActivate[] = "STATEZ/MENU/SOUNDZ/ACTIVATE.WAV";
const char kCursorSet[] = "STATEZ/MENU/IMAGEZ/CURSOR";
const char kLoadingBar[] = "GAME/IMAGEZ/LOADINGBAR";

uint32_t scale_color(uint32_t c, int percent) {
    const uint32_t r = ((c >> 16) & 0xff) * uint32_t(percent) / 100;
    const uint32_t g = ((c >> 8) & 0xff) * uint32_t(percent) / 100;
    const uint32_t b = (c & 0xff) * uint32_t(percent) / 100;
    return (r << 16) | (g << 8) | b;
}

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string format_time(int ms) {
    const int s = (std::max)(0, ms) / 1000;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
    return buf;
}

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

// Levelnummer aus "AREAn/WORLDZ/LEVELk.WWD" -> k, 0 bei Training oder fremden Pfaden.
int level_number(const std::string& path) {
    const std::string p = normalize_rez_path(path);
    const size_t at = p.rfind("/LEVEL");
    return at == std::string::npos ? 0 : std::atoi(p.c_str() + at + 6);
}

// Alles gefunden: Münzen, Secretz und der WARP-Buchstabe des Levels (Bedingung für "Perfect" vermutet).
bool perfect_run(const BootyStats& s) {
    return s.coins >= s.coins_total && s.secrets >= s.secrets_total && int(s.letters.size()) >= s.letters_total;
}

// Gebiet aus einem Levelpfad: "AREA3/..." -> 3, Trainingslevel -> 0.
int area_of(const std::string& path) {
    const std::string p = normalize_rez_path(path);
    if (p.find("/TRAINING") != std::string::npos) return 0;
    if (p.compare(0, 4, "AREA") == 0 && p.size() > 4 && p[4] >= '1' && p[4] <= '8') return p[4] - '0';
    return 1;
}
}  // namespace

Frontend::Frontend(const GameData& data, SpriteCache& sprites) : data_(data), sprites_(sprites) {
    // Schriften neben GRUNTZ.REZ (sie liegen nicht im Archiv).
    const std::string dir = data_.folder();
    auto load_font = [&](const char* name) -> std::unique_ptr<BitmapFont> {
        try {
            return std::make_unique<BitmapFont>(BitmapFont::load(path_join(dir, name)));
        } catch (const std::exception& ex) {
            log_line("Frontend: Schrift fehlt (%s)", ex.what());
            return nullptr;
        }
    };
    font_large_ = load_font("LARGE.FNT");
    font_medium_ = load_font("MEDIUM.FNT");
    font_small_ = load_font("SMALL.FNT");
    font_tiny_ = load_font("TINY.FNT");
    exe_ = read_game_exe(dir);
    uint16_t ver[4] = {};
    if (exe_file_version(exe_, ver))
        version_ = "Gruntz v" + std::to_string(ver[0]) + "." + std::to_string(ver[1]) + std::to_string(ver[2]);

    if (const RezEntry* e = data_.find("STATEZ/MENU/ANIZ/CURSOR.ANI")) {
        try {
            cursor_anim_ = Animation::decode(data_.data(*e));
        } catch (const std::exception& ex) {
            log_line("Frontend: CURSOR.ANI nicht lesbar (%s)", ex.what());
        }
    }

    // Titelbilder TITLE1.PCX bis TITLEn.PCX in Zahlenfolge (das Archiv listet sie unsortiert).
    for (int i = 1; i < 100; ++i) {
        const std::string p = "STATEZ/ATTRACT/SCREENZ/TITLE" + std::to_string(i) + ".PCX";
        if (data_.find(p)) title_screens_.push_back(p);
    }

    // Abspann: Zeilen ohne Einrückung sind Überschriften, eingerückte sind Namen (gesehen in CREDITZ.TXT).
    if (const RezEntry* e = data_.find("STATEZ/CREDITZ/CREDITZ.TXT")) {
        const ByteView v = data_.data(*e);
        std::string text(reinterpret_cast<const char*>(v.data), v.size), line;
        text += '\n';
        for (char c : text) {
            if (c != '\n') {
                line += c;
                continue;
            }
            CreditLine l;
            l.text = trim(line);
            l.heading = !line.empty() && line[0] != ' ' && line[0] != '\t';
            credit_lines_.push_back(l);
            line.clear();
        }
    }
    enter_attract();
}

Frontend::~Frontend() = default;

std::string Frontend::exe_text(uint32_t id) const {
    return game_text(data_, exe_, id);
}

void Frontend::open_over_level(bool help) {
    over_level_ = true;
    input_armed_ = false;  // der Klick, der die Seite geöffnet hat, löst auf ihr nichts aus
    if (help) {
        state_ = State::Help;
        time_ms_ = 0;
        buttons_.clear();
    } else {
        enter_page(Page::Options);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Zustände

void Frontend::enter_attract() {
    state_ = State::Attract;
    time_ms_ = 0;
    title_index_ = 0;
    buttons_.clear();
    hover_ = pressed_ = -1;
}

void Frontend::enter_page(Page p, int area) {
    if (p != Page::Options) over_level_ = false;
    state_ = State::Menu;
    page_ = p;
    if (p == Page::Area) area_ = area;
    time_ms_ = 0;
    hover_ = pressed_ = -1;
    last_mouse_x_ = last_mouse_y_ = -100000;
    layout_page();
}

void Frontend::enter_loading(const std::string& level_path, int area) {
    state_ = State::Loading;
    custom_started_ = !data_.find(level_path);  // Datei von der Platte: eigenes Level
    battlez_started_ = false;
    for (const std::string& b : battlez_paths_) battlez_started_ |= b == level_path;
    area_ = area;
    loading_path_ = level_path;
    loading_reported_ = false;
    time_ms_ = 0;
    buttons_.clear();
    hover_ = pressed_ = -1;
}

void Frontend::show_booty(const BootyStats& stats) {
    booty_ = stats;
    if (booty_.level_name.empty()) booty_.level_name = level_name(stats.level_path);
    state_ = State::Booty;
    area_ = area_of(stats.level_path);
    time_ms_ = 0;
    buttons_.clear();
    hover_ = pressed_ = -1;
    const bool perfect = perfect_run(stats);
    sound(perfect ? "STATEZ/BOOTY/SOUNDZ/PERFECT.WAV" : "STATEZ/BOOTY/SOUNDZ/FANFARE.WAV");
}

bool Frontend::level_won(const std::string& level_path) {
    if (!data_.find(level_path)) return false;  // eigene Level von der Platte schalten nichts frei
    const int n = level_number(level_path);
    if (n < 1 || n + 1 <= unlocked_ || n >= kLevelCount) return false;
    quick_ = unlocked_ = n + 1;
    return true;
}

void Frontend::show_menu() {
    if (custom_started_)
        enter_page(Page::Custom);
    else if (battlez_started_)
        enter_page(Page::Battlez);
    else if (!loading_path_.empty() || !booty_.level_path.empty())
        enter_page(Page::Area, area_);
    else
        enter_page(Page::Main);
}

bool Frontend::jump_to(const std::string& target) {
    if (target == "attract")
        enter_attract();
    else if (target == "main")
        enter_page(Page::Main);
    else if (target == "single")
        enter_page(Page::SinglePlayer);
    else if (target == "questz")
        enter_page(Page::Questz);
    else if (target == "training")
        enter_page(Page::Area, 0);
    else if (target.size() == 5 && target.compare(0, 4, "area") == 0 && target[4] >= '1' && target[4] <= '8')
        enter_page(Page::Area, target[4] - '0');
    else if (target == "multi")
        enter_page(Page::Multiplayer);
    else if (target == "moviez")
        enter_page(Page::Moviez);
    else if (target == "options")
        enter_page(Page::Options);
    else if (target == "custom")
        enter_page(Page::Custom);
    else if (target == "battlez")
        enter_page(Page::Battlez);
    else if (target == "host") {
        focus_ = "NAME";
        enter_page(Page::NetHost);
    } else if (target == "join") {
        focus_ = "ADDRESS";
        enter_page(Page::NetJoin);
    } else if (target == "battlesetup") {
        scan_battlez_levels();
        if (battlez_paths_.size() < 2) return false;
        battle_pending_ = battlez_paths_[1];
        battle_pending_area_ = battlez_areas_[1];
        enter_page(Page::BattleSetup);
    } else if (target == "help") {
        state_ = State::Help;
        time_ms_ = 0;
        buttons_.clear();
    } else if (target == "credits") {
        state_ = State::Credits;
        time_ms_ = 0;
        buttons_.clear();
    } else if (target == "loading")
        enter_loading(level_path(1, 1), 1);
    else if (target == "booty") {
        // Vorführwerte, keine Spielergebnisse.
        BootyStats demo;
        demo.level_path = level_path(1, 1);
        demo.time_ms = 4 * 60 * 1000 + 17 * 1000;
        demo.coins = demo.coins_total = 20;
        demo.secrets = 1;
        demo.secrets_total = 2;
        demo.letters = "A";
        demo.letters_total = 1;
        demo.stage = 3;
        demo.warp_letters = "WA";
        demo.deaths = 3;
        demo.survivors = 2;
        demo.tools = 5;
        demo.toys = 1;
        demo.powerups = 2;
        show_booty(demo);
    } else
        return false;
    return true;
}

std::vector<std::string> Frontend::take_sounds() {
    std::vector<std::string> out;
    out.swap(sounds_);
    return out;
}

std::string Frontend::music() const {
    switch (state_) {
        case State::Attract:
            return "STATEZ/ATTRACT/SOUNDZ/TITLE.WAV";
        case State::Menu:
        case State::Help:
            return "STATEZ/MENU/SOUNDZ/MENU.WAV";
        case State::Credits:
            return "STATEZ/CREDITZ/MIDIZ/PLAY.XMI";
        case State::Booty:
            return "STATEZ/BOOTY/SOUNDZ/LOOP.WAV";  // Dizgruntled FortController.ts spielt LOOP am Levelende
        case State::Loading:
            break;
    }
    return "";
}

// ---------------------------------------------------------------------------------------------------------------
// Seiten und Knöpfe

std::string Frontend::page_dir() const {
    const char* name = nullptr;
    switch (page_) {
        case Page::Main:
            name = "MAINMENU";
            break;
        case Page::SinglePlayer:
            name = "SINGLEPLAYER";
            break;
        case Page::Questz:
            name = "QUESTZ";
            break;
        case Page::Area:
            name = "AREAS";
            break;
        case Page::Multiplayer:
            name = "MULTIPLAYER";
            break;
        case Page::Moviez:
            name = "MOVIEZ";
            break;
        case Page::Options:
            name = "MAINMENU";
            break;
        case Page::Custom:
            name = "SINGLEPLAYER";
            break;
        case Page::Battlez:
            name = "SINGLEPLAYER";
            break;
        case Page::BattleSetup:
            name = "SINGLEPLAYER";
            break;
        case Page::NetHost:
        case Page::NetJoin:
        case Page::NetLobby:
            name = "MULTIPLAYER";
            break;
    }
    return std::string(kMenuImages) + "/" + name;
}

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

void Frontend::add_text_button(const std::string& id, const std::string& text, bool enabled) {
    if (!font_medium_) return;
    Button b;
    b.id = id;
    b.text = text;
    b.enabled = enabled;
    b.r.w = font_medium_->text_width(text);
    b.r.h = font_medium_->height();
    buttons_.push_back(b);
}

std::string Frontend::title_dir() const {
    // Seiten ohne eigenen Titel: das Knopfbild, das zu ihnen führt (eigene Wahl).
    if (page_ == Page::Options) return std::string(kMenuImages) + "/MAINMENU/OPTIONZ";
    if (page_ == Page::Custom) return std::string(kMenuImages) + "/SINGLEPLAYER/CUSTOMLEVELZ";
    if (page_ == Page::Battlez || page_ == Page::BattleSetup) return std::string(kMenuImages) + "/SINGLEPLAYER/BATTLEZ";
    if (page_ == Page::NetHost || (page_ == Page::NetLobby && lobby_.host))
        return std::string(kMenuImages) + "/MULTIPLAYER/HOST";
    if (page_ == Page::NetJoin || page_ == Page::NetLobby) return std::string(kMenuImages) + "/MULTIPLAYER/JOIN";
    if (page_ == Page::Area)
        return page_dir() + "/" +
               (area_ == 0 ? std::string("TRAININGTITLE") : "AREA" + std::to_string(area_) + "TITLE");
    return page_dir() + "/TITLE";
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

void Frontend::set_net_lobby(const NetLobbyView& v) {
    if (state_ != State::Menu || page_ != Page::NetLobby) {
        lobby_ = v;
        enter_page(Page::NetLobby);
    } else if (!(lobby_ == v)) {
        lobby_ = v;
        layout_page();
    }
}

void Frontend::show_multiplayer(const std::string& message) {
    net_message_ = message;
    over_level_ = false;
    input_armed_ = false;
    enter_page(Page::Multiplayer);
}

void Frontend::show_join(const std::string& message) {
    net_message_ = message;
    input_armed_ = false;
    focus_ = "ADDRESS";
    enter_page(Page::NetJoin);
}

std::vector<std::string> Frontend::net_status_lines() const {
    const std::string& status = page_ == Page::NetLobby                          ? lobby_.info
                                : page_ == Page::NetJoin && net_message_.empty() ? net_games_.info
                                                                                 : net_message_;
    if (!font_small_ || status.empty()) return {};
    return wrap_text(*font_small_, status, kTextWidth);
}

void Frontend::type_text(const std::string& typed, bool backspace) {
    net_message_.clear();
    const bool address = focus_ == "ADDRESS";
    std::string& field = address ? net_address_ : net_name_;
    const size_t max = address ? 64 : 16;
    if (backspace && !field.empty()) field.pop_back();
    for (const char c : typed) {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (field.size() < max && (letter || c == '.' || c == '-' || (address ? c == ':' : c == ' '))) field += c;
    }
    layout_page();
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

void Frontend::add_button(const std::string& id, bool enabled, const std::string& dir) {
    Button b;
    b.id = id;
    b.dir = dir.empty() ? page_dir() + "/" + id : dir;
    b.enabled = enabled;
    const Sprite* s = sprites_.frame(b.dir, 1);
    if (!s) {
        log_line("Frontend: Knopfbild fehlt: %s", b.dir.c_str());
        return;
    }
    b.r.w = s->width;
    b.r.h = s->height;
    buttons_.push_back(b);
}

void Frontend::layout_page() {
    buttons_.clear();
    // Reihenfolge der Einträge vermutet; gesperrt ist, was die Engine noch nicht kann.
    switch (page_) {
        case Page::Main:
            add_button("SINGLEPLAYER", kEnabled);
            add_button("MULTIPLAYER", kEnabled);
            add_button("OPTIONZ", kEnabled);
            add_button("MOVIEZ", kEnabled);
            add_button("HELP", kEnabled);
            add_button("QUIT", kEnabled);
            break;
        case Page::SinglePlayer:
            add_button("QUICKSTART", kEnabled);
            add_button("QUESTZ", kEnabled);
            scan_battlez_levels();
            add_button("BATTLEZ", !battlez_paths_.empty());
            add_button("LOADGAME", can_load_);
            add_button("CUSTOMLEVELZ", kEnabled);
            add_button("BACK", kEnabled);
            break;
        case Page::Questz:
            add_button("TRAINING", kEnabled);
            for (int a = 1; a <= 8; ++a) add_button("AREA" + std::to_string(a), (a - 1) * 4 + 1 <= unlocked_);
            add_button("BACK", kEnabled);
            break;
        case Page::Area:
            for (int s = 1; s <= 4; ++s)
                add_button("STAGE" + std::to_string(s), data_.find(level_path(area_, s)) != nullptr &&
                                                            (area_ == 0 || (area_ - 1) * 4 + s <= unlocked_));
            add_button("BACK", kEnabled);
            break;
        case Page::Multiplayer:
            add_button("HOST", !net_maps().empty());
            add_button("JOIN", !net_maps().empty());
            add_button("BACK", kEnabled);
            break;
        case Page::NetHost: {
            add_text_button("NAME", "NAME: " + net_name_, kEnabled);
            for (size_t i = 0; i < net_maps().size(); ++i) {
                std::string name = net_maps_[i].substr(net_maps_[i].find_last_of('/') + 1);
                if (name.size() > 4) name.resize(name.size() - 4);
                add_text_button("HOSTMAP" + std::to_string(i + 1), name, true);
            }
            add_button("BACK", kEnabled);
            break;
        }
        case Page::NetJoin:
            layout_join();
            break;
        case Page::NetLobby:
            if (!lobby_.connecting) {
                add_text_button("MAP", "MAP: " + lobby_.map, lobby_.host);
                for (int i = 0; i < 4; ++i)
                    add_text_button("SEAT" + std::to_string(i + 1), std::to_string(i + 1) + ": " + lobby_.seats[i],
                                    lobby_.host && i > 0);
                add_text_button("MAXGRUNTZ", "MAX GRUNTZ: " + std::to_string(lobby_.max_gruntz), lobby_.host);
                if (lobby_.host) add_text_button("START", "START", lobby_.can_start);
            }
            add_button("BACK", kEnabled);
            break;
        case Page::Moviez:
            add_button("INTRO", movies_);
            add_button("FINAL", movies_ && final_unlocked_);
            add_button("LOGO", movies_);
            add_button("CREDITZ", kEnabled);
            add_button("BACK", kEnabled);
            break;
        case Page::Options:
            layout_options();
            return;
        case Page::BattleSetup: {
            static const char* const kLevels[4] = {"NONE", "EASY", "NORMAL", "DIFFICULT"};
            for (int i = 0; i < 3; ++i)
                add_text_button("OPPONENT" + std::to_string(i + 1),
                                "OPPONENT " + std::to_string(i + 1) + ": " + kLevels[options_.battle_opponent[i]],
                                true);
            add_text_button("MAXGRUNTZ", "MAX GRUNTZ: " + std::to_string(options_.battle_max_gruntz), true);
            // Mindestens ein Gegner (der OK-Knopf des Dialogs ist sonst gesperrt).
            add_text_button(
                "START", "START",
                options_.battle_opponent[0] + options_.battle_opponent[1] + options_.battle_opponent[2] > 0);
            add_button("BACK", true, std::string(kMenuImages) + "/SINGLEPLAYER/BACK");
            break;
        }
        case Page::Battlez: {
            scan_battlez_levels();
            for (size_t i = 0; i < battlez_paths_.size(); ++i) {
                std::string name = battlez_paths_[i].substr(battlez_paths_[i].find_last_of('/') + 1);
                if (name.size() > 4) name.resize(name.size() - 4);
                add_text_button("BATTLE" + std::to_string(i + 1), name, true);
            }
            add_button("BACK", true, std::string(kMenuImages) + "/SINGLEPLAYER/BACK");
            break;
        }
        case Page::Custom: {
            scan_custom_levels();
            for (size_t i = 0; i < custom_paths_.size(); ++i) {
                std::string name = custom_paths_[i].substr(custom_paths_[i].find_last_of("/\\") + 1);
                if (name.size() > 4) name.resize(name.size() - 4);
                add_text_button("CUSTOM" + std::to_string(i + 1), name, true);
            }
            add_button("BACK", true, std::string(kMenuImages) + "/SINGLEPLAYER/BACK");
            break;
        }
    }

    const int count = int(buttons_.size());
    if (hover_ >= count) hover_ = -1;
    if (pressed_ >= count) pressed_ = -1;

    const Sprite* t = sprites_.frame(title_dir(), 1);
    title_rect_ = Rect{};
    const bool net_page = page_ == Page::NetHost || page_ == Page::NetJoin || page_ == Page::NetLobby;
    // Seiten des Originals: feste Abstände ab der Überschrift.
    if (page_ != Page::Custom && page_ != Page::Battlez && page_ != Page::BattleSetup && !net_page) {
        if (t) title_rect_ = Rect{(kScreenW - t->width) / 2, kTitleTop, t->width, t->height};
        int y = kTitleTop + title_rect_.h / 2 * 2 + kTitleGap;
        for (Button& b : buttons_) {
            b.r.x = (kScreenW - b.r.w) / 2;
            b.r.y = y;
            y += b.r.h / 2 * 2 + kButtonGap;
        }
        return;
    }
    // Eigene Seiten (das Original nutzte Dialoge): Überschrift oben, Knöpfe als Spalte mittig im freien Raum.
    const int margin = 16;
    if (t) title_rect_ = Rect{(kScreenW - t->width) / 2, margin, t->width, t->height};
    if (page_ == Page::NetJoin) return;  // layout_join has placed everything
    const int top = title_rect_.y + title_rect_.h + margin;
    // Netzseiten: unten eine Statuszeile, for the host two.
    const int bottom = kScreenH - (page_ == Page::NetLobby && lobby_.host ? 58 : net_page ? 36 : 16);
    int total = 0;
    for (const Button& b : buttons_) total += b.r.h;
    const int n = int(buttons_.size());
    // Knopfbilder haben Schattenränder, leichtes Überlappen bei hohen Gebietstiteln ist unsichtbar.
    const int gap = n > 1 ? (std::max)(-6, (std::min)(24, (bottom - top - total) / (n - 1))) : 0;
    int y = top + (std::max)(0, (bottom - top - total - gap * (n - 1)) / 2);
    for (Button& b : buttons_) {
        b.r.x = (kScreenW - b.r.w) / 2;
        b.r.y = y;
        y += b.r.h + gap;
    }
}

namespace {
// Zeilen der Optionsseite: Bezeichnung (wie im Dialog des Originals: "Sound Effectz", "Music", "Scroll Speed").
const char* const kOptionLabels[4] = {"Sound Effectz", "Voicez", "Music", "Scroll Speed"};
const char kSkipIntroLabel[] = "Skip Intro Movies";

const char* const kOptionIds[4] = {"SOUND", "VOICE", "MUSIC", "SCROLL"};
constexpr int kOptionTop = 140, kOptionStep = 45, kOptionLabelX = 90, kOptionMinusX = 380, kOptionValueX = 455,
              kOptionPlusX = 540;
}  // namespace

void Frontend::layout_options() {
    // Eigene Anordnung (das Original hatte einen Windows-Dialog): je Zeile Bezeichnung links, "-" Wert "+" rechts.
    const Sprite* t = sprites_.frame(title_dir(), 1);
    title_rect_ = t ? Rect{(kScreenW - t->width) / 2, 40, t->width, t->height} : Rect{};
    for (int i = 0; i < 4; ++i) {
        const int y = kOptionTop + i * kOptionStep;
        add_text_button(std::string(kOptionIds[i]) + "-", "-", kEnabled);
        if (!buttons_.empty()) buttons_.back().r.x = kOptionMinusX, buttons_.back().r.y = y;
        add_text_button(std::string(kOptionIds[i]) + "+", "+", kEnabled);
        if (!buttons_.empty()) buttons_.back().r.x = kOptionPlusX, buttons_.back().r.y = y;
    }
    // Fünfte und sechste Zeile: Logo und Intro überspringen (Karte 3424) und Easy Mode (Karte 3553), je ein Knopf mit
    // dem Wert ON oder OFF.
    const std::pair<const char*, bool> toggles[] = {{"SKIPINTRO", options_.skip_intro}, {"EASY", options_.easy_mode}};
    int row = 4;
    for (const auto& [id, on] : toggles) {
        add_text_button(id, on ? "ON" : "OFF", kEnabled);
        if (!buttons_.empty()) {
            Button& b = buttons_.back();
            b.r.x = kOptionValueX - b.r.w / 2;
            b.r.y = kOptionTop + row * kOptionStep;
        }
        ++row;
    }
    add_button("BACK", true, std::string(kMenuImages) + "/SINGLEPLAYER/BACK");
    if (!buttons_.empty() && buttons_.back().id == "BACK") {
        Button& b = buttons_.back();
        b.r.x = (kScreenW - b.r.w) / 2;
        b.r.y = kOptionTop + 6 * kOptionStep + 5;
    }
}

void Frontend::draw_options(Surface& s, int ox, int oy) {
    if (!font_medium_) return;
    // Lautstärke 0 bis 10, Scrollen 1 bis 5. "<", ">" und "%" sind in den Spielschriften leere Kästchen.
    const int values[4] = {options_.sound, options_.voice, options_.music, options_.scroll};
    for (int i = 0; i < 4; ++i) {
        const int y = oy + kOptionTop + i * kOptionStep;
        font_medium_->draw_shadowed(s, ox + kOptionLabelX, y, kOptionLabels[i], rgb(255, 255, 255));
        const std::string v = std::to_string(values[i]);
        font_medium_->draw_centered(s, ox + kOptionValueX, y, v, rgb(255, 216, 0), 2);
    }
    font_medium_->draw_shadowed(s, ox + kOptionLabelX, oy + kOptionTop + 4 * kOptionStep, kSkipIntroLabel,
                                rgb(255, 255, 255));
    font_medium_->draw_shadowed(s, ox + kOptionLabelX, oy + kOptionTop + 5 * kOptionStep, "Easy Mode",
                                rgb(255, 255, 255));
}

std::vector<Frontend::ButtonInfo> Frontend::buttons() const {
    std::vector<ButtonInfo> out;
    out.reserve(buttons_.size());
    for (const Button& b : buttons_) out.push_back(ButtonInfo{b.id, b.r.x, b.r.y, b.r.w, b.r.h, b.enabled});
    return out;
}

bool Frontend::button_center(const std::string& id, int& x, int& y) const {
    for (const Button& b : buttons_) {
        if (b.id != id) continue;
        x = b.r.x + b.r.w / 2 + origin_x_;
        y = b.r.y + b.r.h / 2 + origin_y_;
        return true;
    }
    return false;
}

FrontendResult Frontend::click(const Button& b) {
    FrontendResult r;
    const std::string& id = b.id;
    if (id == "BACK") {
        if (page_ == Page::NetLobby) r.action = FrontendResult::Action::NetLeave;
        go_back();
        return r;
    }
    switch (page_) {
        case Page::Main:
            if (id == "SINGLEPLAYER")
                enter_page(Page::SinglePlayer);
            else if (id == "OPTIONZ")
                enter_page(Page::Options);
            else if (id == "MULTIPLAYER")
                enter_page(Page::Multiplayer);
            else if (id == "MOVIEZ")
                enter_page(Page::Moviez);
            else if (id == "HELP") {
                state_ = State::Help;
                time_ms_ = 0;
                buttons_.clear();
            } else if (id == "QUIT")
                r.action = FrontendResult::Action::Quit;
            break;
        case Page::SinglePlayer:
            // Schnellstart: höchstes freigeschaltetes Level (im Original vermutlich das nächste ungelöste).
            if (id == "QUICKSTART")
                enter_loading(level_path((quick_ - 1) / 4 + 1, (quick_ - 1) % 4 + 1), (quick_ - 1) / 4 + 1);
            else if (id == "QUESTZ")
                enter_page(Page::Questz);
            else if (id == "CUSTOMLEVELZ")
                enter_page(Page::Custom);
            else if (id == "BATTLEZ")
                enter_page(Page::Battlez);
            else if (id == "LOADGAME")
                r.action = FrontendResult::Action::LoadGame;
            break;
        case Page::Questz:
            if (id == "TRAINING")
                enter_page(Page::Area, 0);
            else if (id.compare(0, 4, "AREA") == 0)
                enter_page(Page::Area, id[4] - '0');
            break;
        case Page::Area:
            if (id.compare(0, 5, "STAGE") == 0) enter_loading(level_path(area_, id[5] - '0'), area_);
            break;
        case Page::Moviez:
            if (id == "INTRO" || id == "FINAL" || id == "LOGO") {
                r.action = FrontendResult::Action::PlayMovie;
                r.level_path = id;
            } else if (id == "CREDITZ") {
                state_ = State::Credits;
                time_ms_ = 0;
                buttons_.clear();
            }
            break;
        case Page::Multiplayer:
            if (id == "HOST" || id == "JOIN") {
                focus_ = id == "HOST" ? "NAME" : "ADDRESS";
                net_message_.clear();
                enter_page(id == "HOST" ? Page::NetHost : Page::NetJoin);
            }
            break;
        case Page::NetHost:
        case Page::NetJoin:
            if (id == "NAME" || id == "ADDRESS") {
                focus_ = id;
                net_message_.clear();
                layout_page();
            } else if (page_ == Page::NetJoin) {
                click_join(id, r);
            } else if (id.compare(0, 7, "HOSTMAP") == 0) {
                const size_t n = size_t(std::atoi(id.c_str() + 7)) - 1;
                if (n < net_maps_.size()) {
                    r.action = FrontendResult::Action::HostGame;
                    r.level_path = net_maps_[n];
                }
            }
            break;
        case Page::NetLobby:
            if (id == "MAP")
                r.action = FrontendResult::Action::NetMap;
            else if (id == "MAXGRUNTZ")
                r.action = FrontendResult::Action::NetMaxGruntz;
            else if (id == "START")
                r.action = FrontendResult::Action::NetStart;
            else if (id.compare(0, 4, "SEAT") == 0) {
                r.action = FrontendResult::Action::NetSeat;
                r.value = id[4] - '1';
            }
            break;
        case Page::Options: {
            if (id == "SKIPINTRO" || id == "EASY") {
                bool& on = id == "EASY" ? options_.easy_mode : options_.skip_intro;
                on = !on;
                options_changed_ = true;
                layout_page();
                break;
            }
            const int delta = id.back() == '+' ? 1 : -1;
            if (id.compare(0, 5, "SOUND") == 0)
                options_.sound += delta;
            else if (id.compare(0, 5, "VOICE") == 0)
                options_.voice += delta;
            else if (id.compare(0, 5, "MUSIC") == 0)
                options_.music += delta;
            else if (id.compare(0, 6, "SCROLL") == 0)
                options_.scroll += delta;
            options_.clamp();
            options_changed_ = true;
            break;
        }
        case Page::Battlez:
            if (id.compare(0, 6, "BATTLE") == 0) {
                const size_t n = size_t(std::atoi(id.c_str() + 6)) - 1;
                if (n < battlez_paths_.size()) {
                    battle_pending_ = battlez_paths_[n];
                    battle_pending_area_ = battlez_areas_[n];
                    enter_page(Page::BattleSetup);
                }
            }
            break;
        case Page::BattleSetup:
            if (id.compare(0, 8, "OPPONENT") == 0) {
                int& o = options_.battle_opponent[id[8] - '1'];
                o = (o + 1) % 4;
                options_changed_ = true;
                layout_page();
            } else if (id == "MAXGRUNTZ") {
                options_.battle_max_gruntz = options_.battle_max_gruntz % 15 + 1;
                options_changed_ = true;
                layout_page();
            } else if (id == "START") {
                enter_loading(battle_pending_, battle_pending_area_);
            }
            break;
        case Page::Custom:
            if (id.compare(0, 6, "CUSTOM") == 0) {
                const size_t n = size_t(std::atoi(id.c_str() + 6)) - 1;
                if (n < custom_paths_.size()) {
                    enter_loading(custom_paths_[n], custom_areas_[n]);
                }
            }
            break;
    }
    return r;
}

void Frontend::go_back() {
    switch (page_) {
        case Page::Main:
            break;
        case Page::SinglePlayer:
        case Page::Multiplayer:
        case Page::Moviez:
        case Page::Options:
            if (over_level_)
                over_level_ = false;
            else
                enter_page(Page::Main);
            break;
        case Page::Custom:
        case Page::Battlez:
            enter_page(Page::SinglePlayer);
            break;
        case Page::BattleSetup:
            enter_page(Page::Battlez);
            break;
        case Page::Questz:
            enter_page(Page::SinglePlayer);
            break;
        case Page::Area:
            enter_page(Page::Questz);
            break;
        case Page::NetHost:
        case Page::NetJoin:
        case Page::NetLobby:
            net_message_.clear();
            enter_page(Page::Multiplayer);
            break;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Schritt

FrontendResult Frontend::update(int ms, const FrontendInput& in) {
    FrontendResult result;
    ms = (std::max)(0, ms);
    time_ms_ += ms;
    clock_ms_ += ms;

    const bool down = in.mouse_left, esc = in.escape;
    if (!input_armed_) {
        // Tasten, die beim Start schon gedrückt sind, lösen nichts aus.
        if (!down && !esc) input_armed_ = true;
        mouse_was_down_ = down;
        escape_was_down_ = esc;
    }
    const bool press = input_armed_ && down && !mouse_was_down_;
    const bool release = input_armed_ && !down && mouse_was_down_;
    const bool esc_press = input_armed_ && esc && !escape_was_down_;
    const bool right_press = input_armed_ && in.mouse_right && !right_was_down_;
    const bool enter_press = input_armed_ && in.enter;
    right_was_down_ = in.mouse_right;
    mouse_was_down_ = down;
    escape_was_down_ = esc;
    const int mx = in.mouse_x < 0 ? -1 : in.mouse_x - origin_x_;
    const int my = in.mouse_y < 0 ? -1 : in.mouse_y - origin_y_;

    switch (state_) {
        case State::Attract:
            if (!title_screens_.empty()) title_index_ = (time_ms_ / kTitleMs) % int(title_screens_.size());
            if (press || esc_press || enter_press) {
                sound(kSoundActivate);
                enter_page(Page::Main);
            }
            break;
        case State::Menu: {
            if (input_armed_ && (page_ == Page::NetHost || page_ == Page::NetJoin) &&
                (!in.typed.empty() || in.backspace))
                type_text(in.typed, in.backspace);
            // Enter nach dem Tippen der Adresse verbindet, ohne dass die Maus auf CONNECT stehen muss.
            if (enter_press && hover_ < 0 && page_ == Page::NetJoin && !net_address_.empty()) {
                sound(kSoundActivate);
                result.action = FrontendResult::Action::JoinGame;
                result.level_path = net_address_;
                break;
            }
            if (mx != last_mouse_x_ || my != last_mouse_y_ || press || release) {
                int hover = -1;
                for (int i = 0; i < int(buttons_.size()); ++i) {
                    const Rect& r = buttons_[size_t(i)].r;
                    if (buttons_[size_t(i)].enabled && mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h)
                        hover = i;
                }
                if (hover != hover_ && hover >= 0) sound(kSoundSelect);
                hover_ = hover;
                last_mouse_x_ = mx;
                last_mouse_y_ = my;
            }
            // Pfeil hoch und runter wandern über die wählbaren Knöpfe und laufen am Ende um (Umlauf vermutet).
            if (input_armed_ && (in.up || in.down)) {
                const int n = int(buttons_.size()), step = in.down ? 1 : -1;
                const int from = hover_ >= 0 ? hover_ : in.down ? -1 : n;
                for (int k = 1; k <= n; ++k) {
                    const int i = ((from + step * k) % n + n) % n;
                    if (!buttons_[size_t(i)].enabled) continue;
                    hover_ = i;
                    sound(kSoundSelect);
                    break;
                }
            }
            if (enter_press && hover_ >= 0 && buttons_[size_t(hover_)].enabled) {
                sound(kSoundActivate);
                const Button b = buttons_[size_t(hover_)];  // Kopie: click baut die Seite neu auf
                result = click(b);
                break;
            }
            if (press) pressed_ = hover_;
            if (release) {
                const int hit = pressed_;
                pressed_ = -1;
                if (hit >= 0 && hit == hover_) {
                    sound(kSoundActivate);
                    const Button b = buttons_[size_t(hit)];  // Kopie: click baut die Seite neu auf
                    result = click(b);
                }
            }
            if (esc_press && state_ == State::Menu) {
                if (page_ == Page::Main) {
                    result.action = FrontendResult::Action::Quit;
                } else {
                    if (page_ == Page::NetLobby) result.action = FrontendResult::Action::NetLeave;
                    go_back();
                }
            }
            break;
        }
        case State::Help:
            if (press || esc_press || enter_press) {
                if (over_level_)
                    over_level_ = false;
                else
                    enter_page(Page::Main);
            }
            break;
        case State::Credits: {
            const int scrolled = int(int64_t(time_ms_) * kCreditsSpeed / 1000);
            if (press || esc_press || enter_press || (credits_height_ > 0 && scrolled > credits_height_ + kScreenH))
                enter_page(Page::Moviez);
            break;
        }
        case State::Loading:
            if (!loading_reported_ && time_ms_ >= kLoadingMs &&
                (press || right_press || esc_press || (input_armed_ && in.key) ||
                 (loading_auto_ms_ >= 0 && time_ms_ >= kLoadingMs + loading_auto_ms_))) {
                loading_reported_ = true;
                result.action = FrontendResult::Action::StartLevel;
                result.level_path = loading_path_;
            }
            break;
        case State::Booty:
            if (time_ms_ >= kBootyLockMs && (press || esc_press || enter_press)) {
                sound(kSoundActivate);
                if (booty_.net)
                    enter_page(Page::Multiplayer);
                else if (custom_started_)
                    enter_page(Page::Custom);
                else if (booty_.battle)  // Battlez-Einzelspiel (Karte 3511)
                    enter_page(Page::Battlez);
                else
                    enter_page(Page::Area, area_);
            }
            break;
    }
    return result;
}

// ---------------------------------------------------------------------------------------------------------------
// Zeichnen

const Sprite* Frontend::pcx(const std::string& path) {
    auto it = pcx_cache_.find(path);
    if (it != pcx_cache_.end()) return it->second.get();
    std::unique_ptr<Sprite> s;
    if (const RezEntry* e = data_.find(path)) {
        try {
            s = std::make_unique<Sprite>(PcxImage::decode(data_.data(*e)).to_sprite());
        } catch (const std::exception& ex) {
            log_line("Frontend: PCX nicht lesbar: %s (%s)", path.c_str(), ex.what());
        }
    } else {
        log_line("Frontend: PCX fehlt: %s", path.c_str());
    }
    const Sprite* out = s.get();
    pcx_cache_.emplace(path, std::move(s));
    return out;
}

const Sprite* Frontend::dimmed(const std::string& key, const Sprite* src, int percent) {
    if (!src) return nullptr;
    auto it = dim_cache_.find(key);
    if (it != dim_cache_.end()) return it->second.get();
    auto s = std::make_unique<Sprite>(*src);
    for (uint32_t& c : s->pixels) c = scale_color(c, percent);
    const Sprite* out = s.get();
    dim_cache_.emplace(key, std::move(s));
    return out;
}

const Sprite* Frontend::button_frame(const Button& b, int frame) {
    if (frame == 3 && !data_.find(b.dir + "/FRAME003.PID"))
        return dimmed("off:" + b.dir, sprites_.frame(b.dir, 1), 45);  // ohne eigenes Sperrbild: abgedunkelt
    return sprites_.frame(b.dir, frame);
}

void Frontend::draw_cursor_coin(Surface& s, int cx, int cy) {
    // CURSOR.ANI nennt Bilder 1 bis 19, im Bildersatz liegen 15: umbrechen (vermutet).
    int image = 1 + (clock_ms_ / 100) % 15;
    const int total = cursor_anim_.total_duration_ms();
    if (total > 0) {
        int t = clock_ms_ % total;
        for (const AnimationFrame& f : cursor_anim_.frames) {
            if (t < f.duration_ms) {
                image = f.image;
                break;
            }
            t -= f.duration_ms;
        }
        image = 1 + ((std::max)(1, image) - 1) % 15;
    }
    if (const Sprite* c = sprites_.frame(kCursorSet, image)) s.blit(*c, cx - c->width / 2, cy - c->height / 2);
}

void Frontend::draw_menu(Surface& s, int ox, int oy) {
    const std::string bg = title_screens_.empty() ? std::string() : title_screens_[size_t(title_index_)];
    if (const Sprite* b = dimmed("bg:" + bg, pcx(bg), kBackgroundPercent)) s.blit(*b, ox, oy);
    if (const Sprite* t = sprites_.frame(title_dir(), 1)) s.blit(*t, ox + title_rect_.x, oy + title_rect_.y);
    if (page_ == Page::Options) draw_options(s, ox, oy);
    if (page_ == Page::Custom && custom_paths_.empty() && font_small_)
        font_small_->draw_centered(s, ox + kScreenW / 2, oy + 200, "No custom levelz in the Custom folder",
                                   rgb(255, 216, 0), 2);

    for (int i = 0; i < int(buttons_.size()); ++i) {
        const Button& b = buttons_[size_t(i)];
        const bool hot = i == hover_;
        const bool held = hot && pressed_ == i && mouse_was_down_;
        const int shift = held ? 2 : 0;  // gedrückt: um 2 Pixel versetzt (vermutet, es gibt kein eigenes Bild)
        if (!b.text.empty()) {
            // Schriftknopf: gelb wie die Levelnamen, unter der Maus weiß, gesperrt grau (eigene Wahl).
            const uint32_t c = !b.enabled ? rgb(128, 128, 128) : hot ? rgb(255, 255, 255) : rgb(255, 216, 0);
            const BitmapFont* font = b.small ? font_small_.get() : font_medium_.get();
            if (font) font->draw_shadowed(s, ox + b.r.x + shift, oy + b.r.y + shift, b.text, c);
        } else {
            const Sprite* img = button_frame(b, !b.enabled ? 3 : hot ? 2 : 1);
            if (!img) continue;
            s.blit(*img, ox + b.r.x + shift, oy + b.r.y + shift);
        }
        if (hot) draw_cursor_coin(s, ox + b.r.x - 30, oy + b.r.y + b.r.h / 2);
        // Schreibmarke hinter dem Feld, in das getippt wird, blinkend (die Spielschrift hat kein "_").
        if ((page_ == Page::NetHost || page_ == Page::NetJoin) && b.id == focus_ && (clock_ms_ / 500) % 2 == 0)
            s.fill_rect(ox + b.r.x + b.r.w + 4, oy + b.r.y + b.r.h / 4, 3, b.r.h / 2, rgb(255, 255, 255));
    }

    // Mehrspieler: Statuszeile unten (warum eine Verbindung endete, was die Lobby meldet).
    const bool net_page =
        page_ == Page::Multiplayer || page_ == Page::NetHost || page_ == Page::NetJoin || page_ == Page::NetLobby;
    if (net_page && font_small_) {
        const std::vector<std::string> lines = net_status_lines();
        int y = oy + kScreenH - 34 - (int(lines.size()) - 1) * kStatusLine;
        for (const std::string& line : lines) {
            font_small_->draw_centered(s, ox + kScreenW / 2, y, line, rgb(255, 216, 0), 2);
            y += kStatusLine;
        }
    }
    if (page_ == Page::NetLobby && font_small_)
        font_small_->draw_centered(s, ox + kScreenW / 2, oy + kScreenH - 56, lobby_.note, rgb(255, 216, 0), 2);

    // Versionsangabe unten links (Original: TINY.FNT, reines Gelb ohne Schatten bei 5, 453).
    if (font_tiny_ && !version_.empty()) font_tiny_->draw(s, ox + 5, oy + 453, version_, rgb(255, 255, 0));

    // Gebietsseite: Name des gewählten (sonst des ersten) Levels unter den Knöpfen.
    if (page_ == Page::Area && font_medium_) {
        int stage = 1;
        if (hover_ >= 0 && buttons_[size_t(hover_)].id.compare(0, 5, "STAGE") == 0)
            stage = buttons_[size_t(hover_)].id[5] - '0';
        const std::string path = level_path(area_, stage);
        if (data_.find(path))
            draw_name(s, ox + kScreenW / 2, oy + kScreenH - 46, level_name(path), rgb(255, 216, 0), 2);
    }
}

void Frontend::draw_name(Surface& s, int cx, int y, const std::string& text, uint32_t color, int shadow) {
    // MEDIUM, wenn es in eine Zeile passt, sonst SMALL (umgebrochen, zentriert).
    if (font_medium_ && font_medium_->text_width(text) <= kTextWidth) {
        font_medium_->draw_centered(s, cx, y, text, color, shadow);
        return;
    }
    const BitmapFont* f = font_small_ ? font_small_.get() : font_medium_.get();
    if (!f) return;
    for (const std::string& line : wrap_text(*f, text, kTextWidth)) {
        f->draw_centered(s, cx, y, line, color, shadow);
        y += f->height() * 3 / 4;
    }
}

void Frontend::draw_loading(Surface& s, int ox, int oy) {
    // Gebietsbild AREAn.PCX (Training: TRAINING.PCX): Bild im Rahmen, unten weißer Rand für Name und Balken.
    const std::string bg = area_ == 0
                               ? std::string("AREA1/SCREENZ/TRAINING.PCX")
                               : "AREA" + std::to_string(area_) + "/SCREENZ/AREA" + std::to_string(area_) + ".PCX";
    if (const Sprite* b = pcx(bg)) s.blit(*b, ox, oy);
    // Schrift schwarz auf dem weißen Rand, Lagen pixelgenau aus der Aufnahme des Originals.
    const uint32_t black = rgb(0, 0, 0);
    std::string stage;
    const std::string title = loading_title(stage);
    if (font_medium_)
        font_medium_->draw(s, ox + (kScreenW - font_medium_->text_width(title)) / 2, oy + 7, title, black);
    if (font_small_) {
        auto centered = [&](const std::string& text, int y) {
            font_small_->draw(s, ox + (kScreenW - font_small_->text_width(text)) / 2, oy + y, text, black);
        };
        if (!stage.empty()) centered(stage, 50);
        centered(level_name(loading_path_), 380);
        centered(exe_text(kTextLoading), 444);
    }

    // Balken: FRAME001 ist die Rinne mit linker Kappe (272x21), FRAME002 ein Füllstück, FRAME003 das rechte Ende
    // (40x21). Die Füllstücke überlappen von links (Schrittweite vermutet).
    const Sprite* frame = sprites_.frame(kLoadingBar, 1);
    const Sprite* fill = sprites_.frame(kLoadingBar, 2);
    const Sprite* end = sprites_.frame(kLoadingBar, 3);
    if (frame) {
        const int bx = ox + (kScreenW - frame->width) / 2, by = oy + 412;
        s.blit(*frame, bx, by);
        if (fill && end) {
            const int progress = (std::min)(1000, time_ms_ * 1000 / kLoadingMs);
            const int first = 24, last = frame->width - end->width;
            const int reach = first + (last - first) * progress / 1000;
            for (int x = first; x < reach; x += 8) s.blit(*fill, bx + x, by);
            s.blit(progress >= 1000 ? *end : *fill, bx + reach, by);
        }
    }

    if (!loading_waits() || !font_medium_) return;
    // Warten: das ganze Bild auf halbe Helligkeit, darüber die Aufforderung gelb mit Schatten.
    uint32_t* px = s.pixels();
    for (int y = (std::max)(0, oy); y < (std::min)(s.height(), oy + kScreenH); ++y)
        for (int x = (std::max)(0, ox); x < (std::min)(s.width(), ox + kScreenW); ++x) {
            uint32_t& c = px[size_t(y) * size_t(s.width()) + size_t(x)];
            c = (c >> 1) & 0x7F7F7F;
        }
    draw_prompt(s, *font_medium_, exe_text(kTextContinue), ox, oy, kScreenW, kScreenH);
}

std::string Frontend::loading_title(std::string& stage) const {
    stage.clear();
    if (custom_started_) return exe_text(kTextCustom);
    if (battlez_started_) return exe_text(kTextBattlez);
    const std::string path = normalize_rez_path(loading_path_);
    const size_t training = path.rfind("/TRAINING");
    if (training != std::string::npos) {
        // Was das Original über einem Trainingslevel zeigt, ist nicht geprüft.
        const int n = std::atoi(path.c_str() + training + 9);
        return exe_text(kTextTrainingStage1 + uint32_t((std::max)(1, n) - 1));
    }
    const int area = (std::max)(1, (std::min)(8, area_));
    const int level = level_number(path);
    if (level >= 1 && level <= kLevelCount)
        stage = "Stage " + std::to_string((level - 1) % 4 + 1);  // "Stage %d" der Exe
    return exe_text(kTextArea1 + uint32_t(area - 1));
}

void Frontend::draw_battle_booty(Surface& s, int ox, int oy) {
    // Battle Statz (Hilfe "Completing a Battlez Game"): eine Spalte je Team im Spiel, sieben Zeilen. Lage und Farben
    // eigene Wahl.
    if (const Sprite* b = pcx("STATEZ/BOOTY/SCREENZ/MULTI.PCX")) s.blit(*b, ox, oy);
    const uint32_t yellow = rgb(255, 216, 0), white = rgb(255, 255, 255);
    if (font_large_)
        font_large_->draw_shadowed(s, ox + 60, oy + 24,
                                   booty_.teams[booty_.local_team & 3].winner ? "Victory!" : "Battle Statz", yellow);
    if (!font_medium_) return;
    static const char* const kNames[4] = {"Player", "Zed", "Serra", "Jebediah"};
    static const uint32_t kColors[4] = {rgb(255, 150, 0), rgb(40, 210, 40), rgb(90, 130, 255), rgb(240, 50, 50)};
    int cols = 0;
    for (const BootyStats::TeamStats& t : booty_.teams) cols += t.in_game;
    const int left = ox + 40, first = ox + 215, width = cols > 0 ? (kScreenW - 215 - 10) / cols : 90;
    int c = 0;
    for (int t = 0; t < 4; ++t) {
        const BootyStats::TeamStats& st = booty_.teams[t];
        if (!st.in_game) continue;
        const int x = first + c * width;
        const std::string name = booty_.names[t].empty() ? std::string(kNames[t]) : booty_.names[t];
        // Lange Spielernamen in der kleinen Schrift, sonst liefen sie in die Nachbarspalte.
        const BitmapFont* f =
            font_small_ && font_medium_->text_width(name) > width - 4 ? font_small_.get() : font_medium_.get();
        f->draw_shadowed(s, x, oy + 110, name, kColors[t]);
        if (st.winner) font_medium_->draw_shadowed(s, x, oy + 135, "Winner", yellow);
        const int values[7] = {st.forts, st.kills, st.gruntz, st.tools, st.toys, st.powerups, st.curses};
        for (int r = 0; r < 7; ++r)
            font_medium_->draw_shadowed(s, x, oy + 180 + r * 36, std::to_string(values[r]), white);
        ++c;
    }
    static const char* const kRows[7] = {"Fortz", "Killz", "Gruntz", "Toolz", "Toyz", "Powerupz", "Cursez"};
    for (int r = 0; r < 7; ++r) font_medium_->draw_shadowed(s, left, oy + 180 + r * 36, kRows[r], yellow);
}

void Frontend::draw_booty(Surface& s, int ox, int oy) {
    if (booty_.battle) {
        draw_battle_booty(s, ox, oy);
        return;
    }
    // Eigenes Level: CUSTOMLEVEL.PCX statt BG.PCX (liegt daneben im Archiv, Zuordnung vermutet).
    if (const Sprite* b = pcx(custom_started_ ? "STATEZ/BOOTY/SCREENZ/CUSTOMLEVEL.PCX" : "STATEZ/BOOTY/SCREENZ/BG.PCX"))
        s.blit(*b, ox, oy);
    // Münze dreht sich im Loch oben rechts (Lage aus dem Bild gemessen, Verwendung vermutet).
    draw_cursor_coin(s, ox + 497, oy + 123);
    const uint32_t yellow = rgb(255, 216, 0), white = rgb(255, 255, 255);
    if (font_large_) font_large_->draw_shadowed(s, ox + 60, oy + 40, "Booty!", yellow);
    if (font_medium_) {
        draw_name(s, ox + kScreenW / 2, oy + 185, booty_.level_name, white, 2);
        // Acht Zeilen in der Reihenfolge der Spielhilfe, in zwei Spalten (Anordnung eigene Wahl). Kein "/": das
        // Zeichen ist in den Schriften nur ein Platzhalterkästchen (docs/module-frontend.md).
        auto of = [](int a, int b) { return std::to_string(a) + " of " + std::to_string(b); };
        const std::pair<const char*, std::string> rows[8] = {
            {"Time", format_time(booty_.time_ms)},           {"Survivorz", std::to_string(booty_.survivors)},
            {"Deathz", std::to_string(booty_.deaths)},       {"Toolz", std::to_string(booty_.tools)},
            {"Toyz", std::to_string(booty_.toys)},           {"Powerupz", std::to_string(booty_.powerups)},
            {"Coinz", of(booty_.coins, booty_.coins_total)}, {"Secretz", of(booty_.secrets, booty_.secrets_total)},
        };
        for (int i = 0; i < 8; ++i) {
            const int left = ox + (i < 4 ? 50 : 350), y = oy + 225 + (i % 4) * 34;
            font_medium_->draw_shadowed(s, left, y, rows[i].first, yellow);
            font_medium_->draw_shadowed(s, left + 240 - font_medium_->text_width(rows[i].second), y, rows[i].second,
                                        white);
        }
    }
    // WARP-Buchstaben des Gebiets (Karte 3456): STATEZ/BOOTY/IMAGEZ/DIMSECRET<W|A|R|P> (je 15 Bilder), gefundene drehen
    // sich mit CYCLE100.ANI (Bild 0 = alle Bilder des Ordners je 100 ms), verpasste stehen still mit MISSED darüber,
    // die der noch offenen Stufen ohne. Lage und Bedeutung vermutet, nicht am Original gesehen.
    if (booty_.stage > 0) {
        int x = ox + 242;
        for (int i = 0; i < 4; ++i) {
            const char c = "WARP"[i];
            const std::string set = std::string("STATEZ/BOOTY/IMAGEZ/DIMSECRET") + c;
            const bool found = booty_.warp_letters.find(c) != std::string::npos;
            const SpriteClip* clip = found ? sprites_.clip(set, "") : nullptr;  // CYCLE100: alle Bilder je 100 ms
            const Sprite* l = clip ? clip->at(clock_ms_, PlayMode::Loop) : sprites_.frame(set, 1);
            if (l) s.blit_anchored(*l, x, oy + 385);
            if (!found && i < booty_.stage)
                if (const Sprite* m = sprites_.frame("STATEZ/BOOTY/IMAGEZ/MISSED", 1)) s.blit_anchored(*m, x, oy + 385);
            x += 52;
        }
        // Die Belohnung des Originals sind Cheatcodes, die die Engine nicht hat: nur die Meldung (eigener Wortlaut).
        if (booty_.stage == 4 && booty_.warp_letters.size() == 4 && font_small_)
            font_small_->draw_centered(s, ox + kScreenW / 2, oy + 408, "All four WARP letterz of this world found!",
                                       yellow, 2);
    }
    if (perfect_run(booty_))
        if (const Sprite* p = sprites_.image("STATEZ/BOOTY/IMAGEZ/PERFECT/PERFECT.PID"))
            s.blit(*p, ox + 60, oy + 112);  // unten ist kein Platz mehr
}

void Frontend::draw_credits(Surface& s, int ox, int oy) {
    if (const Sprite* b = pcx("STATEZ/CREDITZ/SCREENZ/CREDITS.PCX")) s.blit(*b, ox, oy);
    const BitmapFont* head = font_medium_.get();
    const BitmapFont* body = font_small_ ? font_small_.get() : head;
    if (!head || !body) return;
    const int scrolled = int(int64_t(time_ms_) * kCreditsSpeed / 1000);
    int y = kScreenH - scrolled;
    for (const CreditLine& l : credit_lines_) {
        const BitmapFont* f = l.heading ? head : body;
        // Zeilenhöhe: die Zeichen nutzen etwa zwei Drittel der Glyphenhöhe (gemessen an "A" in SMALL und LARGE).
        const int step = f->height() * 3 / 4;
        if (l.text.empty()) {
            y += f->height() / 3;
            continue;
        }
        for (const std::string& line : wrap_text(*f, l.text, kTextWidth)) {
            if (y > -f->height() && y < kScreenH)
                f->draw_centered(s, ox + kScreenW / 2, oy + y, line, l.heading ? rgb(255, 216, 0) : rgb(255, 255, 255));
            y += step;
        }
    }
    credits_height_ = y + scrolled - kScreenH;
}

void Frontend::draw(Surface& s) {
    // Mittig, bei ganzzahliger Skalierung auch etwas kleiner als 640x480 (Ränder angeschnitten, flow/pointer.h).
    origin_x_ = (s.width() - kScreenW) / 2;
    origin_y_ = (s.height() - kScreenH) / 2;
    const int ox = origin_x_, oy = origin_y_;
    s.clear(rgb(0, 0, 0));
    switch (state_) {
        case State::Attract:
            if (!title_screens_.empty())
                if (const Sprite* b = pcx(title_screens_[size_t(title_index_)])) s.blit(*b, ox, oy);
            break;
        case State::Menu:
            draw_menu(s, ox, oy);
            break;
        case State::Help:
            if (const Sprite* b = pcx("STATEZ/HELP/SCREENZ/HELP.PCX")) s.blit(*b, ox, oy);
            break;
        case State::Credits:
            draw_credits(s, ox, oy);
            break;
        case State::Loading:
            draw_loading(s, ox, oy);
            break;
        case State::Booty:
            draw_booty(s, ox, oy);
            break;
    }
}

}  // namespace gruntz
