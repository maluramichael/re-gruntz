// Pflichttests Ton und Bild (Karte 3470, Playbook HANDBUCH.md Abschnitt 28): nach Überspringen, Laden, Szenenwechsel,
// bei verschiedenem Takt und im Zeitraffer. Der Tonausgang ist ein Doppel, das seine Stelle meldet.
#include <cstdlib>
#include <set>
#include <string>

#include <re/timeline.h>

#include "assets/rez_archive.h"
#include "check.h"
#include "flow/autopilot.h"
#include "flow/level_play.h"
#include "flow/session.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

struct TimedSink : SoundSink {
    Handle next = 1, clip = 0;
    std::set<Handle> loops;
    int heard = 0;  // Stelle des Filmtons in ms
    Handle play(const std::string&, float, float, bool loop) override {
        if (loop) loops.insert(next);
        return next++;
    }
    void stop(Handle h) override {
        loops.erase(h);
        if (h == clip) clip = 0;
    }
    void set_volume(Handle, float) override {}
    void stop_all() override {
        loops.clear();
        clip = 0;
    }
    void music(const std::string&, const std::string&) override {}
    Handle play_clip(std::shared_ptr<const SoundClip>, float) override {
        heard = 0;
        return clip = next++;
    }
    int position_ms(Handle h) override { return h && h == clip ? heard : -1; }
};

bool at(const MoviePlay& m, int ms) {
    return std::abs(m.frame() - int(ms / m.frame_ms())) <= 1;
}

}  // namespace

GRUNTZ_TEST_DATA(sync_film_follows_sound) {
    const GameData data(game_dir);
    TimedSink sink;
    Session s(data, 640, 480, &sink);
    if (!s.play_movies({"LOGO", "INTRO"})) {
        check(false, "Filme fehlen im Spielordner (MOVIEZ)");
        return;
    }
    SessionInput in;
    // Die Schleife hing 2 s, die App gibt höchstens 100 ms weiter: das Bild folgt trotzdem dem Ton.
    sink.heard = 2000;
    s.update(100, in);
    check(s.movie() && at(*s.movie(), 2000), "Bild folgt dem Ton, obwohl Zeit verloren ging");
    // (a) Überspringen: der neue Film beginnt mit Bild und Ton bei null.
    const SoundSink::Handle first = sink.clip;
    in.pointer.left = true;
    s.update(20, in);
    in.pointer.left = false;
    s.update(20, in);
    check(s.movie() && sink.clip != first && sink.clip && at(*s.movie(), 0), "nach dem Überspringen beide am Anfang");
}

GRUNTZ_TEST_DATA(sync_tick_rates) {
    const GameData data(game_dir);
    // (d) 50 und 60 Bilder je Sekunde, (e) Zeitraffer ohne Ton: nach 3 s Ablaufzeit steht dasselbe Bild.
    int frame[3] = {};
    const int steps[3] = {20, 0, 80};
    for (int run = 0; run < 3; ++run) {
        Session s(data, 640, 480, nullptr);
        if (!s.play_movies({"INTRO"})) {
            check(false, "Filme fehlen im Spielordner (MOVIEZ)");
            return;
        }
        re::Timeline sixty(1000.0, 100);
        const SessionInput in;
        for (int t = 0, i = 0; t < 3000; ++i) {
            const int ms = steps[run] ? (std::min)(steps[run], 3000 - t) : (std::min)(sixty.due(1.0 / 60), 3000 - t);
            s.update(ms, in);
            t += ms;
        }
        frame[run] = s.movie() ? s.movie()->frame() : -1;
    }
    check(frame[0] > 0 && std::abs(frame[0] - frame[1]) <= 1 && frame[0] == frame[2],
          "50 Hz, 60 Hz und Zeitraffer enden beim selben Filmbild (" + std::to_string(frame[0]) + ", " +
              std::to_string(frame[1]) + ", " + std::to_string(frame[2]) + ")");
    re::Timeline t(1000.0, 100);
    check(t.due(0.02, 4) == 80 && t.due(5.0) == 100,
          "Zeitquelle: Zeitraffer vervielfacht, lange Pausen werden gekappt");
}

GRUNTZ_TEST_DATA(sync_jumps) {
    const GameData data(game_dir);
    TimedSink sink;
    Session s(data, 640, 480, &sink);
    for (int n = 1; n <= 32 && sink.loops.empty(); ++n) s.start_level(find_level_path(data, std::to_string(n)));
    const size_t loops = sink.loops.size();
    check(loops > 0, "ein Level mit Dauergeräusch gefunden");
    const SessionInput in;
    for (int i = 0; i < 500; ++i) s.update(20, in);
    // (b) Laden: Kontrollpunkt und Spielstand.
    s.level()->save_checkpoint();
    check(s.restart_from_checkpoint() && sink.loops.size() == loops,
          "nach dem Kontrollpunkt laufen die Dauergeräusche wieder");
    s.set_save_file("sync_test_save.txt");
    check(s.save_game() && s.load_game() && sink.loops.size() == loops, "nach dem Laden genau einmal");
    std::remove("sync_test_save.txt");
    // (c) Szenenwechsel: Level geschafft, zurück ins Menü.
    solve_level(*s.level());
    for (int i = 0; i < 10 && s.level(); ++i) s.update(20, in);
    check(!s.level() && sink.loops.empty(), "beim Verlassen des Levels enden alle Geräusche");
}
