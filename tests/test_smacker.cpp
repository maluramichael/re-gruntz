// Smacker-Filme (Karte 3265): eigener Decoder an den Filmen der CD (MOVIEZ/GRUNTZ.FEC, vom Spielordner aus gesucht;
// fehlt die Datei, wird der Fall übersprungen).
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "flow/movie_play.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "re/smacker.h"

using namespace gruntz;
using gruntz::test::check;

namespace {
std::string num(long long v) {
    return std::to_string(v);
}
}  // namespace

GRUNTZ_TEST_DATA(movie_smacker_decode) {
    const std::string path = path_join(path_join(game_dir, "MOVIEZ"), "GRUNTZ.FEC");
    if (!file_exists(path)) {
        std::printf("     übersprungen: %s fehlt (Filme liegen auf der CD)\n", path.c_str());
        return;
    }
    const std::vector<uint8_t> fec = read_file(path);
    const ByteView all{fec.data(), fec.size()};
    const std::vector<size_t> movies = re::find_smacker_movies(all);
    check(movies.size() == 3, "drei Smacker-Filme im Behälter (" + num(static_cast<long long>(movies.size())) + ")");
    const char* const shot_dir = std::getenv("GRUNTZ_MOVIE_SHOTS");
    for (size_t m = 0; m < movies.size(); ++m) {
        re::SmackerDecoder v(ByteView{all.data + movies[m], all.size - movies[m]});
        // Bis zum Bild mit den meisten Farben in den ersten 300 (Filme blenden aus Schwarz ein) als Beleg.
        int decoded = 0, colors = 0, best = 0;
        std::vector<uint8_t> best_pixels;
        uint32_t best_palette[256] = {};
        while (decoded < 300 && v.next_frame()) {
            ++decoded;
            std::vector<bool> seen(256, false);
            int c = 0;
            const std::vector<uint8_t> pixels(v.pixels(), v.pixels() + v.width() * v.height());
            for (const uint8_t px : pixels)
                if (!seen[px]) {
                    seen[px] = true;
                    ++c;
                }
            if (c > colors) {
                colors = c;
                best = decoded;
                best_pixels = pixels;
                for (int i = 0; i < 256; ++i) best_palette[i] = v.palette()[i];
            }
        }
        check(v.width() == 640 && v.height() == 480 && colors > 20, "Film " + num(static_cast<long long>(m)) + ": " +
                                                                        num(v.frame_count()) + " Bilder, Bild " +
                                                                        num(best) + " mit " + num(colors) + " Farben");
        if (shot_dir) {
            Surface s(v.width(), v.height());
            for (size_t i = 0; i < best_pixels.size(); ++i) s.pixels()[i] = best_palette[best_pixels[i]];
            s.save_bmp(path_join(shot_dir, "film" + num(static_cast<long long>(m)) + ".bmp"));
        }
        int rate = 0, ch = 0;
        const std::vector<int16_t> pcm = v.decode_audio(0, rate, ch);
        const double secs = double(pcm.size()) / double(rate * ch);
        const double expect = v.frame_count() * v.frame_ms() / 1000.0;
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
    const SessionInput idle;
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
    check(s.movie() && s.movie()->frame() >= 28 && s.movie()->frame() <= 31,
          "nach 2 s bei Bild " + num(s.movie() ? s.movie()->frame() : -1));
    Surface shot(640, 480);
    s.draw(shot);
    SessionInput esc;
    esc.escape = true;
    s.update(20, esc);
    s.update(20, idle);
    check(!s.movie() && s.frontend().page() == Frontend::Page::Moviez, "Esc: Film aus, zurück auf Moviez");
}

namespace {
uint32_t crc32_bytes(const uint8_t* p, size_t n, uint32_t crc = 0) {
    crc = ~crc;
    for (size_t i = 0; i < n; ++i) {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}
}  // namespace

// Flow | Cutscenes: der Filmton gleicht Probe für Probe der Dekodierung durch ffmpeg 7.1.1 (Referenz als Prüfsummen in
// tests/data/movie_audio_ref.txt: Probenzahl, CRC32 gesamt und je Sekunde).
GRUNTZ_TEST_DATA(movie_audio_matches_reference) {
    const std::string path = path_join(path_join(game_dir, "MOVIEZ"), "GRUNTZ.FEC");
    if (!file_exists(path)) {
        std::printf("     übersprungen: %s fehlt\n", path.c_str());
        return;
    }
    std::string ref_path = __FILE__;
    ref_path = ref_path.substr(0, ref_path.find_last_of("\\/") + 1) + "data/movie_audio_ref.txt";
    std::FILE* f = std::fopen(ref_path.c_str(), "r");
    check(f != nullptr, "Referenz " + ref_path);
    if (!f) return;
    std::vector<std::string> lines;
    char buf[8192];
    while (std::fgets(buf, sizeof(buf), f))
        if (buf[0] != '#') lines.push_back(buf);
    std::fclose(f);
    const std::vector<uint8_t> fec = read_file(path);
    const ByteView all{fec.data(), fec.size()};
    const std::vector<size_t> movies = re::find_smacker_movies(all);
    check(lines.size() == movies.size(), "Referenz für alle Filme");
    for (size_t m = 0; m < movies.size() && m < lines.size(); ++m) {
        const re::SmackerDecoder v(ByteView{all.data + movies[m], all.size - movies[m]});
        int rate = 0, ch = 0;
        const std::vector<int16_t> pcm = v.decode_audio(0, rate, ch);
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(pcm.data());
        unsigned idx = 0, count = 0, total = 0;
        int used = 0;
        std::sscanf(lines[m].c_str(), "%u %u %x%n", &idx, &count, &total, &used);
        // Je Sekunde (44100 Proben) die erste Abweichung suchen.
        int block = 0, first_bad = -1;
        for (const char* p = lines[m].c_str() + used; *p; ++block) {
            unsigned want = 0;
            int n = 0;
            if (std::sscanf(p, " %x%n", &want, &n) != 1) break;
            p += n;
            const size_t from = size_t(block) * 44100, to = (std::min)(pcm.size(), from + 44100);
            const uint32_t got = from < to ? crc32_bytes(bytes + from * 2, (to - from) * 2) : 0;
            if (got != want && first_bad < 0) first_bad = block;
        }
        const uint32_t whole = crc32_bytes(bytes, pcm.size() * 2);
        check(pcm.size() == count && whole == total && first_bad < 0,
              "Film " + num(static_cast<long long>(m)) + ": " + num(static_cast<long long>(pcm.size())) +
                  " Proben (Referenz " + num(count) + "), CRC " + (whole == total ? "gleich" : "anders") +
                  (first_bad >= 0 ? ", erste abweichende Sekunde " + num(first_bad) : std::string()));
    }
}

// Flow | Cutscenes: jedes Bild aller drei Filme gleicht als RGB Pixel für Pixel der Dekodierung durch ffmpeg 7.1.1
// (Adler-32 je Bild aus "ffmpeg -f framecrc", Referenz in tests/data/movie_video_ref.txt).
GRUNTZ_TEST_DATA(movie_video_matches_reference) {
    const std::string path = path_join(path_join(game_dir, "MOVIEZ"), "GRUNTZ.FEC");
    if (!file_exists(path)) {
        std::printf("     übersprungen: %s fehlt\n", path.c_str());
        return;
    }
    std::string ref_path = __FILE__;
    ref_path = ref_path.substr(0, ref_path.find_last_of("\\/") + 1) + "data/movie_video_ref.txt";
    const std::vector<uint8_t> ref_bytes = read_file(ref_path);
    std::vector<std::string> lines;
    std::string line;
    for (uint8_t c : ref_bytes) {
        if (c != '\n') {
            line += char(c);
            continue;
        }
        if (!line.empty() && line[0] != '#') lines.push_back(line);
        line.clear();
    }
    const std::vector<uint8_t> fec = read_file(path);
    const ByteView all{fec.data(), fec.size()};
    const std::vector<size_t> movies = re::find_smacker_movies(all);
    check(lines.size() == movies.size(), "Referenz für alle Filme");
    for (size_t m = 0; m < movies.size() && m < lines.size(); ++m) {
        re::SmackerDecoder v(ByteView{all.data + movies[m], all.size - movies[m]});
        const char* p = lines[m].c_str();
        unsigned idx = 0, count = 0;
        int used = 0;
        std::sscanf(p, "%u %u%n", &idx, &count, &used);
        p += used;
        int first_bad = -1, frames = 0;
        unsigned want = 0;
        int n = 0;
        while (std::sscanf(p, " %x%n", &want, &n) == 1 && v.next_frame()) {
            p += n;
            uint32_t s1 = 0, s2 = 0;
            for (int i = 0; i < v.width() * v.height(); ++i) {
                const uint8_t px = v.pixels()[i];
                const uint32_t c = v.palette()[px];
                for (const uint32_t byte : {(c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF}) {
                    s1 = (s1 + byte) % 65521;
                    s2 = (s2 + s1) % 65521;
                }
            }
            if ((s2 << 16 | s1) != want && first_bad < 0) first_bad = frames;
            ++frames;
        }
        check(unsigned(frames) == count && first_bad < 0,
              "Film " + num(static_cast<long long>(m)) + ": " + num(frames) + " von " + num(count) + " Bildern gleich" +
                  (first_bad >= 0 ? ", erstes abweichendes Bild " + num(first_bad) : std::string()));
    }
}
