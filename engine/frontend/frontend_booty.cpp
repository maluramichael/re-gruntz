// The booty screen after a level, and the statistics of a Battlez game.
#include <algorithm>
#include <cstdio>

#include "frontend/button.h"
#include "frontend/font.h"
#include "frontend/frontend.h"
#include "scene/sprite_cache.h"

namespace gruntz {

namespace {

std::string format_time(int ms) {
    const int s = (std::max)(0, ms) / 1000;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
    return buf;
}

// Alles gefunden: Münzen, Secretz und der WARP-Buchstabe des Levels (Bedingung für "Perfect" vermutet).
bool perfect_run(const BootyStats& s) {
    return s.coins >= s.coins_total && s.secrets >= s.secrets_total && int(s.letters.size()) >= s.letters_total;
}

}  // namespace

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

}  // namespace gruntz
