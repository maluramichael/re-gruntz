#include "flow/side_bar.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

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
const char kTeam[] = "ORANGE";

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
constexpr int kTabY = -88;

struct ButtonInfo {
    const char* name;
    const char* dir;
    int dy;
};
const ButtonInfo kButtons[] = {{"PAUSE", "TABZ/GAMETAB/PAUSE", -15},
                               {"SAVE", "TABZ/GAMETAB/SAVE", 25},
                               {"LOAD", "TABZ/GAMETAB/LOAD", 65},
                               {"QUIT", "TABZ/GAMETAB/QUIT", 180}};

// Platz i der Maschine: Spalte i / 4 (Werkzeuge, Spielzeuge, Rest), Zeile i % 4 von unten (Dizgruntled SLOT_COUNT).
int slot_dx(int i) { return -39 + 42 * (i / 4); }
int slot_dy(int i) { return 188 - 34 * (i % 4); }
// Statz- und Battlez-Seite (Karte 3441): Bilder aus TABZ/STATZTAB (Zeile 80 x 18: vier Plätze zu 20 Pixeln) und
// MULTIPLAYERTAB (Zeile 60 x 18, drei Plätze). SMALLICONZ: 1 bis 22 Werkzeuge in der Reihenfolge von Pickup.ts, 23 bis 32
// Spielzeuge, 33 bis 35 dunkle Plätze, 36 grüner, 37 gelber, 38 roter Kopf, 39 Totenkopf, 41 bis 49 Ziffern 1 bis 9, 50 Stern.
// Lage der Zeilen und die Schadensgrenzen für Grün, Gelb und Rot sind eigene Wahl (am Original nicht gemessen).
constexpr int kBarRowStep = 19, kStatzFirstY = -25, kBattleFirstY = 100, kBarRows = 13;
constexpr int kIconTool0 = 1, kIconToy0 = 23, kIconSlot0 = 33, kIconHeadGreen = 36, kIconSkull = 39, kIconDigit0 = 40, kIconStar = 50;
const char* const kStatzTools[] = {"BOMB",   "BOOMERANG", "BRICK", "CLUB", "GAUNTLETZ", "GLOVEZ",   "GOOBER", "GRAVITYBOOTZ", "GUNHAT", "NERFGUN", "ROCK",
                                   "SHIELD", "SHOVEL",    "SPRING", "SPY", "SWORD",     "TIMEBOMB", "TOOB",    "WAND",  "WARPSTONE",    "WELDER", "WINGZ"};
const char* const kStatzToys[] = {"BABYWALKER", "BEACHBALL", "BIGWHEEL", "GOKART", "JACKINTHEBOX", "JUMPROPE", "POGOSTICK", "SCROLL", "SQUEAKTOY", "YOYO"};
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
constexpr int kChipStartY = 38;     // Chips fallen von hier auf ihren Platz (Dizgruntled tween)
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

bool SideBar::button_center(const std::string& name, int left, int& x, int& y) {
    left_ = left;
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
    for (const ButtonInfo& b : kButtons)
        if (name == b.name) {
            const Sprite* sp = img(b.dir);
            x = left + kMidX + (sp ? sp->offset_x : 0);
            y = kMidY + b.dy + (sp ? sp->offset_y : 0);
            return true;
        }
    return false;
}

std::string SideBar::chip_set(const std::string& item) { return chip("NORMCHIPZ", item); }

bool SideBar::take_drop(int& slot, int& x, int& y) {
    if (drop_slot_ < 0) return false;
    slot = drop_slot_;
    x = drop_x_;
    y = drop_y_;
    drop_slot_ = -1;
    return true;
}

int SideBar::bar_row_y(int i, bool statz) const { return kMidY + (statz ? kStatzFirstY : kBattleFirstY) + i * kBarRowStep; }

// Zeilen der Gruntz eines Teams: Statz (statz = true) mit Gruppe und Auswahl, Battlez ohne beides.
void SideBar::draw_grunt_bars(Surface& s, const Game& game, int team, bool statz) {
    const std::vector<int32_t> sel = game.selection();
    int row = 0;
    for (const GruntInfo& g : game.grunts()) {
        if (g.team != team) continue;
        if (row >= kBarRows) break;
        const int y = bar_row_y(row, statz) - kMidY;
        const int x0 = statz ? -30 : -20;  // Mitte des ersten Platzes
        const bool selected = statz && std::find(sel.begin(), sel.end(), g.id) != sel.end();
        if (selected) put(s, "TABZ/STATZTAB/SELECTEDBAR", 1 + int(game.time_ms() / 100 % 10), 0, y);
        const int head = !g.alive ? kIconSkull : g.health > 13 ? kIconHeadGreen : g.health > 6 ? kIconHeadGreen + 1 : kIconHeadGreen + 2;
        put(s, "TABZ/STATZTAB/SMALLICONZ", head, x0, y);
        for (int slot = 0; slot < (statz ? 3 : 2); ++slot) put(s, "TABZ/STATZTAB/SMALLICONZ", kIconSlot0 + slot, x0 + 20 * (slot + 1), y);
        if (const int t = tool_icon(g.tool)) put(s, "TABZ/STATZTAB/SMALLICONZ", t, x0 + 20, y);
        if (const int t = toy_icon(g.toy)) put(s, "TABZ/STATZTAB/SMALLICONZ", t, x0 + 40, y);
        if (statz) {
            const auto it = groups_.find(g.id);
            if (it != groups_.end()) {
                int bits = 0, first = 0;
                for (int b = 0; b < 9; ++b)
                    if (it->second & (1 << b)) {
                        ++bits;
                        if (!first) first = b + 1;
                    }
                put(s, "TABZ/STATZTAB/SMALLICONZ", bits > 1 ? kIconStar : kIconDigit0 + first, x0 + 60, y);
            }
        }
        ++row;
    }
}

SideBar::Action SideBar::update(const PointerInput& p, int left, const Game& game) {
    left_ = left;
    mouse_x_ = p.x;
    mouse_y_ = p.y;
    const bool press = p.left && !was_left_, release = !p.left && was_left_;
    was_left_ = p.left;
    if (release && drag_slot_ >= 0) {
        drop_slot_ = drag_slot_;
        drop_x_ = p.x;
        drop_y_ = p.y;
        drag_slot_ = -1;
    }
    if (!press || p.x < left) return Action::None;
    for (const TabInfo& t : kTabs)
        if (hit(t.dir, t.dx, kTabY, p.x, p.y)) {
            if (t.tab != Tab::Multiplayer || game.is_battle()) tab_ = t.tab;  // im Einzelspiel grau, in Battlez die Battlez-Seite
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
        const bool statz = tab_ == Tab::Statz;
        if (!statz) {
            // Warlord-Köpfe 2 x 2: Klick wählt das Team (Hilfe "The Battlez Page": Linksklick auf den Warlord).
            for (int t = 0; t < 4; ++t)
                if (game.battle_team(t).in_game && hit("TABZ/MULTIPLAYERTAB/HEAD1", -32 + 64 * (t % 2), -35 + 62 * (t / 2), p.x, p.y)) {
                    view_team_ = t;
                    return Action::None;
                }
        }
        const int team = statz ? 0 : view_team_;
        int row = 0;
        for (const GruntInfo& g : game.grunts()) {
            if (g.team != team) continue;
            if (row >= kBarRows) break;
            const int y = bar_row_y(row, statz), half = statz ? 40 : 30;
            if (p.x >= left + kMidX - half && p.x < left + kMidX + half && p.y >= y - 9 && p.y < y + 9) {
                if (g.alive) center_id_ = g.id;
                return Action::None;
            }
            ++row;
        }
        return Action::None;
    }
    if (tab_ != Tab::Game) return Action::None;
    if (hit(kButtons[0].dir, 0, kButtons[0].dy, p.x, p.y)) return Action::Pause;
    if (hit(kButtons[1].dir, 0, kButtons[1].dy, p.x, p.y)) return Action::Save;
    if (hit(kButtons[2].dir, 0, kButtons[2].dy, p.x, p.y)) return Action::Load;
    if (hit(kButtons[3].dir, 0, kButtons[3].dy, p.x, p.y)) return Action::Quit;
    return Action::None;
}

void SideBar::draw(Surface& s, int left, const Game& game, int warpstones) {
    left_ = left;
    // Unter dem Rahmen schwarz (Dizgruntled legt eine schwarze Fläche hinter die Reiter), unter 480 Pixeln auch.
    s.fill_rect(left, 0, kWidth, s.height(), rgb(0, 0, 0));
    put(s, "MAINBAR", 1, 0, 0);
    // Bild 3 gewählt, 1 sonst; der Mehrspieler-Reiter ist im Einzelspiel grau (Bild 4, nach Projektinhabers Aufnahme des
    // Originals 06.12.2026).
    for (const TabInfo& t : kTabs) put(s, t.dir, t.tab == Tab::Multiplayer && !game.is_battle() ? 4 : t.tab == tab_ ? 3 : 1, t.dx, kTabY);

    switch (tab_) {
    case Tab::Gruntz: {
        put(s, "TABZ/GRUNTZTAB/WELLGOO", 2, 41, 200, kTeam);
        // Goo im Brunnen: das obere Bild je aufgesaugter Pfütze 45 Pixel höher (Dizgruntled schneidet es auf
        // diese Höhe zu; hier steht es ganz, nur höher, eigene Vereinfachung).
        if (const int goo = game.goo(); goo > 0) put(s, "TABZ/GRUNTZTAB/WELLGOO", 1, 41, 198 - goo * 45 / 2, kTeam);
        // Battlez: der Brunnen füllt sich von selbst, 0 bis 100 (bei 100 backt ein Grunt); volle Höhe wie vier Pfützen.
        else if (game.is_battle())
            if (const int well = game.battle_team(0).well; well > 0) put(s, "TABZ/GRUNTZTAB/WELLGOO", 1, 41, 198 - well * 90 / 100, kTeam);
        for (int i = 0; i < 4; ++i) put(s, "TABZ/GRUNTZTAB/GRUNTOVEN", game.oven(i) ? 26 : 1, -32, 20 + i * 60, kTeam);
        put(s, "TABZ/GRUNTZTAB/WELLTEXT", 1, 32, 114);
        put(s, "TABZ/GRUNTZTAB/WELL", 1, 35, 92);
        put(s, "TABZ/GRUNTZTAB/TITLETEXT", 1, -20, -57);
        put(s, "TABZ/GRUNTZTAB/OVENZTEXT", 1, -50, -20);
        break;
    }
    case Tab::Resource: {
        // Reihenfolge nach Dizgruntled zIndex: Hintergründe, Maschine, Chips, Schredder unten, Rahmen oben.
        put(s, "TABZ/RESOURCETAB/UPPERBACKGROUND", 1, 0, 42);
        put(s, "TABZ/RESOURCETAB/MAINBACKGROUND", 1, 0, 140);
        put(s, "TABZ/RESOURCETAB/MACHINEBACKGROUND", 1, -56, -15);
        put(s, "TABZ/RESOURCETAB/TOPSHREDDER", 1, 0, 214);
        put(s, "TABZ/RESOURCETAB/TITLETEXT", 1, -20, -57);
        put(s, "TABZ/RESOURCETAB/WINDOWBACKGROUND", 1, kNextDx, kNextDy);
        const std::string next = game.next_megaphone_item();
        if (!next.empty()) put(s, chip("GREYCHIPZ", next), 1, kNextDx, kNextDy);
        put(s, "TABZ/RESOURCETAB/MACHINE", kJarFrame, kJarDx, kJarDy, kTeam);
        put(s, "TABZ/RESOURCETAB/MACHINE", 1, -47, -15, kTeam);
        const std::vector<std::string> slots = game.machine_slots();
        for (int i = 0; i < int(slots.size()); ++i) {
            if (slots[size_t(i)].empty() || i == drag_slot_) continue;
            // Neuer Chip fällt in 1000 ms von oben auf die Bänder und seinen Platz (Dizgruntled tween, linear).
            const uint32_t age = game.time_ms() - game.machine_slot_time(i);
            const int dy = age >= kChipFallMs ? slot_dy(i) : kChipStartY + int((slot_dy(i) - kChipStartY) * int(age) / int(kChipFallMs));
            put(s, chip("NORMCHIPZ", slots[size_t(i)]), 1, slot_dx(i), dy);
        }
        put(s, "TABZ/RESOURCETAB/BOTTOMSHREDDER", 1, 0, 228);
        put(s, "TABZ/RESOURCETAB/FRAMEWORK", 1, 0, 140);
        break;
    }
    case Tab::Game: {
        put(s, "TABZ/GAMETAB/WARPSTONE", 1, 0, -177);
        const int stones[4][2] = {{-27, -199}, {26, -204}, {-26, -152}, {26, -157}};
        for (int i = 0; i < 4 && i < warpstones; ++i) put(s, "TABZ/GAMETAB/WARPSTONE", 2 + i, stones[i][0], stones[i][1]);
        put(s, "TABZ/GAMETAB/TITLETEXT", 1, -20, -57);
        for (const ButtonInfo& b : kButtons) put(s, b.dir, hit(b.dir, 0, b.dy, mouse_x_, mouse_y_) ? 2 : 1, 0, b.dy);
        put(s, "TABZ/GAMETAB/DESTRUCT", 1, 0, 218);
        break;
    }
    case Tab::Statz:
        put(s, "TABZ/STATZTAB/TITLETEXT", 1, -20, -57);
        draw_grunt_bars(s, game, 0, true);
        break;
    case Tab::Multiplayer: {
        // Battlez-Seite: vier Warlord-Köpfe, der gewählte Team dahinter heller; darunter die Gruntz dieses Teams.
        put(s, "TABZ/MULTIPLAYERTAB/TITLETEXT", 1, -20, -57);
        for (int t = 0; t < 4; ++t)
            if (game.battle_team(t).in_game) put(s, std::string("TABZ/MULTIPLAYERTAB/HEAD") + char('1' + t), t == view_team_ ? 2 : 1, -32 + 64 * (t % 2), -35 + 62 * (t / 2));
        draw_grunt_bars(s, game, view_team_, false);
        break;
    }
    default:
        break;
    }
}

}  // namespace gruntz
