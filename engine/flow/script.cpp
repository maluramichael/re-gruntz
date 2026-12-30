#include "flow/script.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "core/file.h"

namespace gruntz {
namespace {

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

bool parse_int(const std::string& s, int& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    const long v = std::strtol(s.c_str(), &end, 10);
    if (!end || *end != '\0') return false;
    out = int(v);
    return true;
}

struct Command {
    const char* name;
    ScriptStep::Kind kind;
    int numbers;  // Anzahl Zahlenwerte
    bool text;    // ein Textwert
};

const Command kCommands[] = {
    {"move", ScriptStep::Kind::Move, 2, false},         {"click", ScriptStep::Kind::Click, 2, false},
    {"sclick", ScriptStep::Kind::ShiftClick, 2, false}, {"rclick", ScriptStep::Kind::RightClick, 2, false},
    {"drag", ScriptStep::Kind::Drag, 4, false},         {"esc", ScriptStep::Kind::Escape, 0, false},
    {"button", ScriptStep::Kind::Button, 0, true},      {"grunt", ScriptStep::Kind::Grunt, 1, false},
    {"tile", ScriptStep::Kind::Tile, 2, false},         {"rtile", ScriptStep::Kind::RightTile, 2, false},
    {"cam", ScriptStep::Kind::Camera, 2, false},        {"shot", ScriptStep::Kind::Shot, 0, true},
    {"quit", ScriptStep::Kind::Quit, 0, false},         {"teleport", ScriptStep::Kind::Teleport, 2, false},
    {"give", ScriptStep::Kind::Give, 0, true},          {"key", ScriptStep::Kind::Key, 1, false},
    {"ckey", ScriptStep::Kind::CtrlKey, 1, false},
};

}  // namespace

std::string load_script_text(const std::string& arg) {
    if (arg.empty() || arg[0] != '@') return arg;
    std::string text;
    if (!read_text_file(arg.substr(1), text)) throw std::runtime_error("Skriptdatei nicht lesbar: " + arg.substr(1));
    std::istringstream in(text);
    std::string out, line;
    while (std::getline(in, line)) {
        const std::string t = trim(line);
        if (!t.empty() && t[0] != '#') out += t + ";";
    }
    return out;
}

std::vector<ScriptStep> parse_script(const std::string& text) {
    std::vector<ScriptStep> out;
    int32_t last = 0;
    std::stringstream all(text);
    std::string part;
    int index = 0;
    while (std::getline(all, part, ';')) {
        ++index;
        std::string s = trim(part);
        if (s.empty()) continue;
        const std::string where = "Skriptschritt " + std::to_string(index) + " (\"" + s + "\")";
        ScriptStep step;
        step.time_ms = last;
        // Zeit: "t=500:" absolut, "+500:" nach dem vorigen Schritt.
        const size_t colon = s.find(':');
        if (colon != std::string::npos && (s[0] == '+' || (s.size() > 2 && s[0] == 't' && s[1] == '='))) {
            const bool relative = s[0] == '+';
            int ms = 0;
            if (!parse_int(trim(s.substr(relative ? 1 : 2, colon - (relative ? 1 : 2))), ms) || ms < 0)
                throw std::runtime_error(where + ": Zeit ist keine Zahl ab 0");
            step.time_ms = relative ? last + ms : ms;
            s = trim(s.substr(colon + 1));
        }
        if (step.time_ms < last) throw std::runtime_error(where + ": Zeit liegt vor dem vorigen Schritt");
        // ',' trennt wie ein Leerzeichen: so braucht das Skript auf der Befehlszeile keine Anführungszeichen.
        std::replace(s.begin(), s.end(), ',', ' ');
        std::stringstream words(s);
        std::string name;
        words >> name;
        const Command* cmd = nullptr;
        for (const Command& c : kCommands)
            if (name == c.name) cmd = &c;
        if (!cmd)
            throw std::runtime_error(std::string(where).append(": unbekannter Befehl \"").append(name).append("\""));
        step.kind = cmd->kind;
        std::vector<std::string> args;
        for (std::string w; words >> w;) args.push_back(w);
        const size_t expected = size_t(cmd->numbers) + (cmd->text ? 1 : 0);
        if (args.size() != expected) {
            std::string why = where;
            why.append(": \"").append(name).append("\" erwartet ").append(std::to_string(expected));
            why.append(" Werte, nicht ").append(std::to_string(args.size()));
            throw std::runtime_error(why);
        }
        for (int i = 0; i < cmd->numbers; ++i)
            if (!parse_int(args[size_t(i)], step.v[i]))
                throw std::runtime_error(where + ": \"" + args[size_t(i)] + "\" ist keine Zahl");
        if (cmd->text) step.text = args.back();
        if (step.kind == ScriptStep::Kind::Grunt && step.v[0] < 1)
            throw std::runtime_error(where + ": Grunt-Nummer beginnt bei 1");
        last = step.time_ms;
        out.push_back(step);
    }
    return out;
}

ScriptPlayer::ScriptPlayer(std::vector<ScriptStep> steps) : steps_(std::move(steps)) {}

void ScriptPlayer::click_states(int x, int y, bool right, bool shift, std::deque<Micro>& out) {
    Micro m;
    m.op = Micro::Op::State;
    m.pointer.x = x;
    m.pointer.y = y;
    m.pointer.shift = shift;
    out.push_back(m);  // hinfahren (Menü: Knopf unter der Maus)
    (right ? m.pointer.right : m.pointer.left) = true;
    out.push_back(m);  // drücken
    (right ? m.pointer.right : m.pointer.left) = false;
    out.push_back(m);  // loslassen
}

void ScriptPlayer::expand(const ScriptStep& s, std::deque<Micro>& out) const {
    Micro m;
    switch (s.kind) {
        case ScriptStep::Kind::Move:
            m.pointer.x = s.v[0];
            m.pointer.y = s.v[1];
            out.push_back(m);
            break;
        case ScriptStep::Kind::Click:
        case ScriptStep::Kind::ShiftClick:
        case ScriptStep::Kind::RightClick:
            click_states(s.v[0], s.v[1], s.kind == ScriptStep::Kind::RightClick, s.kind == ScriptStep::Kind::ShiftClick,
                         out);
            break;
        case ScriptStep::Kind::Drag: {
            m.pointer.x = s.v[0];
            m.pointer.y = s.v[1];
            out.push_back(m);
            m.pointer.left = true;
            out.push_back(m);
            m.pointer.x = (s.v[0] + s.v[2]) / 2;
            m.pointer.y = (s.v[1] + s.v[3]) / 2;
            out.push_back(m);
            m.pointer.x = s.v[2];
            m.pointer.y = s.v[3];
            out.push_back(m);
            m.pointer.left = false;
            out.push_back(m);
            break;
        }
        case ScriptStep::Kind::Escape:
            m.escape = true;
            out.push_back(m);
            m.escape = false;
            out.push_back(m);
            break;
        case ScriptStep::Kind::Button:
        case ScriptStep::Kind::Grunt:
        case ScriptStep::Kind::Tile:
        case ScriptStep::Kind::RightTile:
            m.op = Micro::Op::Locate;
            m.step = s;
            out.push_back(m);
            break;
        case ScriptStep::Kind::Camera:
            m.op = Micro::Op::Camera;
            m.step = s;
            out.push_back(m);
            break;
        case ScriptStep::Kind::Shot:
            m.op = Micro::Op::Shot;
            m.step = s;
            out.push_back(m);
            break;
        case ScriptStep::Kind::Quit:
            m.op = Micro::Op::Quit;
            out.push_back(m);
            break;
        case ScriptStep::Kind::Key:
        case ScriptStep::Kind::CtrlKey:
            m.op = Micro::Op::Key;
            m.step = s;
            out.push_back(m);
            break;
        case ScriptStep::Kind::Teleport:
        case ScriptStep::Kind::Give:
            m.op = Micro::Op::Action;
            m.step = s;
            out.push_back(m);
            break;
    }
}

ScriptFrame ScriptPlayer::frame(int32_t now_ms, const Locator& locate) {
    while (next_ < steps_.size() && steps_[next_].time_ms <= now_ms) expand(steps_[next_++], queue_);

    ScriptFrame f;
    // Mauslage aus dem vorigen Teilschritt (Taste losgelassen bleibt losgelassen).
    const PointerInput keep = pointer_;
    while (!queue_.empty()) {
        const Micro m = queue_.front();
        queue_.pop_front();
        if (m.op == Micro::Op::Locate) {
            // Ziel erst jetzt suchen (Knopf der aktuellen Seite, Grunt an seiner aktuellen Stelle), dann klicken.
            int x = 0, y = 0;
            if (!locate || !locate(m.step, x, y)) {
                f.messages.push_back(
                    "Skript: Ziel nicht gefunden (" +
                    std::string(m.step.kind == ScriptStep::Kind::Button ? "button " + m.step.text : "grunt/tile") +
                    ")");
                continue;
            }
            std::deque<Micro> clicks;
            click_states(x, y, m.step.kind == ScriptStep::Kind::RightTile, false, clicks);
            queue_.insert(queue_.begin(), clicks.begin(), clicks.end());
            continue;
        }
        if (m.op == Micro::Op::State) {
            pointer_ = m.pointer;
            escape_ = m.escape;
            if (pointer_.x < 0) {  // Zustand ohne Lage (esc): Maus bleibt, wo sie war
                pointer_.x = keep.x;
                pointer_.y = keep.y;
            }
        } else if (m.op == Micro::Op::Camera) {
            f.camera = true;
            f.cam_x = m.step.v[0];
            f.cam_y = m.step.v[1];
        } else if (m.op == Micro::Op::Shot) {
            f.shots.push_back(m.step.text);
        } else if (m.op == Micro::Op::Quit) {
            f.quit = true;
        } else if (m.op == Micro::Op::Key) {
            f.keys.push_back(m.step.v[0]);
            f.ctrl = m.step.kind == ScriptStep::Kind::CtrlKey;
        } else if (m.op == Micro::Op::Action) {
            f.actions.push_back(m.step);
        }
        break;  // ein Teilschritt je Bild
    }
    f.pointer = pointer_;
    f.escape = escape_;
    return f;
}

}  // namespace gruntz
