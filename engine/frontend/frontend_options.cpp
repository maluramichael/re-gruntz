// The options page of the menu.
#include <string>
#include <utility>

#include "frontend/button.h"
#include "frontend/font.h"
#include "frontend/frontend.h"
#include "scene/sprite_cache.h"

namespace gruntz {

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
    const int values[4] = {GameOptions::volume_step(options_.sound), GameOptions::volume_step(options_.voice),
                           GameOptions::volume_step(options_.music), options_.scroll};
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

}  // namespace gruntz
