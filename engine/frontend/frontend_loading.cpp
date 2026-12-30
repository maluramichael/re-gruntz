// The loading screen of a level.
#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include "frontend/button.h"
#include "frontend/font.h"
#include "frontend/frontend.h"
#include "scene/sprite_cache.h"

namespace gruntz {

namespace {

// Texte in Gruntz.exe (Stringtabelle).
constexpr uint32_t kTextContinue = 33064, kTextLoading = 33179, kTextBattlez = 33182, kTextCustom = 33184,
                   kTextTrainingStage1 = 33186, kTextArea1 = 33198;

const char kLoadingBar[] = "GAME/IMAGEZ/LOADINGBAR";

}  // namespace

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

}  // namespace gruntz
