#include "flow/side_bar.h"

#include <cstdio>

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

SideBar::Action SideBar::update(const PointerInput& p, int left) {
    left_ = left;
    mouse_x_ = p.x;
    mouse_y_ = p.y;
    const bool press = p.left && !was_left_;
    was_left_ = p.left;
    if (!press || p.x < left) return Action::None;
    for (const TabInfo& t : kTabs)
        if (hit(t.dir, t.dx, kTabY, p.x, p.y)) {
            tab_ = t.tab;
            return Action::None;
        }
    if (tab_ != Tab::Game) return Action::None;
    if (hit(kButtons[0].dir, 0, kButtons[0].dy, p.x, p.y)) return Action::Pause;
    if (hit(kButtons[3].dir, 0, kButtons[3].dy, p.x, p.y)) return Action::Quit;
    return Action::None;
}

void SideBar::draw(Surface& s, int left, const Game& game, int warpstones) {
    left_ = left;
    // Unter dem Rahmen schwarz (Dizgruntled legt eine schwarze Fläche hinter die Reiter), unter 480 Pixeln auch.
    s.fill_rect(left, 0, kWidth, s.height(), rgb(0, 0, 0));
    put(s, "MAINBAR", 1, 0, 0);
    for (const TabInfo& t : kTabs) put(s, t.dir, t.tab == tab_ ? 3 : 1, t.dx, kTabY);

    switch (tab_) {
    case Tab::Gruntz: {
        put(s, "TABZ/GRUNTZTAB/WELLGOO", 2, 41, 200, kTeam);
        // Goo im Brunnen: das obere Bild je aufgesaugter Pfütze 45 Pixel höher (Dizgruntled schneidet es auf
        // diese Höhe zu; hier steht es ganz, nur höher, eigene Vereinfachung).
        if (const int goo = game.goo(); goo > 0) put(s, "TABZ/GRUNTZTAB/WELLGOO", 1, 41, 198 - goo * 45 / 2, kTeam);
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
        put(s, "TABZ/RESOURCETAB/MACHINE", 1, -47, -15, kTeam);
        const std::string next = game.next_megaphone_item();
        if (!next.empty()) put(s, chip("GREYCHIPZ", next), 1, 4, -12);
        const std::vector<std::string> slots = game.machine_slots();
        for (size_t i = 0; i < slots.size(); ++i) {
            if (slots[i].empty()) continue;
            const int y = int(i) % 4, x = int(i) / 4;
            put(s, chip("NORMCHIPZ", slots[i]), 1, -39 + 42 * x, 188 - 34 * y);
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
    default:
        break;
    }
}

}  // namespace gruntz
