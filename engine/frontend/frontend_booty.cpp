// The booty screen after a level, and the statistics of a Battlez game.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "frontend/button.h"
#include "frontend/font.h"
#include "frontend/frontend.h"
#include "scene/sprite_cache.h"

namespace gruntz {

namespace {

// The booty screen of the original: docs/module-frontend.md, "Booty screen" (Gruntz.exe 1.01, class CBootyState from
// 0x00418840 on). All places are pixels in 640x480, texts stand in the middle of their rectangle.
constexpr int kTickMs = 33;        // one step of the original, 0x0041c220
constexpr int kFlightTicks = 100;  // until the radius of the spiral is 0
constexpr int kPerfectLeft = -130, kPerfectRight = 769, kPerfectY = 240, kPerfectStep = 10;
constexpr int kLetterX[4] = {420, 475, 530, 585}, kLetterY = 220;
constexpr int kStoneX[4] = {472, 525, 474, 525}, kStoneY[4] = {101, 98, 146, 144};
struct TextBox {
    int x, y, w, h;
    constexpr TextBox moved(int dx, int dy) const { return {x + dx, y + dy, w, h}; }
};
constexpr TextBox kTitleRect{0, 36, 490, 64};
constexpr TextBox kQuestTextRect{404, 230, 207, 250}, kTrainingTextRect{404, 170, 207, 310};

struct Row {
    const char* label;
    TextBox label_rect, value_rect;
    int icon_x, icon_y;
    const char *images, *ani, *color;  // ani "": every picture for 100 ms (CYCLE100.ANI)
};
constexpr Row kQuestRows[8] = {
    {"Time:", {105, 106, 85, 49}, {245, 92, 172, 70}, 234, 128, "GAME/IMAGEZ/INGAMEICONZ/POWERUPZ/STOPWATCH", "", ""},
    {"Survivorz:",
     {26, 149, 156, 50},
     {245, 135, 172, 70},
     236,
     174,
     "GRUNTZ/IMAGEZ/EXITZ",
     "GAME/ANIZ/GRUNTFLEX.ANI",
     "ORANGE"},
    {"Deathz:",
     {72, 192, 115, 48},
     {245, 180, 172, 70},
     235,
     227,
     "GRUNTZ/IMAGEZ/NORMALGRUNT/DEATH",
     "GAME/ANIZ/GRUNTTWITCH.ANI",
     "ORANGE"},
    {"Toolz:",
     {87, 238, 98, 50},
     {245, 227, 172, 70},
     233,
     267,
     "GAME/IMAGEZ/INGAMEICONZ/TOOLZ/GAUNTLETZ",
     "",
     "ORANGE"},
    {"Toyz:",
     {94, 281, 91, 51},
     {245, 266, 172, 74},
     233,
     303,
     "GAME/IMAGEZ/INGAMEICONZ/TOYZ/BEACHBALLZ",
     "",
     "ORANGE"},
    {"Powerupz:",
     {31, 324, 151, 50},
     {245, 310, 172, 70},
     231,
     345,
     "GAME/IMAGEZ/INGAMEICONZ/POWERUPZ/ROIDZ",
     "",
     "ORANGE"},
    {"Coinz:", {89, 360, 92, 51}, {245, 351, 172, 70}, 232, 380, "GAME/IMAGEZ/INGAMEICONZ/POWERUPZ/COIN", "", "ORANGE"},
    {"Secretz:",
     {59, 400, 121, 49},
     {245, 392, 172, 70},
     233,
     424,
     "GAME/IMAGEZ/WORMHOLE",
     "GAME/ANIZ/TELEPORTER.ANI",
     "#0088FF"},
};

// Yellow with a black shadow, wrapped, in the middle of the rectangle (0x00515a60). draw_prompt keeps 20 pixels free
// on both sides, the original does not here.
void draw_text(Surface& s, const BitmapFont* f, const std::string& text, const TextBox& r) {
    if (f && !text.empty()) draw_prompt(s, *f, text, r.x - 20, r.y, r.w + 40, r.h);
}

std::string value_text(const BootyCounts& c, int row) {
    auto of = [](int found, int total) {
        return std::to_string((std::min)(found, total)) + " of " + std::to_string(total);
    };
    switch (row) {
        case 0: {
            const int s = (std::max)(0, c.time_ms) / 1000;
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%d:%02d", s / 60, s % 60);
            return buf;
        }
        case 1:
            return std::to_string(c.survivors);
        case 2:
            return std::to_string(c.deaths);
        case 3:
            return of(c.tools, c.tools_total);
        case 4:
            return of(c.toys, c.toys_total);
        case 5:
            return of(c.powerups, c.powerups_total);
        case 6:
            return of(c.coins, c.coins_total);
        default:
            return of(c.secrets, c.secrets_total);
    }
}

bool all_rewards(const BootyStats& s) {
    return s.coins >= s.coins_total && s.secrets >= s.secrets_total && int(s.letters.size()) >= s.letters_total;
}

// 0x004fcea0: everything the level holds, and its letter.
bool perfect_run(const BootyStats& s) {
    return all_rewards(s) && !s.letters.empty() && s.tools >= s.tools_total && s.toys >= s.toys_total &&
           s.powerups >= s.powerups_total;
}

}  // namespace

void Frontend::show_booty(const BootyStats& stats) {
    booty_ = stats;
    state_ = State::Booty;
    area_ = area_of(stats.level_path);
    time_ms_ = 0;
    buttons_.clear();
    hover_ = pressed_ = -1;
    booty_world_ms_ = -1;
    const bool show = stats.won && !stats.battle;
    booty_landed_ = !show;
    booty_land_ms_ = show ? kFlightTicks * kTickMs : 0;
    if (show)
        sound("STATEZ/BOOTY/SOUNDZ/WARP.WAV");
    else
        // After a defeat the original comes here only by the key S of the dialog (flow/lost_dialog.h). What it shows
        // then is not known: own choice.
        sound(stats.battle && all_rewards(stats) ? "STATEZ/BOOTY/SOUNDZ/PERFECT.WAV"
                                                 : "STATEZ/BOOTY/SOUNDZ/FANFARE.WAV");
}

void Frontend::update_booty() {
    if (booty_landed_ || time_ms_ < booty_land_ms_) return;
    booty_landed_ = true;
    sound("STATEZ/BOOTY/SOUNDZ/BOOM.WAV");
    if (perfect_run(booty_)) sound("STATEZ/BOOTY/SOUNDZ/PERFECT.WAV");
}

// 0x0041ce70: the first click ends the flight, the next one shows the numbers of the area.
bool Frontend::click_booty() {
    if (!booty_landed_) {
        booty_land_ms_ = time_ms_;
        update_booty();
        return false;
    }
    if (booty_.world && booty_world_ms_ < 0) {
        booty_world_ms_ = time_ms_;
        sound("GRUNTZ/SOUNDZ/WANDGRUNT/WANDZGRUNTI3A.WAV");
        return false;
    }
    return true;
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
    if (const Sprite* b = pcx("STATEZ/BOOTY/SCREENZ/BG.PCX")) s.blit(*b, ox, oy);
    if (booty_landed_) {
        draw_text(s, font_large_.get(),
                  !booty_.won            ? "Booty!"
                  : booty_world_ms_ >= 0 ? "World Completed!"
                                         : "Level Completed!",
                  kTitleRect.moved(ox, oy));
        draw_booty_rows(s, ox, oy);
        draw_text(s, font_small_.get(), booty_text(), (area_ == 0 ? kTrainingTextRect : kQuestTextRect).moved(ox, oy));
        draw_booty_letters(s, ox, oy);
    }
    if (booty_.won) draw_warpstones(s, ox, oy);
    // "Perfect" crosses the screen once (0x0041c100).
    const int x = kPerfectLeft + (time_ms_ - booty_land_ms_) / kTickMs * kPerfectStep;
    if (booty_.won && booty_landed_ && x <= kPerfectRight && perfect_run(booty_))
        if (const Sprite* p = sprites_.image("STATEZ/BOOTY/IMAGEZ/PERFECT/PERFECT.PID"))
            s.blit_anchored(*p, ox + x, oy + kPerfectY);
}

void Frontend::draw_booty_rows(Surface& s, int ox, int oy) {
    const BootyCounts& counts = booty_world_ms_ >= 0 ? *booty_.world : booty_;
    for (int i = 0; i < 8; ++i) {
        const Row& r = kQuestRows[i];
        draw_text(s, font_medium_.get(), r.label, r.label_rect.moved(ox, oy));
        draw_text(s, font_medium_.get(), value_text(counts, i), r.value_rect.moved(ox, oy));
        if (const SpriteClip* clip = sprites_.clip(r.images, r.ani, r.color))
            if (const Sprite* icon = clip->at(clock_ms_, PlayMode::Loop))
                s.blit_anchored(*icon, ox + r.icon_x, oy + r.icon_y);
    }
}

// Which piece of the warpstone the level brings, 1 to 4: its place in the area, in the training too; always the first
// for a level from the Custom folder (0x00485fd0).
int Frontend::warpstone_pieces() const {
    if (custom_started_) return 1;
    const size_t digits = booty_.level_path.find_last_not_of("0123456789", booty_.level_path.rfind('.') - 1) + 1;
    const int number = std::atoi(booty_.level_path.c_str() + digits);
    return number > 0 ? (number - 1) % 4 + 1 : 1;
}

// The pieces of the area lie in the hole of the plate. The new one flies there in a spiral, with golden glitter on it
// that stays (0x00419550, 0x004196d0).
void Frontend::draw_warpstones(Surface& s, int ox, int oy) {
    const int last = warpstone_pieces() - 1;
    int x = kStoneX[last], y = kStoneY[last];
    if (!booty_landed_) {
        const int tick = time_ms_ / kTickMs;
        const int radius = tick == 0 ? 200 : 350 - tick * 7 / 2;
        const double angle = (tick * 5 + 225) * 3.14159265358979 / 180;
        x += int(std::sin(angle) * radius);
        y += int(std::cos(angle) * radius);
    }
    const int shown = booty_world_ms_ >= 0 ? 4 : last + 1;
    for (int i = 0; i < shown; ++i)
        if (const Sprite* stone = sprites_.frame("GAME/IMAGEZ/STATUSBAR/TABZ/GAMETAB/WARPSTONE", i + 2))
            s.blit_anchored(*stone, ox + (i == last ? x : kStoneX[i]), oy + (i == last ? y : kStoneY[i]));
    if (const SpriteClip* glitter = sprites_.clip("GAME/IMAGEZ/GLITTERGOLD", ""))
        if (const Sprite* g = glitter->at(clock_ms_, PlayMode::Loop)) s.blit_anchored(*g, ox + x, oy + y);
}

// One place per level of the area: a grunt that holds up the letter, or stands there without it, and the dim letter
// for a level still to come (0x0041b6a0, state after its walk-in).
void Frontend::draw_booty_letters(Surface& s, int ox, int oy) {
    if (booty_.stage == 0) return;
    const bool world = booty_world_ms_ >= 0;
    for (int i = 0; i < 4; ++i) {
        const char c = "WARP"[i];
        const Sprite* sprite = nullptr;
        if (i >= booty_.stage && !world) {
            const SpriteClip* dim = sprites_.clip(std::string("STATEZ/BOOTY/IMAGEZ/DIMSECRET") + c, "");
            if (dim) sprite = dim->at(clock_ms_, PlayMode::Loop);
        } else if (booty_.warp_letters.find(c) != std::string::npos) {
            const SpriteClip* hold =
                sprites_.clip("GRUNTZ/IMAGEZ/PICKUPS", std::string("GRUNTZ/ANIZ/PICKUPS/") + c + ".ANI", "ORANGE");
            if (hold) sprite = hold->at(time_ms_ - (world ? booty_world_ms_ : booty_land_ms_), PlayMode::Once);
        } else {
            const SpriteClip* idle =
                sprites_.clip("GRUNTZ/IMAGEZ/NORMALGRUNT/SOUTH/IDLE", "GRUNTZ/ANIZ/NORMALGRUNT/IDLE4.ANI", "ORANGE");
            if (idle) sprite = idle->at(clock_ms_, PlayMode::Loop);
        }
        if (sprite) s.blit_anchored(*sprite, ox + kLetterX[i], oy + kLetterY);
    }
}

// The texts of the original (0x0041c220) but for the two that promise its cheat codes, which the engine does not have.
std::string Frontend::booty_text() const {
    if (!booty_.won || custom_started_) return "";
    if (area_ == 0) return "You are closer to achieving mastery! Keep training!";
    if (booty_.stage == 0) return "";
    if (booty_.stage == 4 || booty_.world)
        return booty_.warp_letters.size() == 4 ? "All four WARP letterz of this world found!"
                                               : "WARP letterz not recovered! No cheatz for you.";
    return booty_.letters.empty() ? "Collect all four WARP letterz of this world!" : "Keep finding those WARP letterz!";
}

}  // namespace gruntz
