// Smacker-Filme (Karte 3265): eigener Decoder an den Filmen der CD (MOVIEZ/GRUNTZ.FEC, vom Spielordner aus gesucht;
// fehlt die Datei, wird der Fall übersprungen).
#include <cstdio>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "assets/smacker.h"
#include "check.h"
#include "core/file.h"
#include "flow/movie_play.h"
#include "flow/session.h"
#include "gfx/surface.h"

using namespace gruntz;
using gruntz::test::check;

namespace {
std::string num(long long v) { return std::to_string(v); }
}  // namespace

GRUNTZ_TEST_DATA(movie_smacker_decode) {
    const std::string path = path_join(path_join(game_dir, "MOVIEZ"), "GRUNTZ.FEC");
    if (!file_exists(path)) {
        std::printf("     übersprungen: %s fehlt (Filme liegen auf der CD)\n", path.c_str());
        return;
    }
    const std::vector<uint8_t> fec = read_file(path);
    const ByteView all{fec.data(), fec.size()};
    const std::vector<size_t> movies = find_smacker_movies(all);
    check(movies.size() == 3, "drei Smacker-Filme im Behälter (" + num(static_cast<long long>(movies.size())) + ")");
    const char* const shot_dir = std::getenv("GRUNTZ_MOVIE_SHOTS");
    for (size_t m = 0; m < movies.size(); ++m) {
        SmackerVideo v(ByteView{all.data + movies[m], all.size - movies[m]});
        // Bis zum Bild mit den meisten Farben in den ersten 300 (Filme blenden aus Schwarz ein) als Beleg.
        int decoded = 0, colors = 0, best = 0;
        std::vector<uint8_t> best_pixels;
        uint32_t best_palette[256] = {};
        while (decoded < 300 && v.next_frame()) {
            ++decoded;
            std::vector<bool> seen(256, false);
            int c = 0;
            for (uint8_t px : v.pixels())
                if (!seen[px]) {
                    seen[px] = true;
                    ++c;
                }
            if (c > colors) {
                colors = c;
                best = decoded;
                best_pixels = v.pixels();
                for (int i = 0; i < 256; ++i) best_palette[i] = v.palette()[i];
            }
        }
        check(v.width() == 640 && v.height() == 480 && colors > 20,
              "Film " + num(static_cast<long long>(m)) + ": " + num(v.frames()) + " Bilder, Bild " + num(best) + " mit " + num(colors) + " Farben");
        if (shot_dir) {
            Surface s(v.width(), v.height());
            for (size_t i = 0; i < best_pixels.size(); ++i) s.pixels()[i] = best_palette[best_pixels[i]];
            s.save_bmp(path_join(shot_dir, "film" + num(static_cast<long long>(m)) + ".bmp"));
        }
        int rate = 0, ch = 0;
        const std::vector<int16_t> pcm = v.decode_audio(rate, ch);
        const double secs = pcm.size() / double(rate * ch);
        const double expect = v.frames() * v.frame_ms() / 1000.0;
        check(rate == 22050 && ch == 2 && secs > expect - 2 && secs < expect + 2,
              "Ton " + num(rate) + " Hz, " + num(ch) + " Kanäle, " + num(static_cast<long long>(secs)) + " s (Film " +
                  num(static_cast<long long>(expect)) + " s)");
    }
}

// Menu | Moviez menu: INTRO, FINAL und LOGO sind wählbar, wenn die Filmdatei da ist; der Film läuft im Takt
// (15 Bilder je Sekunde), Esc bricht ab und führt zurück auf die Seite.
GRUNTZ_TEST_DATA(feature_menu_moviez) {
    if (find_movie_file(game_dir).empty()) {
        std::printf("     übersprungen: keine Filmdatei unter %s/MOVIEZ\n", game_dir.c_str());
        return;
    }
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.jump_to("moviez");
    SessionInput idle;
    s.update(16, idle);
    bool intro = false;
    for (const Frontend::ButtonInfo& b : s.frontend().buttons()) intro |= b.id == "INTRO" && b.enabled;
    check(intro, "INTRO wählbar");
    ScriptStep st;
    st.kind = ScriptStep::Kind::Button;
    st.text = "INTRO";
    SessionInput in;
    check(s.locate(st, in.pointer.x, in.pointer.y), "Knopf INTRO gefunden");
    s.update(16, in);
    in.pointer.left = true;
    s.update(16, in);
    in.pointer.left = false;
    s.update(16, in);
    check(s.movie() != nullptr && s.movie()->frames() == 2017, "Intro läuft (2017 Bilder)");
    for (int t = 0; t < 2000; t += 20) s.update(20, idle);
    check(s.movie() && s.movie()->frame() >= 28 && s.movie()->frame() <= 31, "nach 2 s bei Bild " + num(s.movie() ? s.movie()->frame() : -1));
    Surface shot(640, 480);
    s.draw(shot);
    SessionInput esc;
    esc.escape = true;
    s.update(20, esc);
    s.update(20, idle);
    check(!s.movie() && s.frontend().page() == Frontend::Page::Moviez, "Esc: Film aus, zurück auf Moviez");
}
