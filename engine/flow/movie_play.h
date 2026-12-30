#pragma once
// Ein Film läuft (Karte 3265): Smacker aus MOVIEZ/GRUNTZ.FEC (bzw. GRUNTZLO.FEC) im Spielordner, Bild im Takt der
// Bildrate auf das ganze Bild gestreckt (Seitenverhältnis bleibt, Ränder schwarz), Ton als ein Stück über SoundSink.
// Klick oder Esc bricht ab. Welche Nummer im Behälter welcher Film ist, ist nach den Bildern vermutet:
// 0 Logo (Monolith), 1 Intro, 2 Finale (movie_index).
#include <memory>
#include <string>

#include "core/file.h"
#include "flow/sound_sink.h"
#include "re/smacker.h"

namespace gruntz {

class Surface;

// Nummer im Behälter zu einem Namen der Moviez-Seite ("LOGO", "INTRO", "FINAL"), -1 sonst.
int movie_index(const std::string& name);
// Pfad der Filmdatei unter game_dir (MOVIEZ/GRUNTZ.FEC, sonst GRUNTZLO.FEC), leer wenn keine da ist.
std::string find_movie_file(const std::string& game_dir);

class MoviePlay {
public:
    // Wirft std::runtime_error, wenn Datei oder Film fehlen. sink darf nullptr sein.
    MoviePlay(const std::string& file, int index, SoundSink* sink);
    ~MoviePlay();
    MoviePlay(const MoviePlay&) = delete;
    MoviePlay& operator=(const MoviePlay&) = delete;

    // Zeit weiter; false, wenn der Film zu Ende ist.
    bool update(int ms);
    void stop();
    void draw(Surface& target) const;
    int frame() const { return video_->current_frame(); }
    int frames() const { return video_->frame_count(); }
    double frame_ms() const { return video_->frame_ms(); }

private:
    MappedFile file_;
    std::unique_ptr<re::SmackerDecoder> video_;
    SoundSink* sink_;
    SoundSink::Handle sound_ = 0;
    double time_ms_ = 0;
};

}  // namespace gruntz
