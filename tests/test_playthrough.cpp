// Durchlauf der Kampagne mit Spielerbefehlen (Karte 3544, docs/durchspielen.md): Hauptmenü, Einzelspieler, Training 1
// bis 4, dann Level 1 bis 32 über Bootybildschirm und Gebietsseiten, am Ende der Abspann. Je Level eine Routendatei
// tests/playthrough/NN_name.route, zur Laufzeit gelesen. Kopflos, ohne Ton, feste Zeitschritte.
//
// Der Läufer liest den Spielzustand und ändert ihn nur über das, was ein Spieler hat: Mausklicks in den Menüs, die
// Befehle aus tests/playthrough/route.h im Level und die Knöpfe Save Game und Load Game. Nach einem Level ohne Route
// oder mit gescheiterter Route beginnt das nächste direkt (-level), die Kette ist dort unterbrochen.
//
// GRUNTZ_PLAY_FROM und GRUNTZ_PLAY_TO (T1 bis T4, 1 bis 32) grenzen die Strecke ein, GRUNTZ_PLAY_ROUTES liest die
// Routen aus einem anderen Ordner. Ein Teillauf meldet keine Fortschrittszahl.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "assets/world.h"
#include "check.h"
#include "flow/session.h"
#include "playthrough/route.h"

using namespace gruntz;
using gruntz::playthrough::kStepMs;
using gruntz::test::check;

namespace {

constexpr int kLevels = 36;
constexpr uint32_t kLevelCapMs = 30 * 60 * 1000;  // Spielzeit, danach gilt eine Route als hängend

// 0 bis 3 Training, danach Level 1 bis 32.
std::string short_name(int i) {
    return i < 4 ? "T" + std::to_string(i + 1) : std::to_string(i - 3);
}
std::string level_file(int i) {
    if (i < 4) return "AREA1/WORLDZ/TRAINING" + std::to_string(i + 1) + ".WWD";
    return "AREA" + std::to_string((i - 4) / 4 + 1) + "/WORLDZ/LEVEL" + std::to_string(i - 3) + ".WWD";
}
std::string route_file(int i) {
    const auto two = [](int n) { return std::string(n < 10 ? "0" : "") + std::to_string(n); };
    return two(i + 1) + (i < 4 ? "_training" + std::to_string(i + 1) : "_level" + two(i - 3)) + ".route";
}

std::string route_dir() {
    if (const char* env = std::getenv("GRUNTZ_PLAY_ROUTES")) return env;
    const std::string here = __FILE__;
    return here.substr(0, here.find_last_of("\\/")) + "/playthrough";
}

std::vector<std::string> read_lines(const std::string& path) {
    std::vector<std::string> out;
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.push_back(line);
    }
    return out;
}

int range_end(const char* variable, int fallback) {
    const char* v = std::getenv(variable);
    if (!v || !*v) return fallback;
    for (int i = 0; i < kLevels; ++i)
        if (short_name(i) == v) return i;
    check(false, std::string(variable) + ": unbekanntes Level " + v);
    return fallback;
}

void frames(Session& s, int ms) {
    for (int t = 0; t < ms; t += kStepMs) s.update(kStepMs, SessionInput());
}

// Linksklick an einer Bildstelle.
void click_at(Session& s, int x, int y) {
    SessionInput in;
    in.pointer.x = x;
    in.pointer.y = y;
    s.update(kStepMs, in);
    in.pointer.left = true;
    s.update(kStepMs, in);
    in.pointer.left = false;
    s.update(kStepMs, in);
}

bool click_button(Session& s, const std::string& name) {
    ScriptStep step;
    step.kind = ScriptStep::Kind::Button;
    step.text = name;
    int x = 0, y = 0;
    if (!s.locate(step, x, y)) return false;
    click_at(s, x, y);
    frames(s, 200);
    return true;
}

// Von Titel, Booty- oder Gebietsseite bis ins Level, wie ein Spieler.
bool menu_to_level(Session& s, int index) {
    if (s.level()) return false;
    if (s.movie()) {
        click_at(s, 320, 240);
        frames(s, 200);
    }
    if (s.frontend().state() == Frontend::State::Attract) {
        click_at(s, 320, 240);
        frames(s, 200);
    }
    if (s.frontend().state() == Frontend::State::Booty) {
        frames(s, 600);
        click_at(s, 320, 240);
        frames(s, 200);
    }
    const int area = index < 4 ? 0 : (index - 4) / 4 + 1;
    if (s.frontend().page() == Frontend::Page::Main) click_button(s, "SINGLEPLAYER");
    if (s.frontend().page() == Frontend::Page::SinglePlayer) click_button(s, "QUESTZ");
    if (s.frontend().page() == Frontend::Page::Area) click_button(s, "BACK");
    if (!click_button(s, area ? "AREA" + std::to_string(area) : "TRAINING")) return false;
    const int stage = index < 4 ? index + 1 : (index - 4) % 4 + 1;
    if (!click_button(s, "STAGE" + std::to_string(stage))) return false;
    // Ladebildschirm: warten, bis der Balken voll ist, dann klicken. Sobald das Level da ist, bleibt die Maus ruhig und
    // die Levelzeit bei null, wie beim direkten Start.
    SessionInput in;
    in.pointer.x = 320;
    in.pointer.y = 240;
    for (int frame = 0; frame < 400 && !s.level(); ++frame) {
        in.pointer.left = frame >= 40 && frame % 8 == 0;
        s.update(kStepMs, in);
    }
    return s.level() != nullptr && s.level()->path() == level_file(index);
}

class SessionHost : public playthrough::Host {
public:
    SessionHost(Session& s, std::string path) : s_(s), path_(std::move(path)) {}
    Game* game() override {
        LevelPlay* l = s_.level();
        return l && l->path() == path_ && l->state() == GameState::Running ? &l->game() : nullptr;
    }
    void step() override {
        // Ein offenes Hilfebuch hält das Spiel an: ein Spieler klickt es weg. Zeigen und Drücken verbrauchen keine
        // Spielzeit, erst das Loslassen rechnet wieder einen Schritt; so zählt jeder step() genau kStepMs.
        if (s_.level() && !s_.level()->help_text().empty())
            click_at(s_, 10, 10);
        else
            s_.update(kStepMs, SessionInput());
    }
    bool won() override { return !s_.level() && s_.last_booty().level_path == path_ && s_.last_booty().survivors > 0; }

private:
    Session& s_;
    std::string path_;
};

// Bei einem Hänger: was liegt wo, wer kann was.
void dump(Session& s) {
    LevelPlay* l = s.level();
    if (!l) {
        std::printf("     Level ist zu Ende (%s)\n", s.last_booty().survivors > 0 ? "gewonnen" : "verloren");
        return;
    }
    const Game& g = l->game();
    std::printf("     Levelzeit %u ms\n", g.time_ms());
    for (const GruntInfo& i : g.grunts())
        std::printf("     Grunt %d Team %d (%d,%d) Werkzeug '%s' Spielzeug '%s' Leben %d Ausdauer %d %s\n", i.id,
                    i.team, i.tile.x, i.tile.y, i.tool.c_str(), i.toy.c_str(), i.health, i.stamina,
                    i.busy ? "beschäftigt" : "untätig");
    for (const Game::Item& i : g.items())
        if (i.item != "COIN" && i.item != "HELPBOX")
            std::printf("     Gegenstand %s (%d,%d)\n", i.item.c_str(), i.tile.x, i.tile.y);
    const std::vector<std::string> slots = g.machine_slots();
    for (size_t i = 0; i < slots.size(); ++i)
        if (!slots[i].empty()) std::printf("     Maschine Platz %zu %s\n", i, slots[i].c_str());
    std::printf("     Brunnen %d, gebackene Gruntz %d, verdeckte Gegenstände %d\n", g.goo(), g.cooked_grunts(),
                g.hidden_items());
    for (const WwdObject& o : l->level().main_plane().objects)
        if (o.logic == "ExitTrigger") std::printf("     Fort (%d,%d)\n", o.x / 32, o.y / 32);
}

// Spielstand wie über die Knöpfe Save Game und Load Game: ablegen, gleich wieder laden, Stand vergleichen. Ein Stand
// ist Level plus Befehlsliste; stimmt die Prüfsumme, hat auch nichts anderes den Zustand geändert.
bool save_and_load(Session& s) {
    const uint32_t sum = s.level()->game().checksum(), at = s.level()->game().time_ms();
    if (!s.save_game() || !s.load_game() || !s.level()) return false;
    return s.level()->game().time_ms() == at && s.level()->game().checksum() == sum;
}

bool is_order(const std::string& line) {
    for (const char* verb :
         {"walk ", "go ", "use ", "toy ", "toyon ", "useon ", "fire ", "attack ", "cast ", "read ", "give ", "drop "})
        if (line.compare(0, std::string(verb).size(), verb) == 0) return true;
    return false;
}

// Ein Level von seiner Startlage bis zum Sieg. Der Spielstand wird vor dem letzten Befehl abgelegt und geladen (nach
// dem Sieg gibt es kein Level mehr, das man speichern könnte).
bool play_level(Session& s, int index, const std::vector<std::string>& route, std::string& why) {
    SessionHost host(s, level_file(index));
    playthrough::Runner runner(host);
    size_t last_order = route.size();
    for (size_t i = 0; i < route.size(); ++i)
        if (is_order(route[i])) last_order = i;
    for (size_t i = 0; i < route.size(); ++i) {
        if (i == last_order && s.level() && !save_and_load(s)) {
            why = "Spielstand nach dem Laden anders";
            return false;
        }
        if (!runner.run(route[i])) {
            why = "Zeile " + std::to_string(i + 1) + " '" + route[i] + "': " + runner.error();
            return false;
        }
        if (host.game() && host.game()->time_ms() > kLevelCapMs) {
            why = "über der Zeitgrenze";
            return false;
        }
    }
    if (!host.won()) {
        why = "die Route ist zu Ende, das Level nicht gewonnen";
        return false;
    }
    return true;
}

}  // namespace

GRUNTZ_TEST_DATA(playthrough_campaign) {
    const int from = range_end("GRUNTZ_PLAY_FROM", 0), to = range_end("GRUNTZ_PLAY_TO", kLevels - 1);
    const std::string progress_file = "playthrough_progress.ini", save_file = "playthrough_save.txt";
    std::remove(progress_file.c_str());
    std::remove(save_file.c_str());
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.set_progress_file(progress_file);
    s.set_save_file(save_file);

    int won = 0, chain = 0, direct = 0;
    bool unbroken = from == 0;
    std::string open;
    for (int i = from; i <= to; ++i) {
        const std::vector<std::string> route = read_lines(route_dir() + "/" + route_file(i));
        if (route.empty()) {
            open += " " + short_name(i);
            unbroken = false;
            continue;
        }
        // Weiter über die Menüs, wenn das Spiel das Level anbietet, sonst direkt.
        bool started = !s.level() && menu_to_level(s, i);
        const bool by_menu = started;
        if (!started) {
            s.start_level(level_file(i));
            started = s.level() != nullptr;
            ++direct;
        }
        std::string why = "Level lädt nicht";
        const bool ok = started && play_level(s, i, route, why);
        check(ok, "Level " + short_name(i) + (by_menu ? "" : " (direkt gestartet)") +
                      (ok ? " gewonnen" : " nicht gewonnen: " + why));
        if (ok) {
            ++won;
            if (unbroken && by_menu) ++chain;
        } else {
            unbroken = false;
            open += " " + short_name(i);
            dump(s);
            // Zurück ins Menü, wie über Esc und Yes.
            SessionInput esc;
            esc.escape = true;
            frames(s, 200);
            s.update(kStepMs, esc);
            frames(s, 200);
            click_button(s, "YES");
        }
        if (ok && i == kLevels - 1) check(s.movie() != nullptr, "nach Level 32 läuft der Abspann");
    }
    std::remove(progress_file.c_str());
    std::remove(save_file.c_str());
    std::printf("     gewonnen %d von %d, davon %d am Stück ab dem Hauptmenü, %d direkt gestartet\n", won,
                to - from + 1, chain, direct);
    if (!open.empty()) std::printf("     offen:%s\n", open.c_str());
    if (from == 0 && to == kLevels - 1) gruntz::test::progress("autopilot_levels", won, kLevels);
}
