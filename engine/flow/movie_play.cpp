#include "flow/movie_play.h"

#include <algorithm>
#include <stdexcept>

#include "core/log.h"
#include "gfx/surface.h"
#include "re/wave.h"

namespace gruntz {

int movie_index(const std::string& name) {
    if (name == "LOGO") return 0;
    if (name == "INTRO") return 1;
    if (name == "FINAL") return 2;
    return -1;
}

std::string find_movie_file(const std::string& game_dir) {
    // Das Original sucht auf der CD unter <Laufwerk>:\MOVIEZ\ (Zeichenketten "%c:\MOVIEZ\%s", "Gruntz.FEC",
    // "GruntzLo.FEC" in Gruntz.exe); hier im Spielordner, das Setup oder der Spieler kopiert den Ordner dorthin.
    for (const char* name : {"GRUNTZ.FEC", "GRUNTZLO.FEC"}) {
        const std::string p = path_join(path_join(game_dir, "MOVIEZ"), name);
        if (file_exists(p)) return p;
    }
    return "";
}

MoviePlay::MoviePlay(const std::string& file, int index, SoundSink* sink) : file_(file), sink_(sink) {
    const std::vector<size_t> at = re::find_smacker_movies(file_.view());
    if (index < 0 || size_t(index) >= at.size())
        throw std::runtime_error("Film " + std::to_string(index) + " fehlt in " + file);
    const ByteView v = file_.view();
    video_ = std::make_unique<re::SmackerDecoder>(ByteView{v.data + at[size_t(index)], v.size - at[size_t(index)]});
    video_->next_frame();
    if (sink_) {
        auto clip = std::make_shared<re::SoundClip>();
        int rate = 0, channels = 0;
        clip->samples = video_->decode_audio(0, rate, channels);
        clip->rate = uint32_t(rate);
        clip->channels = uint16_t(channels);
        if (!clip->samples.empty()) sound_ = sink_->play_clip(clip, 1.0f);
    }
    log_line("Film %d aus %s: %dx%d, %d Bilder", index, file.c_str(), video_->width(), video_->height(),
             video_->frame_count());
}

MoviePlay::~MoviePlay() {
    stop();
}

void MoviePlay::stop() {
    if (sink_ && sound_) sink_->stop(sound_);
    sound_ = 0;
}

bool MoviePlay::update(int ms) {
    // Der Ton läuft am Stück weiter, auch wenn die Schleife hängt und Zeit verloren geht: solange er läuft, gibt er
    // den Takt vor (HANDBUCH.md Abschnitt 28). Ohne Ton (kein Gerät, Zeitraffer) zählt die Zeit der Schritte.
    const int heard = sink_ && sound_ ? sink_->position_ms(sound_) : -1;
    if (heard >= 0)
        time_ms_ = (std::max)(time_ms_, double(heard));
    else
        time_ms_ += (std::max)(0, ms);
    // Bild k zeigt ab k * Bildabstand; aufholen, wenn ein Schritt länger war.
    try {
        while ((video_->current_frame() + 1) * video_->frame_ms() <= time_ms_)
            if (!video_->next_frame()) break;
    } catch (const std::exception& ex) {
        log_line("Film endet bei Bild %d: %s", video_->current_frame(), ex.what());
        return false;
    }
    return time_ms_ < video_->frame_count() * video_->frame_ms();
}

void MoviePlay::draw(Surface& target) const {
    target.clear(rgb(0, 0, 0));
    const int vw = video_->width(), vh = video_->height(), tw = target.width(), th = target.height();
    // Gleichmäßig auf das Bild strecken (nächster Nachbar), mittig.
    const int dw = (std::min)(tw, th * vw / vh), dh = dw * vh / vw;
    const int ox = (tw - dw) / 2, oy = (th - dh) / 2;
    const uint8_t* px = video_->pixels();
    const uint32_t* pal = video_->palette();
    uint32_t* out = target.pixels();
    for (int y = 0; y < dh; ++y) {
        const uint8_t* row = px + size_t(y * vh / dh) * size_t(vw);
        uint32_t* o = out + size_t(oy + y) * size_t(tw) + size_t(ox);
        for (int x = 0; x < dw; ++x) o[x] = pal[row[x * vw / dw]];
    }
}

}  // namespace gruntz
