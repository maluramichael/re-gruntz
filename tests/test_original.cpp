// Vergleich mit dem laufenden Original, Level für Level (docs/original-vergleich.md, Karte 3521). Die Aufnahmen sind
// Spielmaterial und liegen nur lokal neben den Spieldaten (.local/orig-ref/); ohne sie wird der Fall übersprungen.
// Gelesen werden je Level Bilder aus der Zeichenfläche des Originals und das Protokoll seiner Tonanforderungen.
// GRUNTZ_ORIGINAL_BILDER=1 legt zusätzlich Gegenüberstellungen unter .local/orig-ref/vergleich/ ab.
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "flow/session.h"
#include "flow/sound_sink.h"
#include "gfx/surface.h"
#include "original_levels.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

// ---- Maßstäbe (docs/original-vergleich.md, nicht lockern) ----
constexpr int kW = 640, kH = 480, kPixels = kW * kH;
constexpr int kTolerance = 8;         // Abstand je Farbanteil
constexpr double kMinSame = 0.990;    // Anteil gleicher Pixel unter den verglichenen
constexpr double kMaxMasked = 0.150;  // Mauszeiger und laufende Animationen zusammen
constexpr int kLevels = test::kOriginalLevels;
// Mauszeiger beider Seiten: im leeren Kartenloch der Seitenleiste.
constexpr int kCursorX = 560, kCursorY = 60;
constexpr int kCursorBoxX = 552, kCursorBoxY = 52, kCursorBox = 40;
// Der blinkende Hinweis "Click a mouse button ..." des Originals: Bilder mit so viel mehr Gelb als das ruhigste Bild
// zählen nicht, weder als Vergleichsbild noch für die Maske.
constexpr int kPromptExtraYellow = 2500;
// So lange laufen in der Engine Hintergrund und Wolken durch alle Phasen (das Muster der Ebene "Back" wiederholt sich
// nach 256 Pixeln bei rund 16 Pixeln je Sekunde).
constexpr int kPhaseSpanMs = 20000;

using Image = std::vector<uint32_t>;  // 0x00RRGGBB, 640x480

// Wie die Ausgabe des Originals: RGB565, wieder auf 8 Bit gestreckt.
uint32_t round565(uint32_t c) {
    const uint32_t r = (c >> 16) & 0xF8, g = (c >> 8) & 0xFC, b = c & 0xF8;
    return ((r | (r >> 5)) << 16) | ((g | (g >> 6)) << 8) | (b | (b >> 5));
}

bool same_pixel(uint32_t a, uint32_t b) {
    for (int shift = 0; shift <= 16; shift += 8)
        if (std::abs(int((a >> shift) & 0xFF) - int((b >> shift) & 0xFF)) > kTolerance) return false;
    return true;
}

int yellow(const Image& img) {
    int n = 0;
    for (int y = 180; y < 320; ++y)
        for (int x = 0; x < 480; ++x) {
            const uint32_t c = img[size_t(y) * kW + x];
            if (((c >> 16) & 0xFF) > 200 && ((c >> 8) & 0xFF) > 200 && (c & 0xFF) < 60) ++n;
        }
    return n;
}

struct Verdict {
    double same = 0, masked = 0;
    std::vector<uint8_t> mask, bad;
    bool ok() const { return masked <= kMaxMasked && same >= kMinSame; }
};

// frames: Aufnahmen desselben Zustands; was sich zwischen ihnen ändert, ist laufende Animation. Verglichen wird das
// Engine-Bild (auf RGB565 gerundet) mit der ersten Aufnahme.
Verdict compare(const std::vector<const Image*>& frames, const Image& engine) {
    Verdict v;
    v.mask.assign(kPixels, 0);
    v.bad.assign(kPixels, 0);
    const Image& base = *frames.front();
    for (const Image* f : frames)
        for (int p = 0; p < kPixels; ++p)
            if (!same_pixel((*f)[p], base[p])) v.mask[p] = 1;
    for (int y = kCursorBoxY; y < kCursorBoxY + kCursorBox; ++y)
        for (int x = kCursorBoxX; x < kCursorBoxX + kCursorBox; ++x) v.mask[size_t(y) * kW + x] = 1;
    int compared = 0, same = 0;
    for (int p = 0; p < kPixels; ++p) {
        if (v.mask[p]) continue;
        ++compared;
        if (same_pixel(round565(engine[p]), base[p]))
            ++same;
        else
            v.bad[p] = 1;
    }
    v.masked = double(kPixels - compared) / kPixels;
    v.same = compared ? double(same) / compared : 0;
    return v;
}

bool in_cursor_box(int p) {
    const int x = p % kW, y = p / kW;
    return x >= kCursorBoxX && x < kCursorBoxX + kCursorBox && y >= kCursorBoxY && y < kCursorBoxY + kCursorBox;
}

// Wandernde Flächen im selben Zeitpunkt vergleichen statt ausblenden: Zu jeder Aufnahme sucht die Engine das eigene
// Bild (next liefert eins nach dem anderen), das auf den ausgeblendeten Pixeln am besten passt. Ein Pixel zählt wieder
// mit, und zwar als gleich, nur wenn es in JEDER Aufnahme zu deren Bild passt; sonst bleibt es ausgeblendet. Die
// Maske wird so nur kleiner, Pixel außerhalb der Maske werden weiter am Startbild gemessen.
template <class Next>
void match_moving(const std::vector<const Image*>& frames, int count, Next next, Verdict& v) {
    std::vector<int> hidden;
    for (int p = 0; p < kPixels; ++p)
        if (v.mask[p] && !in_cursor_box(p)) hidden.push_back(p);
    std::vector<size_t> best(frames.size(), hidden.size() + 1);
    std::vector<std::vector<uint8_t>> hit(frames.size());
    std::vector<uint8_t> now(hidden.size());
    for (int n = 0; n < count; ++n) {
        const Image engine = next();
        for (size_t k = 0; k < frames.size(); ++k) {
            size_t wrong = 0;
    for (size_t i = 0; i < hidden.size(); ++i) {
                now[i] = same_pixel(round565(engine[hidden[i]]), (*frames[k])[hidden[i]]);
                wrong += !now[i];
            }
            if (wrong < best[k]) {
                best[k] = wrong;
                hit[k] = now;
            }
        }
    }
    for (size_t i = 0; i < hidden.size(); ++i) {
        bool all = true;
        for (const auto& h : hit) all = all && !h.empty() && h[i];
        if (all) v.mask[hidden[i]] = 0;
    }
    int compared = 0, same = 0;
    for (int p = 0; p < kPixels; ++p) {
        compared += !v.mask[p];
        same += !v.mask[p] && !v.bad[p];
    }
    v.masked = double(kPixels - compared) / kPixels;
    v.same = compared ? double(same) / compared : 0;
}

bool read_bmp(const std::string& path, Image& out) {
    std::ifstream in(path, std::ios::binary);
    BITMAPFILEHEADER fh = {};
    BITMAPINFOHEADER ih = {};
    in.read(reinterpret_cast<char*>(&fh), sizeof(fh));
    in.read(reinterpret_cast<char*>(&ih), sizeof(ih));
    if (!in || fh.bfType != 0x4D42 || ih.biWidth != kW || ih.biHeight != -kH || ih.biBitCount != 32) return false;
    in.seekg(fh.bfOffBits);
    out.assign(kPixels, 0);
    in.read(reinterpret_cast<char*>(out.data()), kPixels * 4);
    for (uint32_t& c : out) c &= 0xFFFFFF;
    return bool(in);
}

std::vector<std::string> files(const std::string& pattern) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        out.emplace_back(fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end());
    return out;
}

// ---- Ton ----
uint64_t fnv1a(const uint8_t* p, size_t n) {
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

uint32_t le32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
uint32_t be32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

// Prüfsumme dessen, was das Original aus der Datei weitergibt: bei WAV die Proben (DirectSound-Puffer), bei XMI die
// IFF-Blöcke FORM XDIR und CAT XMID (AIL_init_sequence). 0, wenn es die Datei nicht gibt.
uint64_t content_hash(const GameData& data, const RezEntry& e) {
    const ByteView b = data.data(e);
    const uint8_t* p = b.data;
    const size_t size = b.size;
    if (e.name.size() > 4 && e.name.compare(e.name.size() - 4, 4, ".WAV") == 0) {
        for (size_t at = 12; at + 8 <= size;) {
            const size_t n = le32(p + at + 4);
            if (std::memcmp(p + at, "data", 4) == 0) return fnv1a(p + at + 8, (std::min)(n, size - at - 8));
            at += 8 + n + (n & 1);
        }
        return 0;
    }
    if (size < 12 || std::memcmp(p, "FORM", 4) != 0) return 0;
    size_t n = 8 + size_t(be32(p + 4));
    n += n & 1;
    if (n + 8 <= size && std::memcmp(p + n, "CAT ", 4) == 0) n += 8 + size_t(be32(p + n + 4));
    return fnv1a(p, (std::min)(n, size));
}

uint64_t path_hash(const GameData& data, std::string path) {
    if (path.empty()) return 0;
    if (path.find('.') == std::string::npos) path += ".WAV";
    const RezEntry* e = data.find(path);
    return e ? content_hash(data, *e) : 0;
}

// Namen zu den Prüfsummen des Protokolls, nur für die Meldungen: alle XMI und die Geräusche der Gebiete.
std::map<uint64_t, std::string> sound_names(const GameData& data) {
    std::map<uint64_t, std::string> out;
    for (const RezArchive* a : {data.patch(), &data.rez()}) {
        if (!a) continue;
        for (const RezEntry& e : a->entries()) {
            const bool xmi = e.name.size() > 4 && e.name.compare(e.name.size() - 4, 4, ".XMI") == 0;
            const bool ambient = e.path.find("/SOUNDZ/") != std::string::npos && e.path.compare(0, 4, "AREA") == 0;
            if (xmi || ambient) out.emplace(content_hash(data, e), e.path);
        }
    }
    return out;
}

struct LevelSound {
    uint64_t intro = 0, theme = 0;  // Prüfsummen
    std::set<uint64_t> loops;       // Dauergeräusche beim Levelstart
};

// Tonprotokoll des Originals. Levelstart: ab dem Laden der Musikstücke bis zum ersten gestarteten Stück (das kommt mit
// dem Klick, mit dem die Gruntz erscheinen); Dauerschleifen, die bis dahin laufen, sind die Dauergeräusche. Thema ist
// das erste Stück, das danach auf Endlosschleife gestellt wird.
LevelSound read_sound_log(const std::string& path) {
    LevelSound s;
    std::ifstream in(path);
    std::map<int, uint64_t> sequences;
    std::map<int, uint64_t> loops;  // Puffer -> Prüfsumme
    std::string line;
    bool loaded = false, started = false;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::string flip, tick, what, word;
        words >> flip >> tick >> what;
        std::map<std::string, std::string> kv;
        while (words >> word) {
            const size_t eq = word.find('=');
            if (eq != std::string::npos) kv[word.substr(0, eq)] = word.substr(eq + 1);
        }
        const auto number = [&kv](const char* k) { return std::atoi(kv[k].c_str()); };
        const auto hash = [&kv]() { return std::strtoull(kv["hash"].c_str(), nullptr, 16); };
        if (what == "seqinit") {
            loaded = true;
            sequences[number("seq")] = hash();
        } else if (what == "seqstart" && !started) {
            started = true;
            s.intro = sequences[number("seq")];
            for (const auto& l : loops) s.loops.insert(l.second);
        } else if (what == "seqloop" && started && !s.theme && number("count") == 0) {
            s.theme = sequences[number("seq")];
        } else if (what == "play" && loaded && !started && number("loop") == 1) {
            loops[number("buf")] = hash();
        } else if (what == "stop" && !started) {
            loops.erase(number("buf"));
        }
    }
    return s;
}

// Zeichnet auf, was die Engine anfordert.
struct StartSink : SoundSink {
    std::map<Handle, std::string> loops;
    std::string intro, theme;
    Handle next = 0;
    Handle play(const std::string& path, float, float, bool loop) override {
        ++next;
        if (loop) loops[next] = path;
        return next;
    }
    void stop(Handle h) override { loops.erase(h); }
    void set_volume(Handle, float) override {}
    void stop_all() override { loops.clear(); }
    void music(const std::string& i, const std::string& t) override {
        intro = i;
        theme = t;
    }
};

// Schritt in Millisekunden wie unbeaufsichtigt in gruntz.exe.
constexpr int kStepMs = 16;

void run(Session& s, int ms) {
    SessionInput in;
    in.pointer.x = kCursorX;
    in.pointer.y = kCursorY;
    for (int t = 0; t < ms; t += kStepMs) s.update(kStepMs, in);
}

Image draw(Session& s) {
    Surface target(kW, kH);
    s.draw(target);
    return Image(target.pixels(), target.pixels() + kPixels);
}

// Original, Engine und Abweichungen nebeneinander (blau ausgeblendet, magenta ungleich).
void save_comparison(const std::string& path, const Image& orig, const Image& engine, const Verdict& v) {
    Surface s(kW * 3, kH);
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            const size_t p = size_t(y) * kW + x;
            uint32_t* row = s.pixels() + size_t(y) * kW * 3;
            row[x] = orig[p];
            row[kW + x] = round565(engine[p]);
            row[2 * kW + x] = v.mask[p] ? rgb(0, 0, 255) : v.bad[p] ? rgb(255, 0, 255) : (orig[p] >> 1) & 0x7F7F7F;
        }
    s.save_bmp(path);
}

// Anteil des Bilds, der ausgeblendet ist, obwohl sich dort in der Engine binnen 3 s nichts ändert (ohne Zeigerkasten).
// Nur zur Auskunft: zeigt Animationen des Originals, die der Engine fehlen.
double hidden_but_still(Session& s, const Image& first, const Verdict& v) {
    std::vector<uint8_t> moved(kPixels, 0);
    for (int step = 0; step < 6; ++step) {
        run(s, 500);
        const Image now = draw(s);
        for (int p = 0; p < kPixels; ++p)
            if (!same_pixel(now[p], first[p])) moved[p] = 1;
    }
    int still = 0;
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            const size_t p = size_t(y) * kW + x;
            const bool cursor =
                x >= kCursorBoxX && x < kCursorBoxX + kCursorBox && y >= kCursorBoxY && y < kCursorBoxY + kCursorBox;
            still += v.mask[p] && !moved[p] && !cursor;
        }
    return double(still) / kPixels;
}

std::string percent(double v) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%.2f %%", v * 100);
    return buf;
}

}  // namespace

GRUNTZ_TEST(original_compare_rules) {
    // Die Maßstäbe aus docs/original-vergleich.md an gebauten Bildern.
    const Image grey(kPixels, 0x808080);
    Image almost = grey, off = grey, moving = grey;
    for (int p = 0; p < kPixels / 100 - 2000; ++p) off[p] = 0x80808A + 0x000800;  // knapp 1 % ungleich
    for (int p = 0; p < kPixels; ++p) almost[p] = 0x878787;
    const std::vector<const Image*> still = {&grey, &grey};
    check(compare(still, almost).ok(), "Abstand bis 8 je Farbanteil zählt als gleich");
    check(compare(still, off).ok(), "weniger als 1 % ungleich zählt noch");
    for (int p = 0; p < kPixels / 100 + 100; ++p) off[p] = 0xFFFFFF;
    check(!compare(still, off).ok(), "mehr als 1 % ungleich zählt nicht");
    for (int p = 0; p < kPixels / 10; ++p) moving[p] = 0;
    check(compare({&grey, &moving}, grey).ok(), "10 % Animation darf ausgeblendet werden");
    for (int p = 0; p < kPixels / 5; ++p) moving[p] = 0;
    check(!compare({&grey, &moving}, grey).ok(), "mehr als 15 % ausgeblendet zählt nicht");
    // Wandernde Fläche: Zeigt die Engine zu jeder Aufnahme ein passendes Bild, zählt sie wieder mit.
    Verdict w = compare({&grey, &moving}, grey);
    int n = 0;
    match_moving({&grey, &moving}, 2, [&] { return n++ == 0 ? grey : moving; }, w);
    check(w.ok(), "im selben Zeitpunkt getroffene Pixel sind nicht mehr ausgeblendet");
    Verdict still_hidden = compare({&grey, &moving}, grey);
    match_moving({&grey, &moving}, 1, [&] { return grey; }, still_hidden);
    check(!still_hidden.ok(), "was die Engine nur in einer Aufnahme trifft, bleibt ausgeblendet");
}

GRUNTZ_TEST_ORIGINAL(original_level_start) {
    const std::string ref = game_dir + "/../orig-ref";
    const bool images = std::getenv("GRUNTZ_ORIGINAL_BILDER") != nullptr;
    if (images) CreateDirectoryA((ref + "/vergleich").c_str(), nullptr);
    const GameData data(game_dir);
    const std::map<uint64_t, std::string> names = sound_names(data);
    const auto name = [&names](uint64_t h) {
        const auto it = names.find(h);
        return h == 0 ? std::string("-") : it != names.end() ? it->second : std::string("?");
    };

    int equal = 0, recorded = 0, image_equal = 0, sound_equal = 0;
    for (int i = 0; i < kLevels; ++i) {
        const std::string key = test::original_key(i);
        std::string dir = ref;
        dir.append("/level/").append(key).append("/");
        if (GetFileAttributesA((dir + "gueltig.txt").c_str()) == INVALID_FILE_ATTRIBUTES) {
            std::printf("     %s: keine gültige Aufnahme\n", key.c_str());
            continue;
        }
        // Aufnahmen a*: nach dem Klick auf den Ladebildschirm, vor dem Auftritt der Gruntz.
        std::vector<Image> frames;
        for (const std::string& f : files(dir + key + "-a*.bmp")) {
            Image img;
            if (read_bmp(dir + f, img)) frames.push_back(std::move(img));
        }
        int low = kPixels;
        for (const Image& f : frames) low = (std::min)(low, yellow(f));
        std::vector<const Image*> still;
        for (const Image& f : frames)
            if (yellow(f) <= low + kPromptExtraYellow) still.push_back(&f);
        const LevelSound orig = read_sound_log(dir + "sound.log");
        const bool usable = still.size() >= 3 && orig.intro != 0;
        check(usable, key + ": Aufnahme brauchbar (mindestens 3 ruhige Bilder, Tonprotokoll mit Musik)");
        if (!usable) continue;
        ++recorded;

        StartSink sink;
        Session s(data, kW, kH, &sink);
        s.start_level(test::original_level_path(i));
        run(s, 3 * kStepMs);
        const Image engine = draw(s);
        Verdict v = compare(still, engine);

        LevelSound mine;
        mine.intro = path_hash(data, sink.intro);
        mine.theme = path_hash(data, sink.theme);
        for (const auto& l : sink.loops) mine.loops.insert(path_hash(data, l.second));
        std::string why;
        if (mine.intro != orig.intro) why += " Intro " + name(orig.intro) + " statt " + name(mine.intro) + ";";
        if (mine.theme != orig.theme) why += " Thema " + name(orig.theme) + " statt " + name(mine.theme) + ";";
        for (const uint64_t h : orig.loops)
            if (!mine.loops.count(h)) why += " Dauergeräusch fehlt: " + name(h) + ";";
        for (const uint64_t h : mine.loops)
            if (!orig.loops.count(h)) why += " Dauergeräusch zu viel: " + name(h) + ";";

        std::string shot = ref;
        shot.append("/vergleich/").append(key);
        if (images) save_comparison(shot + ".bmp", *still.front(), engine, v);
        const double idle = hidden_but_still(s, engine, v);
        if (v.masked > kMaxMasked) {
            // Wandernder Hintergrund oder Wolkenschatten: die Phase suchen, die jede Aufnahme zeigt.
            Session moving(data, kW, kH, nullptr);
            moving.start_level(test::original_level_path(i));
            match_moving(still, kPhaseSpanMs / kStepMs,
                         [&] {
                             run(moving, kStepMs);
                             return draw(moving);
                         },
                         v);
        }
        image_equal += v.ok();
        sound_equal += why.empty();
        equal += v.ok() && why.empty();
        std::printf("     %s: Bild %s (ausgeblendet %s, davon in der Engine still %s) %s, Ton %s\n", key.c_str(),
                    percent(v.same).c_str(), percent(v.masked).c_str(), percent(idle).c_str(),
                    v.ok() ? "gleich" : "ABWEICHEND", why.empty() ? "gleich" : ("ABWEICHEND:" + why).c_str());

        // Nur zur Auskunft, nicht in der Zahl: einige Sekunden später, wenn die Gruntz da sind. Die Zeit seit dem
        // Levelstart ist nicht abgeglichen (Engine 9 s, Original je nach Rechner rund 17 s): Wanderndes weicht ab.
        std::vector<Image> later;
        for (const std::string& f : files(dir + key + "-b*.bmp")) {
            Image img;
            if (read_bmp(dir + f, img)) later.push_back(std::move(img));
        }
        if (later.size() >= 2) {
            std::vector<const Image*> b;
            b.reserve(later.size());
            for (const Image& f : later) b.push_back(&f);
            run(s, 6000);  // mit den 3 s oben zusammen 9 s
            const Image after = draw(s);
            const Verdict w = compare(b, after);
            // Ändert sich ein großer Teil des Bilds (Tafel des Trainings kommt und geht), sagt der Wert nichts.
            if (w.masked <= kMaxMasked * 2)
                std::printf("     %s: mit Gruntz %s (ausgeblendet %s, nur zur Auskunft)\n", key.c_str(),
                            percent(w.same).c_str(), percent(w.masked).c_str());
            if (images) save_comparison(shot + "-gruntz.bmp", *b.front(), after, w);
        }
    }
    std::printf("     aufgenommen %d, Startbild gleich %d, Ton gleich %d, beides %d von %d\n", recorded, image_equal,
                sound_equal, equal, kLevels);
    if (recorded > 0) gruntz::test::progress("same_as_original", equal, kLevels);
}
