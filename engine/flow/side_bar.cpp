#include "flow/side_bar.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>

#include "game/game.h"
#include "game/items.h"
#include "gfx/surface.h"
#include "scene/sprite_cache.h"

namespace gruntz {

namespace {
const char kBar[] = "GAME/IMAGEZ/STATUSBAR/";
// Mitte der Leiste: 80 Pixel rechts der linken Kante, 240 von oben (Dizgruntled: Leiste bei 1104/240, Bild 1184 breit).
constexpr int kMidX = SideBar::kWidth / 2, kMidY = 240;
// Teamfarbe der Öfen, des Brunnens und der Maschine (Dizgruntled palette 'ORANGE').

struct TabInfo {
    SideBar::Tab tab;
    const char* dir;
    int dx;
};
const TabInfo kTabs[] = {{SideBar::Tab::Gruntz, "TABZ/GRUNTZTAB", -60},
                         {SideBar::Tab::Resource, "TABZ/RESOURCETAB", -28},
                         {SideBar::Tab::Statz, "TABZ/STATZTAB", 2},
                         {SideBar::Tab::Multiplayer, "TABZ/MULTIPLAYERTAB", 32},
                         {SideBar::Tab::Game, "TABZ/GAMETAB", 62}};
// Die Reiterbilder sind 43 Pixel hoch und stehen im Original ab y 130 (am laufenden Original pixelgenau verglichen,
// Karte 3521). Dizgruntled setzt -88 mit mittigem Anker, das wäre 130,5 und hier 131.
constexpr int kTabY = -89;
// Überschrift im gelben Balken, auf allen Seiten gleich.
constexpr int kTitleX = -12, kTitleY = -58;

struct ButtonInfo {
    const char* name;
    const char* dir;
    int dy;
    SideBar::Action action;
};
// "Optionz" ist der Bildersatz SETTINGS.
const ButtonInfo kButtons[] = {{"PAUSE", "TABZ/GAMETAB/PAUSE", -15, SideBar::Action::Pause},
                               {"SAVE", "TABZ/GAMETAB/SAVE", 25, SideBar::Action::Save},
                               {"LOAD", "TABZ/GAMETAB/LOAD", 65, SideBar::Action::Load},
                               {"OPTIONZ", "TABZ/GAMETAB/SETTINGS", 105, SideBar::Action::Options},
                               {"HELP", "TABZ/GAMETAB/HELP", 145, SideBar::Action::Help},
                               {"QUIT", "TABZ/GAMETAB/QUIT", 185, SideBar::Action::Quit}};

constexpr int kDestructY = 220;
constexpr int kMissionStatusY = 8;
const char kDestruct[] = "TABZ/GAMETAB/DESTRUCT";

// Platz i der Maschine: Spalte i / 4 (Werkzeuge, Spielzeuge, Rest), Zeile i % 4 von unten (Dizgruntled SLOT_COUNT).
int slot_dx(int i) {
    return -39 + 42 * (i / 4);
}
int slot_dy(int i) {
    return 188 - 34 * (i % 4);
}
// Statz- und Battlez-Seite (Karte 3441): Bilder aus TABZ/STATZTAB (Zeile 80 x 18: vier Plätze zu 20 Pixeln) und
// MULTIPLAYERTAB (Zeile 60 x 18, drei Plätze). SMALLICONZ: 1 bis 22 Werkzeuge in der Reihenfolge von Pickup.ts, 23 bis
// 32 Spielzeuge, 33 bis 35 dunkle Plätze, 36 grüner, 37 gelber, 38 roter Kopf, 39 Totenkopf, 41 bis 49 Ziffern 1 bis 9,
// 50 Stern. Statz: 15 Zeilen ab dy -31 im Abstand 18, links daneben ARROW (am Original gemessen). Die Zeilen der
// Battlez-Seite sind eigene Wahl.
constexpr int kStatzRowStep = 18, kStatzFirstY = -31, kBattleRowStep = 19, kBattleFirstY = 100, kBattleRows = 13;
constexpr int kStatzArrowX = -58;
constexpr int kIconTool0 = 1, kIconToy0 = 23, kIconSlot0 = 33, kIconHeadGreen = 36, kIconSkull = 39, kIconDigit0 = 40,
              kIconStar = 50;
const char* const kStatzTools[] = {"BOMB",   "BOOMERANG",    "BRICK",  "CLUB",    "GAUNTLETZ", "GLOVEZ",
                                   "GOOBER", "GRAVITYBOOTZ", "GUNHAT", "NERFGUN", "ROCK",      "SHIELD",
                                   "SHOVEL", "SPRING",       "SPY",    "SWORD",   "TIMEBOMB",  "TOOB",
                                   "WAND",   "WARPSTONE",    "WELDER", "WINGZ"};
const char* const kStatzToys[] = {"BABYWALKER", "BEACHBALL", "BIGWHEEL", "GOKART",    "JACKINTHEBOX",
                                  "JUMPROPE",   "POGOSTICK", "SCROLL",   "SQUEAKTOY", "YOYO"};
// Grenzen aus Gruntz.exe (FUN_004e9980, Leben dort 0 bis 100, hier 0 bis 20): ab 80 grün, ab 40 gelb, darunter rot.
int head_icon(int health, bool alive) {
    if (!alive || health <= 0) return kIconSkull;
    return health >= 16 ? kIconHeadGreen : health >= 8 ? kIconHeadGreen + 1 : kIconHeadGreen + 2;
}
int tool_icon(const std::string& tool) {
    for (int i = 0; i < 22; ++i)
        if (tool.compare(0, std::char_traits<char>::length(kStatzTools[i]), kStatzTools[i]) == 0) return kIconTool0 + i;
    return 0;
}
int toy_icon(const std::string& toy) {
    for (int i = 0; i < 10; ++i)
        if (toy == kStatzToys[i]) return kIconToy0 + i;
    return 0;
}
// Karte 3512, aus Gruntz.exe (statisch gelesen). ARROW: Bild je Seite der Leiste und Zustand (FUN_004ea220/2a0).
constexpr int kArrowLeftFrame = 1, kArrowRightFrame = 4, kArrowW = 24, kRowHalfH = 9;
// Knöpfe neben der Überschrift, Ecke relativ zur linken Kante der Leiste, je 12 x 12 (FUN_004fff10; die Höhe von
// Einklappen am Bild in MAINBAR abgelesen).
struct BarButton {
    const char* name;
    int x, y;
    SideBar::Pos pos;
};
const BarButton kBarButtons[] = {{"BARLEFT", 124, 173, SideBar::Pos::Left},
                                 {"BARRIGHT", 138, 173, SideBar::Pos::Right},
                                 {"BARMIN", 131, 187, SideBar::Pos::Hidden}};
constexpr int kBarButtonSize = 12;
// Side Tab i: 28 x 17 ab Höhe 200 + 18 i, der Kopf einen Pixel zur Leiste hin (FUN_005051a0, FUN_004e9af0).
constexpr int kSideTabY = 200, kSideTabH = 17;
// Eingeklappt: STATUSBARSPRITE (64 x 40) um (Breite - 69, Höhe - 48) (FUN_00504f00; dass die Stelle die Mitte ist, ist
// vermutet).
const char kRestoreSprite[] = "GAME/IMAGEZ/STATUSBARSPRITE";
constexpr int kRestoreDx = 69, kRestoreDy = 48, kRestoreW = 64, kRestoreH = 40;
// Ziele des Doppelklicks.
constexpr int kTargetRow = 0, kTargetTab = 100, kTargetRestore = 200;
// Fünf Öfen untereinander, Schredder unten (zwei Bilder übereinander).
constexpr int kOvenX = -32, kOvenY = -7, kOvenStep = 54, kTopShredderY = 214, kBottomShredderY = 228;
constexpr int kChipStartY = 38;  // Chips fallen von hier auf ihren Platz (Dizgruntled tween)
constexpr uint32_t kChipFallMs = 1000;
// Maschine (MACHINE): Bild 1 bis 42 Grunt am Rad (64x51), 43 bis 68 Glas mit Fächer (116x56). Dizgruntled zeichnet
// nur Bild 1; Glas und Fächer setzen wir so, dass das Fenster im Glas (Pixel 30 bis 53 x 16 bis 39, ausgemessen)
// auf dem nächsten Megaphon-Chip bei (4, -12) liegt: Mitte des Bilds 16 Pixel rechts davon.
constexpr int kJarFrame = 43, kJarDx = 20, kJarDy = -12, kNextDx = 4, kNextDy = -12;

std::string chip(const char* set, const std::string& item) {
    char name[16];
    std::snprintf(name, sizeof(name), "/FRAME%03d", int(pickup_index(item)));
    return std::string("GAME/IMAGEZ/INGAMEICONZ/") + set + name;
}
}  // namespace

const Sprite* SideBar::img(const std::string& path, int frame, const std::string& color) {
    return sprites_.frame(path.compare(0, 5, "GAME/") == 0 ? path : kBar + path, frame, color);
}

void SideBar::put(Surface& s, const std::string& path, int frame, int dx, int dy, const std::string& color) {
    if (const Sprite* sp = img(path, frame, color)) s.blit_anchored(*sp, left_ + kMidX + dx, kMidY + dy);
}

bool SideBar::hit(const std::string& path, int dx, int dy, int x, int y) {
    const Sprite* sp = img(path);
    if (!sp) return false;
    const int x0 = left_ + kMidX + dx + sp->offset_x - sp->width / 2, y0 = kMidY + dy + sp->offset_y - sp->height / 2;
    return x >= x0 && y >= y0 && x < x0 + sp->width && y < y0 + sp->height;
}

void SideBar::set_pos(Pos p) {
    if (p == pos_) return;
    if (p == Pos::Hidden) {
        restore_ = pos_;
        drag_slot_ = drop_slot_ = oven_press_ = -1;
    }
    pos_ = p;
}

bool SideBar::double_click(int target, int64_t now_ms) {
    const bool twice = target == last_target_ && now_ms - last_press_ms_ <= kDoubleClickMs;
    last_target_ = twice ? -1 : target;
    last_press_ms_ = now_ms;
    return twice;
}

int SideBar::side_tab_x() const {
    return pos_ == Pos::Left ? left_ + kWidth : left_ - kSideTabW;
}

int SideBar::side_tab_at(int x, int y) const {
    if (pos_ == Pos::Hidden) return -1;
    const int x0 = side_tab_x();
    if (x < x0 || x >= x0 + kSideTabW || y < kSideTabY) return -1;
    const int row = (y - kSideTabY) / kStatzRowStep;
    if (row >= kStatzRows || (y - kSideTabY) % kStatzRowStep >= kSideTabH) return -1;
    return open_[size_t(row)] ? row : -1;
}

int SideBar::statz_row_of(int32_t grunt_id) const {
    for (int i = 0; i < kStatzRows; ++i)
        if (grunt_id && rows_[size_t(i)] == grunt_id) return i;
    return -1;
}

void SideBar::toggle_side_tab(int row, const Game& game) {
    if (row < 0 || row >= kStatzRows) return;
    GruntInfo g;
    const bool open = !open_[size_t(row)];
    if (open && !(rows_[size_t(row)] && game.grunt(rows_[size_t(row)], g))) return;
    open_[size_t(row)] = open;
    if (tab_ == Tab::Statz) toggle_sound_ = true;  // FUN_00504f90: Ton nur auf der Statz-Seite
}

bool SideBar::button_center(const std::string& name, int left, int& x, int& y) {
    left_ = left;
    for (const BarButton& b : kBarButtons)
        if (name == b.name) {
            x = left + b.x + kBarButtonSize / 2;
            y = b.y + kBarButtonSize / 2;
            return true;
        }
    if (name == "RESTORE") {
        x = view_w_ - kRestoreDx;
        y = view_h_ - kRestoreDy;
        return true;
    }
    if (name.compare(0, 6, "ARROW:") == 0) {
        x = left + kMidX + kStatzArrowX;
        y = bar_row_y(std::atoi(name.c_str() + 6), true);
        return true;
    }
    if (name.compare(0, 8, "SIDETAB:") == 0) {
        x = side_tab_x() + kSideTabW / 2;
        y = bar_row_y(std::atoi(name.c_str() + 8), true);
        return true;
    }
    // "BAR:<n>": n-te Gruntzeile (ab 0) der Statz- bzw. Battlez-Seite, "HEAD:<team>": Warlord-Kopf der Battlez-Seite.
    if (name.compare(0, 4, "BAR:") == 0) {
        x = left + kMidX;
        y = bar_row_y(std::atoi(name.c_str() + 4), tab_ == Tab::Statz);
        return true;
    }
    if (name.compare(0, 5, "HEAD:") == 0) {
        const int t = std::atoi(name.c_str() + 5);
        x = left + kMidX - 32 + 64 * (t % 2);
        y = kMidY - 35 + 62 * (t / 2);
        return true;
    }
    for (const TabInfo& t : kTabs)
        if (name == std::string("TAB:") + (t.dir + 5)) {  // "TABZ/GAMETAB" -> "GAMETAB"
            x = left + kMidX + t.dx;
            y = kMidY + kTabY;
            return true;
        }
    if (name == "DESTRUCT") {
        const Sprite* sp = img(kDestruct);
        x = left + kMidX + (sp ? sp->offset_x : 0);
        y = kMidY + kDestructY + (sp ? sp->offset_y : 0);
        return true;
    }
    for (const ButtonInfo& b : kButtons)
        if (name == b.name) {
            const Sprite* sp = img(b.dir);
            x = left + kMidX + (sp ? sp->offset_x : 0);
            y = kMidY + b.dy + (sp ? sp->offset_y : 0);
            return true;
        }
    return false;
}

std::string SideBar::chip_set(const std::string& item) {
    return chip("NORMCHIPZ", item);
}

bool SideBar::take_drop(int& slot, int& x, int& y) {
    if (drop_slot_ < 0) return false;
    slot = drop_slot_;
    x = drop_x_;
    y = drop_y_;
    drop_slot_ = -1;
    return true;
}

bool SideBar::shredder_at(int x, int y) {
    return tab_ == Tab::Resource && (hit("TABZ/RESOURCETAB/TOPSHREDDER", 0, kTopShredderY, x, y) ||
                                     hit("TABZ/RESOURCETAB/BOTTOMSHREDDER", 0, kBottomShredderY, x, y));
}

int SideBar::bar_row_y(int i, bool statz) {
    return kMidY + (statz ? kStatzFirstY + i * kStatzRowStep : kBattleFirstY + i * kBattleRowStep);
}

void SideBar::sync(const Game& game) {
    std::vector<int32_t> own;
    for (const GruntInfo& g : game.grunts())
        if (g.team == game.local_team()) own.push_back(g.id);
    // Wer stirbt, behält seine Zeile mit Totenkopf (Spielhilfe "Statz Page").
    for (int32_t& id : rows_)
        if (id && std::find(own.begin(), own.end(), id) == own.end() && !game.fallen(id)) id = 0;
    std::sort(own.begin(), own.end(), std::greater<int32_t>());
    for (const int32_t id : own) {
        if (std::find(rows_.begin(), rows_.end(), id) != rows_.end()) continue;
        auto free_row = std::find(rows_.begin(), rows_.end(), 0);
        // Ist keine Zeile mehr frei, weicht der erste Tote (vermutet).
        if (free_row == rows_.end())
            free_row = std::find_if(rows_.begin(), rows_.end(), [&](int32_t r) { return game.fallen(r); });
        if (free_row == rows_.end()) break;
        *free_row = id;
        open_[size_t(free_row - rows_.begin())] = false;
    }
    // Ein Side Tab geht mit seinem Grunt zu (FUN_004e9980).
    for (int i = 0; i < kStatzRows; ++i) {
        GruntInfo g;
        if (open_[size_t(i)] && !(rows_[size_t(i)] && game.grunt(rows_[size_t(i)], g))) open_[size_t(i)] = false;
    }
}

void SideBar::put_grunt(Surface& s, int32_t head_x, int y, int tool_x, int health, bool alive, const std::string& tool,
                        const std::string& toy) {
    const int head = head_icon(health, alive);
    put(s, "TABZ/STATZTAB/SMALLICONZ", head, head_x, y);
    if (const int t = tool_icon(tool)) put(s, "TABZ/STATZTAB/SMALLICONZ", t, tool_x, y);
    if (const int t = toy_icon(toy)) put(s, "TABZ/STATZTAB/SMALLICONZ", t, tool_x + 20, y);
}

void SideBar::draw_statz(Surface& s, const Game& game) {
    sync(game);
    const std::vector<int32_t> sel = game.selection();
    for (int row = 0; row < kStatzRows; ++row) {
        const int y = bar_row_y(row, true) - kMidY;
        // Leere Zeile: linkes Ende, zweimal Mitte, rechtes Ende; links davor der Pfeil des Seitenreiters.
        // Der Pfeil zeigt zum Spielfeld, offen zurück.
        const bool points_left = (pos_ == Pos::Left) != open_[size_t(row)];
        put(s, "TABZ/STATZTAB/ARROW", points_left ? kArrowLeftFrame : kArrowRightFrame, kStatzArrowX, y);
        put(s, "TABZ/STATZTAB/SMALLICONZ", kIconSlot0, -30, y);
        put(s, "TABZ/STATZTAB/SMALLICONZ", kIconSlot0 + 1, -10, y);
        put(s, "TABZ/STATZTAB/SMALLICONZ", kIconSlot0 + 1, 10, y);
        put(s, "TABZ/STATZTAB/SMALLICONZ", kIconSlot0 + 2, 30, y);
        GruntInfo g;
        if (!rows_[size_t(row)]) continue;
        if (!game.grunt(rows_[size_t(row)], g)) {
            if (game.fallen(rows_[size_t(row)])) put_grunt(s, -29, y, -10, 0, false, std::string(), std::string());
            continue;
        }
        if (std::find(sel.begin(), sel.end(), g.id) != sel.end())
            put(s, "TABZ/STATZTAB/SELECTEDBAR", 1 + int(game.time_ms() / 100 % 10), 0, y);
        put_grunt(s, -29, y, -10, g.health, g.alive, g.tool, g.toy);
        const auto it = groups_.find(g.id);
        if (it == groups_.end()) continue;
        int bits = 0, first = 0;
        for (int b = 0; b < 9; ++b)
            if (it->second & (1 << b)) {
                ++bits;
                if (!first) first = b + 1;
            }
        put(s, "TABZ/STATZTAB/SMALLICONZ", bits > 1 ? kIconStar : kIconDigit0 + first, 30, y);
    }
}

// Battlez-Seite: Gruntz eines Teams ohne Gruppe und Auswahl.
void SideBar::draw_battle_bars(Surface& s, const Game& game, int team) {
    int row = 0;
    for (const GruntInfo& g : game.grunts()) {
        if (g.team != team) continue;
        if (row >= kBattleRows) break;
        const int y = bar_row_y(row, false) - kMidY;
        for (int slot = 0; slot < 2; ++slot) put(s, "TABZ/STATZTAB/SMALLICONZ", kIconSlot0 + slot, 20 * slot, y);
        put_grunt(s, -20, y, 0, g.health, g.alive, g.tool, g.toy);
        ++row;
    }
}

void SideBar::draw_side_tabs(Surface& s, const Game& game) {
    if (pos_ == Pos::Hidden) return;
    sync(game);
    const bool right = pos_ == Pos::Right;
    const int cx = side_tab_x() + kSideTabW / 2;
    for (int row = 0; row < kStatzRows; ++row) {
        GruntInfo g;
        if (!open_[size_t(row)] || !game.grunt(rows_[size_t(row)], g)) continue;
        const int y = bar_row_y(row, true);
        if (const Sprite* sp = img(right ? "TABZ/STATZTAB/TABONLEFT" : "TABZ/STATZTAB/TABONRIGHT"))
            s.blit_anchored(*sp, cx, y);
        if (const Sprite* sp = img("TABZ/STATZTAB/SMALLICONZ", head_icon(g.health, g.alive)))
            s.blit_anchored(*sp, cx + (right ? 1 : -1), y);
    }
}

void SideBar::draw_restore(Surface& s) {
    if (const Sprite* sp = img(kRestoreSprite)) s.blit_anchored(*sp, view_w_ - kRestoreDx, view_h_ - kRestoreDy);
}

// Warlord heads 2 x 2: a click chooses the team (help "The Battlez Page": left click on the warlord). true: hit.
bool SideBar::press_warlord(const PointerInput& p, const Game& game) {
    for (int t = 0; t < 4; ++t)
        if (game.battle_team(t).in_game &&
            hit("TABZ/MULTIPLAYERTAB/HEAD1", -32 + 64 * (t % 2), -35 + 62 * (t / 2), p.x, p.y)) {
            view_team_ = t;
            return true;
        }
    return false;
}

// The arrows of the Statz page open and close side tabs. true: hit.
bool SideBar::press_statz_arrow(const PointerInput& p, const Game& game) {
    for (int row = 0; row < kStatzRows; ++row) {
        const int ax = left_ + kMidX + kStatzArrowX - kArrowW / 2, y = bar_row_y(row, true) - kRowHalfH;
        if (p.x >= ax && p.x < ax + kArrowW && p.y >= y && p.y < y + 2 * kRowHalfH) {
            toggle_side_tab(row, game);
            return true;
        }
    }
    return false;
}

// The Statz page and the Battlez page: rows of Gruntz.
void SideBar::press_grunt_rows(const PointerInput& p, const Game& game, int64_t now_ms) {
    const bool statz = tab_ == Tab::Statz;
    if (!statz && press_warlord(p, game)) return;
    if (statz && press_statz_arrow(p, game)) return;
    std::vector<int32_t> ids;
    if (statz)
        ids.assign(rows_.begin(), rows_.end());
    else
        for (const GruntInfo& g : game.grunts())
            if (g.team == view_team_ && int(ids.size()) < kBattleRows) ids.push_back(g.id);
    for (int row = 0; row < int(ids.size()); ++row) {
        const int y = bar_row_y(row, statz), half = statz ? 40 : 30;
        if (p.x >= left_ + kMidX - half && p.x < left_ + kMidX + half && p.y >= y - 9 && p.y < y + 9) {
            GruntInfo g;
            // Only the own rows select and have the Grunt camera; the Battlez page only centres.
            if (ids[size_t(row)] && game.grunt(ids[size_t(row)], g) && g.alive)
                click_ = GruntClick{g.id, statz, statz && double_click(kTargetRow + row, now_ms)};
            return;
        }
    }
}

// A left press on the bar itself (not hidden, not on a side tab).
SideBar::Action SideBar::press_bar(const PointerInput& p, const Game& game, int64_t now_ms) {
    for (const BarButton& b : kBarButtons)
        if (p.x >= left_ + b.x && p.x < left_ + b.x + kBarButtonSize && p.y >= b.y && p.y < b.y + kBarButtonSize) {
            want(b.pos);
            return Action::None;
        }
    for (const TabInfo& t : kTabs)
        if (hit(t.dir, t.dx, kTabY, p.x, p.y)) {
            if (t.tab != Tab::Multiplayer || game.is_battle())
                tab_ = t.tab;  // grey in a single game, in Battlez the Battlez page
            return Action::None;
        }
    if (tab_ == Tab::Gruntz) {
        for (int i = 0; i < Game::kOvens; ++i)
            if (game.oven(i) && hit("TABZ/GRUNTZTAB/GRUNTOVEN", kOvenX, kOvenY + i * kOvenStep, p.x, p.y)) {
                oven_press_ = i;
                break;
            }
        return Action::None;
    }
    if (tab_ == Tab::Resource) {
        const std::vector<std::string> slots = game.machine_slots();
        for (int i = 0; i < int(slots.size()); ++i)
            if (!slots[size_t(i)].empty() && game.time_ms() - game.machine_slot_time(i) >= kChipFallMs &&
                hit(chip("NORMCHIPZ", slots[size_t(i)]), slot_dx(i), slot_dy(i), p.x, p.y)) {
                drag_slot_ = i;
                return Action::None;
            }
    }
    if (tab_ == Tab::Statz || tab_ == Tab::Multiplayer) {
        press_grunt_rows(p, game, now_ms);
        return Action::None;
    }
    if (tab_ != Tab::Game) return Action::None;
    for (const ButtonInfo& b : kButtons)
        if (hit(b.dir, 0, b.dy, p.x, p.y)) return b.action;
    // Game help "Destruct Button": only in Questz, one left click is enough.
    if (!game.is_battle() && hit(kDestruct, 0, kDestructY, p.x, p.y)) return Action::Destruct;
    return Action::None;
}

SideBar::Action SideBar::update(const PointerInput& p, int left, const Game& game, int64_t now_ms) {
    left_ = left;
    sync(game);
    mouse_x_ = p.x;
    mouse_y_ = p.y;
    const bool press = p.left && !was_left_, release = !p.left && was_left_;
    const bool right_press = p.right && !was_right_;
    was_left_ = p.left;
    was_right_ = p.right;
    if (!p.left) holds_left_ = false;
    if (!p.right) holds_right_ = false;
    // Before all returns: a dragged chip falls over a side tab too.
    if (release && drag_slot_ >= 0) {
        drop_slot_ = drag_slot_;
        drop_x_ = p.x;
        drop_y_ = p.y;
        drag_slot_ = -1;
    }
    if (pos_ == Pos::Hidden) {
        const int dx = p.x - (view_w_ - kRestoreDx), dy = p.y - (view_h_ - kRestoreDy);
        if (press && dx >= -kRestoreW / 2 && dx < kRestoreW / 2 && dy >= -kRestoreH / 2 && dy < kRestoreH / 2) {
            holds_left_ = true;
            if (double_click(kTargetRestore, now_ms)) want(restore_);
        }
        return Action::None;
    }
    if (const int row = side_tab_at(p.x, p.y); row >= 0) {
        if (press) {
            holds_left_ = true;
            click_ = GruntClick{rows_[size_t(row)], true, double_click(kTargetTab + row, now_ms)};
        }
        if (right_press) {
            holds_right_ = true;
            toggle_side_tab(row, game);
            cam_stop_ = true;
        }
        return Action::None;
    }
    if (!press || p.x < left || p.x >= left + kWidth) return Action::None;
    return press_bar(p, game, now_ms);
}

void SideBar::draw_gruntz_tab(Surface& s, const Game& game, const std::string& team) {
    put(s, "TABZ/GRUNTZTAB/WELLGOO", 2, 40, 199, team);
    // Goo in the well: the upper picture 45 pixels higher per puddle sucked up (Dizgruntled cuts it to this height;
    // here it stands whole, only higher, an own simplification). The well shows no more than full (4), even if new goo
    // came in during the cooking.
    if (const int goo = (std::min)(game.goo(), 4); goo > 0)
        put(s, "TABZ/GRUNTZTAB/WELLGOO", 1, 40, 197 - goo * 45 / 2, team);
    // Battlez: the well fills by itself, 0 to 100 (at 100 a Grunt is baked); full height like four puddles.
    else if (game.is_battle())
        if (const int well = game.battle_team(game.local_team()).well; well > 0)
            put(s, "TABZ/GRUNTZTAB/WELLGOO", 1, 40, 197 - well * 90 / 100, team);
    int taken = -1;  // oven of the Grunt at the pointer
    if (carried_) {
        if (carried_oven_ >= 0 && game.oven(carried_oven_)) taken = carried_oven_;
        for (int i = 0; i < Game::kOvens && taken < 0; ++i)
            if (game.oven(i)) taken = i;
    }
    for (int i = 0; i < Game::kOvens; ++i)
        put(s, "TABZ/GRUNTZTAB/GRUNTOVEN", i != taken && game.oven(i) ? 26 : 1, kOvenX, kOvenY + i * kOvenStep, team);
    put(s, "TABZ/GRUNTZTAB/WELL", 1, 34, 91);
    put(s, "TABZ/GRUNTZTAB/WELLTEXT", 1, 40, 228);
    put(s, "TABZ/GRUNTZTAB/TITLETEXT", 1, kTitleX, kTitleY);
    put(s, "TABZ/GRUNTZTAB/OVENZTEXT", 1, -34, -39);
}

void SideBar::draw_resource_tab(Surface& s, const Game& game, const std::string& team) {
    // Order by Dizgruntled zIndex: backgrounds, machine, chips, shredder below, frame on top.
    put(s, "TABZ/RESOURCETAB/UPPERBACKGROUND", 1, 0, 42);
    put(s, "TABZ/RESOURCETAB/MAINBACKGROUND", 1, 0, 140);
    put(s, "TABZ/RESOURCETAB/MACHINEBACKGROUND", 1, -56, -15);
    put(s, "TABZ/RESOURCETAB/TOPSHREDDER", 1, 0, kTopShredderY);
    put(s, "TABZ/RESOURCETAB/TITLETEXT", 1, kTitleX, kTitleY);
    put(s, "TABZ/RESOURCETAB/WINDOWBACKGROUND", 1, kNextDx, kNextDy);
    const std::string next = game.next_megaphone_item();
    if (!next.empty()) put(s, chip("GREYCHIPZ", next), 1, kNextDx, kNextDy);
    put(s, "TABZ/RESOURCETAB/MACHINE", kJarFrame, kJarDx, kJarDy, team);
    put(s, "TABZ/RESOURCETAB/MACHINE", 1, -47, -15, team);
    const std::vector<std::string> slots = game.machine_slots();
    for (int i = 0; i < int(slots.size()); ++i) {
        if (slots[size_t(i)].empty() || i == drag_slot_) continue;
        // A new chip falls from the top onto the belts and its place in 1000 ms (Dizgruntled tween, linear).
        const uint32_t age = game.time_ms() - game.machine_slot_time(i);
        const int dy =
            age >= kChipFallMs ? slot_dy(i) : kChipStartY + (slot_dy(i) - kChipStartY) * int(age) / int(kChipFallMs);
        put(s, chip("NORMCHIPZ", slots[size_t(i)]), 1, slot_dx(i), dy);
    }
    put(s, "TABZ/RESOURCETAB/BOTTOMSHREDDER", 1, 0, kBottomShredderY);
    put(s, "TABZ/RESOURCETAB/FRAMEWORK", 1, 0, 140);
}

void SideBar::draw_game_tab(Surface& s, int warpstones) {
    put(s, "TABZ/GAMETAB/WARPSTONE", 1, 0, -176);
    // Pieces 1 to 3 measured to the pixel on the running original (card 3521). Piece 4 is never seen at the start of
    // a level: position after Dizgruntled, unchecked.
    const int stones[4][2] = {{-27, -199}, {26, -201}, {-25, -154}, {26, -156}};
    for (int i = 0; i < 4 && i < warpstones; ++i) put(s, "TABZ/GAMETAB/WARPSTONE", 2 + i, stones[i][0], stones[i][1]);
    put(s, "TABZ/GAMETAB/TITLETEXT", 1, kTitleX, kTitleY);
    if (lost_) {
        put(s, "TABZ/GAMETAB/MISSIONSTATUS", 2, 0, kMissionStatusY);
        return;
    }
    for (const ButtonInfo& b : kButtons) {
        const char* dir = b.action == Action::Pause && paused_ ? "TABZ/GAMETAB/RESUME" : b.dir;
        put(s, dir, hit(dir, 0, b.dy, mouse_x_, mouse_y_) ? 2 : 1, 0, b.dy);
    }
    put(s, kDestruct, 1, 0, kDestructY);
}

// Battlez page: four warlord heads, the chosen team behind them brighter; below them the Gruntz of this team.
void SideBar::draw_multiplayer_tab(Surface& s, const Game& game) {
    put(s, "TABZ/MULTIPLAYERTAB/TITLETEXT", 1, kTitleX, kTitleY);
    for (int t = 0; t < 4; ++t)
        if (game.battle_team(t).in_game)
            put(s, std::string("TABZ/MULTIPLAYERTAB/HEAD") + char('1' + t), t == view_team_ ? 2 : 1, -32 + 64 * (t % 2),
                -35 + 62 * (t / 2));
    draw_battle_bars(s, game, view_team_);
}

void SideBar::draw(Surface& s, int left, const Game& game, int warpstones) {
    left_ = left;
    // Black below the frame (Dizgruntled puts a black area behind the tabs), below 480 pixels too.
    s.fill_rect(left, 0, kWidth, s.height(), rgb(0, 0, 0));
    put(s, "MAINBAR", 1, 0, 0);
    // Picture 3 chosen, 1 else; the multiplayer tab is grey in a single game (picture 4, after the project owner's
    // recording of the original 06.12.2026).
    for (const TabInfo& t : kTabs)
        put(s, t.dir, t.tab == Tab::Multiplayer && !game.is_battle() ? 4 : t.tab == tab_ ? 3 : 1, t.dx, kTabY);

    const std::string team = team_color_name(game.local_team());  // parts in the colour of the own team
    switch (tab_) {
        case Tab::Gruntz:
            draw_gruntz_tab(s, game, team);
            break;
        case Tab::Resource:
            draw_resource_tab(s, game, team);
            break;
        case Tab::Game:
            draw_game_tab(s, warpstones);
            break;
        case Tab::Statz:
            put(s, "TABZ/STATZTAB/TITLETEXT", 1, kTitleX, kTitleY);
            draw_statz(s, game);
            break;
        case Tab::Multiplayer:
            draw_multiplayer_tab(s, game);
            break;
        default:
            break;
    }
}

}  // namespace gruntz
