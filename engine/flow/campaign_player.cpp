#include "flow/campaign_player.h"

#include <sstream>

#include "core/file.h"
#include "flow/route.h"

namespace gruntz::playthrough {
namespace {

constexpr uint32_t kLevelCapMs =
    120 * 60 * 1000;  // Spielzeit, danach gilt eine Route als hängend (Level 32: über 55 min)

bool is_order(const std::string& line) {
    for (const char* verb :
         {"walk ", "go ", "use ", "toy ", "toyon ", "useon ", "fire ", "attack ", "cast ", "read ", "give ", "drop "})
        if (line.compare(0, std::string(verb).size(), verb) == 0) return true;
    return false;
}

// Spielstand wie über die Knöpfe Save Game und Load Game: ablegen, gleich wieder laden, Stand vergleichen. Ein Stand
// ist Level plus Befehlsliste; stimmt die Prüfsumme, hat auch nichts anderes den Zustand geändert.
bool save_and_load(Session& s) {
    const uint32_t sum = s.level()->game().checksum(), at = s.level()->game().time_ms();
    if (!s.save_game() || !s.load_game() || !s.level()) return false;
    return s.level()->game().time_ms() == at && s.level()->game().checksum() == sum;
}

}  // namespace

std::string short_name(int index) {
    return index < 4 ? "T" + std::to_string(index + 1) : std::to_string(index - 3);
}

int level_index(const std::string& name) {
    for (int i = 0; i < kLevels; ++i)
        if (short_name(i) == name) return i;
    return -1;
}

std::string level_file(int index) {
    if (index < 4) return "AREA1/WORLDZ/TRAINING" + std::to_string(index + 1) + ".WWD";
    return "AREA" + std::to_string((index - 4) / 4 + 1) + "/WORLDZ/LEVEL" + std::to_string(index - 3) + ".WWD";
}

std::string route_file(int index) {
    const auto two = [](int n) { return std::string(n < 10 ? "0" : "") + std::to_string(n); };
    return two(index + 1) + (index < 4 ? "_training" + std::to_string(index + 1) : "_level" + two(index - 3)) +
           ".route";
}

std::vector<std::string> read_lines(const std::string& path) {
    std::vector<std::string> out;
    std::istringstream in = text_stream(path);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.push_back(line);
    }
    return out;
}

// Der Spielstand, an dem der Läufer spielt.
class SessionHost : public Host {
public:
    SessionHost(CampaignPlayer& p, std::string path) : p_(p), path_(std::move(path)) {}
    Game* game() override {
        LevelPlay* l = p_.s_.level();
        return l && l->path() == path_ && l->state() == GameState::Running ? &l->game() : nullptr;
    }
    void step() override {
        // Ein offenes Hilfebuch hält das Spiel an: ein Spieler klickt es weg. Zeigen und Drücken verbrauchen keine
        // Spielzeit, erst das Loslassen rechnet wieder einen Schritt; so zählt jeder step() genau kStepMs.
        if (p_.s_.level() && !p_.s_.level()->help_text().empty())
            p_.click_at(10, 10);
        else
            p_.update(SessionInput());
    }
    bool won() override {
        return !p_.s_.level() && p_.s_.last_booty().level_path == path_ && p_.s_.last_booty().survivors > 0;
    }

private:
    CampaignPlayer& p_;
    std::string path_;
};

CampaignPlayer::CampaignPlayer(Session& session, FrameHook frame) : s_(session), frame_(std::move(frame)) {}

void CampaignPlayer::update(const SessionInput& in) {
    s_.update(kStepMs, in);
    if (frame_ && !frame_(s_)) throw Aborted();
}

void CampaignPlayer::frames(int ms) {
    for (int t = 0; t < ms; t += kStepMs) update(SessionInput());
}

void CampaignPlayer::click_at(int x, int y) {
    SessionInput in;
    in.pointer.x = x;
    in.pointer.y = y;
    update(in);
    in.pointer.left = true;
    update(in);
    in.pointer.left = false;
    update(in);
}

bool CampaignPlayer::click_button(const std::string& name) {
    ScriptStep step;
    step.kind = ScriptStep::Kind::Button;
    step.text = name;
    int x = 0, y = 0;
    if (!s_.locate(step, x, y)) return false;
    click_at(x, y);
    frames(200);
    return true;
}

bool CampaignPlayer::menu_to_level(int index) {
    if (s_.level()) return false;
    if (s_.movie()) {
        click_at(320, 240);
        frames(200);
    }
    if (s_.frontend().state() == Frontend::State::Attract) {
        click_at(320, 240);
        frames(200);
    }
    // The clicks: the warpstone lands, the numbers of the area (after its fourth stage), on to the menu.
    for (int click = 0; click < 3 && s_.frontend().state() == Frontend::State::Booty; ++click) {
        frames(600);
        click_at(320, 240);
        frames(200);
    }
    const int area = index < 4 ? 0 : (index - 4) / 4 + 1;
    if (s_.frontend().page() == Frontend::Page::Main) click_button("SINGLEPLAYER");
    if (s_.frontend().page() == Frontend::Page::SinglePlayer) click_button("QUESTZ");
    if (s_.frontend().page() == Frontend::Page::Area) click_button("BACK");
    if (!click_button(area ? "AREA" + std::to_string(area) : "TRAINING")) return false;
    const int stage = index < 4 ? index + 1 : (index - 4) % 4 + 1;
    if (!click_button("STAGE" + std::to_string(stage))) return false;
    // Ladebildschirm: warten, bis der Balken voll ist, dann klicken. Sobald das Level da ist, bleibt die Maus ruhig und
    // die Levelzeit bei null, wie beim direkten Start.
    SessionInput in;
    in.pointer.x = 320;
    in.pointer.y = 240;
    for (int frame = 0; frame < 400 && !s_.level(); ++frame) {
        in.pointer.left = frame >= 40 && frame % 8 == 0;
        update(in);
    }
    return s_.level() != nullptr && s_.level()->path() == level_file(index);
}

void CampaignPlayer::leave_level() {
    SessionInput esc;
    esc.escape = true;
    frames(200);
    if (s_.level() && s_.level()->lost_dialog()) {  // Esc does nothing there
        click_button("QUIT");
        return;
    }
    update(esc);
    frames(200);
    click_button("YES");
}

bool CampaignPlayer::play_level(int index, const std::vector<std::string>& route, SaveCheck save, std::string& why) {
    SessionHost host(*this, level_file(index));
    Runner runner(host);
    size_t last_order = route.size();
    size_t orders = 0, order = 0;
    for (size_t i = 0; i < route.size(); ++i)
        if (is_order(route[i])) {
            last_order = i;
            ++orders;
        }
    for (size_t i = 0; i < route.size(); ++i) {
        if (on_order_ && is_order(route[i])) on_order_(++order, orders, route[i]);
        if (save == SaveCheck::Verify && i == last_order && s_.level() && !save_and_load(s_)) {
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

}  // namespace gruntz::playthrough
