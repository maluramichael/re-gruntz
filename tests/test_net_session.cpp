// Netzspiel von Menü bis Statistik (Karte 3440): zwei Sessions in einem Prozess, über Verbindungen im Speicher und über
// TCP auf 127.0.0.1. Braucht die Spieldaten. Nie auf 0.0.0.0 lauschen.
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "assets/custom_levels.h"
#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "flow/keys.h"
#include "flow/net_game.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "made_up_files.h"
#include "made_up_level.h"
#include "mods/level_files.h"
#include "mods/mod_set.h"
#include "net/memory_link.h"
#include "net/tcp.h"
#include "net_bot.h"
#include "os_compat.h"
#include "re/lobby_server.h"
#include "re/match_report.h"

using namespace gruntz;
using gruntz::test::check;
using gruntz::test::kNetMap;

namespace {

// Sleep(1) dauert sonst rund 15 ms: für die Socket-Fälle den Systemtakt auf 1 ms stellen.
struct FineSleep {
    FineSleep() { timeBeginPeriod(1); }
    ~FineSleep() { timeEndPeriod(1); }
    FineSleep(const FineSleep&) = delete;
    FineSleep& operator=(const FineSleep&) = delete;
};

bool click(Session& s, const std::string& id) {
    ScriptStep st;
    st.kind = ScriptStep::Kind::Button;
    st.text = id;
    SessionInput in;
    if (!s.locate(st, in.pointer.x, in.pointer.y)) return false;
    s.update(16, in);
    in.pointer.left = true;
    s.update(16, in);
    in.pointer.left = false;
    s.update(16, in);
    return true;
}

struct Two {
    explicit Two(const std::string& dir, SoundSink* guest_sink = nullptr)
        : data(dir), host(data, 640, 480, nullptr), guest(data, 640, 480, guest_sink) {
        host.set_net("Ann", 0, true);
        guest.set_net("Bob", 0, true);
    }
    GameData data;
    Session host, guest;
    bool sockets = false;

    void step(int ms = 20) {
        const SessionInput idle;
        host.update(ms, idle);
        guest.update(ms, idle);
        if (sockets) Sleep(0);
    }
    template <class F>
    bool until(F done, int ms = 20, int rounds = 4000) {
        for (int i = 0; i < rounds; ++i) {
            if (done()) return true;
            step(ms);
            if (sockets && i > 100) Sleep(1);
        }
        return done();
    }
    bool in_lobby() {
        return until([&] { return guest.match() && guest.match()->phase() == net::Phase::Lobby; });
    }
    bool playing() {
        return until([&] {
            return host.level() && guest.level() && host.match() && guest.match() && host.match()->turns_done() > 2 &&
                   guest.match()->turns_done() > 2;
        });
    }
    // Beide auf dieselbe Spielzeit bringen und die Prüfsummen vergleichen.
    bool same_state() {
        const SessionInput idle;
        for (int i = 0; i < 2000; ++i) {
            if (!host.level() || !guest.level()) return false;
            const uint32_t a = host.level()->game().time_ms(), b = guest.level()->game().time_ms();
            if (a == b) return host.level()->game().checksum() == guest.level()->game().checksum();
            (a < b ? host : guest).update(10, idle);
            if (sockets) Sleep(1);
        }
        return false;
    }
};

// Befehle des Testspielers durch die öffentlichen Befehlsfunktionen: im Netzspiel gehen sie an die Senke.
void play_commands(Session& s, uint32_t turn) {
    if (!s.level()) return;
    Game& g = s.level()->game();
    for (const GameCommand& c : test::net_bot(g, s.level()->level(), turn)) {
        switch (c.kind) {
            case GameCommand::Kind::Select:
                g.select(c.a, c.add);
                break;
            case GameCommand::Kind::SelectRect:
                g.select_rect(c.a, c.b, c.c, c.d, c.add);
                break;
            case GameCommand::Kind::Move:
                g.command_move(c.a, c.b);
                break;
            case GameCommand::Kind::Use:
                g.command_use(c.a, c.b);
                break;
            case GameCommand::Kind::GiveSlot:
                g.give_slot(c.a, c.b);
                break;
            case GameCommand::Kind::DropGrunt:
                g.drop_cooked_grunt(TilePos{c.a, c.b}, c.c - 1);
                break;
            default:
                break;
        }
    }
}

void play(Two& t, uint32_t turns) {
    uint32_t seen = 0;
    t.until(
        [&] {
            if (!t.host.match() || !t.guest.match()) return true;
            const uint32_t now = t.guest.match()->turns_done();
            for (; seen < now; ++seen) {
                play_commands(t.host, seen);
                play_commands(t.guest, seen);
            }
            return now >= turns;
        },
        50, 20000);
}

void shot(Session& s, const char* name) {
    const char* dir = std::getenv("GRUNTZ_SHOT_DIR");
    if (!dir) return;
    Surface screen(640, 480);
    s.draw(screen);
    screen.save_bmp(std::string(dir) + "/" + name);
}

// Stands in for the lobby server on 127.0.0.1: takes and answers the match reports, ignores the list.
struct ReportServer {
    re::lobby::UdpSocket socket;
    std::vector<re::match::Record> reports;
    bool open() { return socket.open(0x7f000001, 0, nullptr); }
    std::string setting() const { return "127.0.0.1:" + std::to_string(socket.local_port()); }
    void serve() {
        uint32_t ip = 0;
        uint16_t port = 0;
        std::vector<uint8_t> in;
        while (socket.receive(&ip, &port, &in, 0)) {
            re::match::Record r;
            if (!re::match::decode(in.data(), in.size(), &r)) continue;
            reports.push_back(r);
            socket.send(ip, port, re::match::answer());
        }
    }
};

enum class Consent { Off, On };
enum class Leaver { Host, Guest };
constexpr bool kLoopbackOnly = true;

// One match of two over TCP on 127.0.0.1, left by the guest or by the host, and what reached the server afterwards
// (long enough for every retry of the sender).
std::vector<re::match::Record> match_reports(const std::string& game_dir, Consent consent, Leaver who) {
    ReportServer server;
    Two t(game_dir);
    t.sockets = true;
    std::string error;
    std::unique_ptr<net::TcpListener> door = net::TcpListener::open(0, kLoopbackOnly, error);
    if (!server.open() || !door) {
        check(false, "server and host listen on 127.0.0.1 " + error);
        return {};
    }
    const uint16_t port = door->port();
    t.host.set_lobby(server.setting());
    t.guest.set_lobby(server.setting());
    t.host.set_match_report(consent == Consent::On);
    t.guest.set_match_report(true);  // only the host ever reports
    t.host.host_game(std::move(door), kNetMap);
    t.guest.join_game("127.0.0.1:" + std::to_string(port));
    if (!t.in_lobby()) {
        check(false, "guest in the lobby");
        return {};
    }
    // The name of the server is looked up in a thread of its own.
    for (int i = 0; i < 200; ++i) {
        t.step();
        server.serve();
        Sleep(1);
    }
    if (!click(t.host, "START") || !t.playing()) {
        check(false, "match runs");
        return {};
    }
    play(t, 100);
    Session& leaver = who == Leaver::Guest ? t.guest : t.host;
    SessionInput esc;
    esc.escape = true;
    leaver.update(20, SessionInput());
    leaver.update(20, esc);
    check(click(leaver, "YES"), "leaves the match");
    for (int i = 0; i < 400; ++i) {
        t.step(50);
        server.serve();
        Sleep(0);
    }
    return server.reports;
}

}  // namespace

GRUNTZ_TEST_DATA(flow_net_match_report) {
    const FineSleep fine;
    check(match_reports(game_dir, Consent::Off, Leaver::Host).empty(), "setting off: no report");
    const std::vector<re::match::Record> left = match_reports(game_dir, Consent::On, Leaver::Host);
    check(left.size() == 1, "host leaves early: exactly one report (" + std::to_string(left.size()) + ")");
    const std::vector<re::match::Record> done = match_reports(game_dir, Consent::On, Leaver::Guest);
    check(done.size() == 1, "match decided: exactly one report (" + std::to_string(done.size()) + ")");
    if (left.size() != 1 || done.size() != 1) return;
    check(left[0].ending == re::match::Ending::HostLeft && done[0].ending == re::match::Ending::Finished,
          "host left, then finished");
    const re::match::Record& r = left[0];
    check(r.game == "gruntz" && r.mode == "battlez" && r.players == 2 && r.lost_percent == 0 && r.ping_ms < 500 &&
              r.ping95_ms >= r.ping_ms && r.duration_seconds == 0,
          "plausible values: " + re::match::to_text(r));
}

// Lobby über die Menüknöpfe, Partie mit Befehlen beider Seiten und Computern, gleiche Stände, dann Aufgabe: beide
// kommen auf die Statistik und von dort zurück zur Mehrspieler-Seite.
GRUNTZ_TEST_DATA(flow_net_game_memory) {
    Two t(game_dir);
    auto door = std::make_unique<net::MemoryAcceptor>();
    net::MemoryAcceptor* d = door.get();
    check(t.host.host_game(std::move(door), kNetMap), "Host mit Karte aus GAME/MULTI");
    check(t.host.frontend().page() == Frontend::Page::NetLobby, "Host steht in der Lobby");
    t.guest.join_game(d->connect());
    check(t.in_lobby(), "Mitspieler in der Lobby");
    t.step();
    check(t.guest.frontend().net_lobby().seats[0] == "Ann - HOST" &&
              t.guest.frontend().net_lobby().seats[1] == "Bob - YOU" && !t.guest.frontend().net_lobby().host,
          "der Mitspieler sieht beide Namen");
    // Platz 3 Computer leicht (offen -> easy), Platz 4 niemand (viermal).
    check(click(t.host, "SEAT3"), "Platz 3 angeklickt");
    for (int i = 0; i < 4; ++i) click(t.host, "SEAT4");
    check(click(t.host, "MAXGRUNTZ"), "MaxGruntz erhöht");
    t.step();
    t.step();
    check(t.host.frontend().net_lobby().seats[2] == "COMPUTER EASY" &&
              t.guest.frontend().net_lobby().seats[2] == "COMPUTER EASY" &&
              t.guest.frontend().net_lobby().seats[3] == "NONE" && t.guest.frontend().net_lobby().max_gruntz == 9,
          "die Plätze kommen beim Mitspieler an");
    shot(t.host, "lobby-host.bmp");
    shot(t.guest, "lobby-mitspieler.bmp");
    check(click(t.host, "START"), "START");
    check(t.playing(), "beide im Level, Züge laufen");
    if (!t.host.level() || !t.guest.level()) return;
    check(t.host.level()->game().local_team() == 0 && t.guest.level()->game().local_team() == 1,
          "Host ist Team 0, Mitspieler Team 1");
    const Game& hg = t.host.level()->game();
    check(hg.is_human(0) && hg.is_human(1) && !hg.is_human(2) && !hg.battle_team(3).in_game &&
              hg.battle_team(2).difficulty == 0 && hg.battle_team(1).max_gruntz == 9,
          "Aufstellung wie in der Lobby");

    // Der Mitspieler schickt einen seiner Gruntz mit der Maus: erst Linksklick auf ihn, dann Rechtsklick.
    for (int i = 0; i < 100; ++i) t.step(50);
    int32_t mine = 0;
    TilePos from;
    for (const GruntInfo& g : hg.grunts())
        if (g.team == 1 && g.alive && !mine) {
            mine = g.id;
            from = g.tile;
        }
    LevelPlay& gl = *t.guest.level();
    gl.set_camera(tile_center(from.x) - 240, tile_center(from.y) - 240);
    int x = 0, y = 0;
    gl.tile_screen(from.x, from.y, x, y);
    SessionInput in;
    in.pointer.x = x;
    in.pointer.y = y;
    const auto press = [&](bool right) {
        t.guest.update(16, in);
        (right ? in.pointer.right : in.pointer.left) = true;
        t.guest.update(16, in);
        (right ? in.pointer.right : in.pointer.left) = false;
        t.guest.update(16, in);
    };
    press(false);
    check(t.until([&] { return gl.game().selection() == std::vector<int32_t>{mine}; }),
          "Auswahl kommt über das Netz an");
    check(hg.selection().empty(), "die Auswahl des Hosts bleibt leer");
    bool moved = false;
    for (int dir = 0; dir < 4 && !moved; ++dir) {
        gl.tile_screen(from.x + (dir == 0) - (dir == 1), from.y + (dir == 2) - (dir == 3), in.pointer.x, in.pointer.y);
        press(true);
        moved = t.until(
            [&] {
                GruntInfo g;
                return hg.grunt(mine, g) && g.tile != from;
            },
            20, 60);
    }
    check(moved, "der Grunt des Mitspielers läuft auch beim Host");

    play(t, 900);
    check(t.host.match() && t.guest.match() && t.guest.match()->turns_done() >= 900,
          "900 Züge ohne Abbruch (" + std::to_string(t.guest.match() ? t.guest.match()->turns_done() : 0) + ")");
    check(t.same_state(), "gleiche Prüfsumme auf beiden Seiten");
    shot(t.guest, "partie-mitspieler.bmp");

    // Rückfrage und Optionz offen: das Netzspiel läuft weiter.
    const uint32_t before = t.guest.match()->turns_done();
    SessionInput esc;
    esc.escape = true;
    t.host.update(20, esc);
    for (int i = 0; i < 100; ++i) t.step(50);
    check(t.host.level()->quit_dialog() && t.guest.match()->turns_done() > before + 30,
          "mit offener Rückfrage laufen die Züge weiter");
    check(click(t.host, "NO") && !t.host.level()->quit_dialog(), "No schließt sie");
    check(!t.host.restart_level() && !t.host.restart_from_checkpoint() && !t.host.save_game(),
          "kein Neustart, kein Kontrollpunkt, kein Speichern im Netzspiel");

    // Der Mitspieler gibt auf. Mit einem Computer läuft die Partie weiter, dann gibt auch der Host auf.
    t.guest.level()->game().resign();
    check(t.until([&] { return t.host.level() && t.host.level()->game().battle_team(1).defeated; }),
          "Aufgabe kommt beim Host an");
    check(t.until([&] { return t.guest.level() && t.guest.level()->status().find("You are out") == 0; }),
          "der Ausgeschiedene schaut zu");
    shot(t.guest, "ausgeschieden.bmp");
    t.host.level()->game().resign();
    check(t.until([&] { return !t.host.level() && !t.guest.level(); }, 50), "beide verlassen das Level");
    check(t.host.frontend().state() == Frontend::State::Booty && t.guest.frontend().state() == Frontend::State::Booty,
          "beide auf der Statistik");
    check(t.host.last_booty().net && t.host.last_booty().names[1] == "Bob" && t.guest.last_booty().local_team == 1,
          "mit den Namen der Spieler");
    shot(t.guest, "statistik.bmp");
    for (int i = 0; i < 40; ++i) t.step(20);
    SessionInput press_left;
    press_left.pointer.x = 300;
    press_left.pointer.y = 300;
    press_left.pointer.left = true;
    t.guest.update(20, press_left);
    press_left.pointer.left = false;
    for (int i = 0; i < 3; ++i) t.guest.update(20, press_left);
    check(t.guest.frontend().page() == Frontend::Page::Multiplayer && !t.guest.match(),
          "Klick führt zur Mehrspieler-Seite, Verbindung zu");
}

namespace {

struct SoundList : SoundSink {
    std::vector<std::string> played;
    Handle play(const std::string& path, float, float, bool) override {
        played.push_back(path);
        return 1;
    }
    void stop(Handle) override {}
    void set_volume(Handle, float) override {}
    void stop_all() override {}
    void music(const std::string&, const std::string&) override {}
    long chats() const { return long(std::count(played.begin(), played.end(), "GAME/SOUNDZ/CHAT")); }
};

// One frame with a key down, then one without.
void tap(Session& s, int code, const std::string& text = std::string()) {
    SessionInput in;
    in.keys = {code};
    in.text = text;
    in.escape = code == key::Esc;
    in.tool_key = code == 'T';
    s.update(20, in);
    s.update(20, SessionInput());
}

void type_line(Session& s, const std::string& text) {
    tap(s, key::Enter);
    for (const char c : text) tap(s, c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c, std::string(1, c));
}

std::string last_line(const Session& s) {
    return s.chat().lines().empty() ? std::string() : s.chat().lines().back().text;
}

}  // namespace

GRUNTZ_TEST_DATA(flow_net_chat) {
    SoundList sounds;
    Two t(game_dir, &sounds);
    auto door = std::make_unique<net::MemoryAcceptor>();
    net::MemoryAcceptor* d = door.get();
    check(t.host.host_game(std::move(door), kNetMap), "hosted");
    t.guest.join_game(d->connect());
    check(t.in_lobby(), "both in the lobby");
    t.step();

    type_line(t.guest, "hi, ready?");
    check(t.guest.chat().typed() == "hi, ready?", "typed in the lobby: " + t.guest.chat().typed());
    shot(t.guest, "chat-lobby-typing.bmp");
    tap(t.guest, key::Enter);
    t.step();
    check(
        !t.guest.chat().is_open() && last_line(t.guest) == "Bob: hi, ready?" && last_line(t.host) == "Bob: hi, ready?",
        "both see the line in the lobby: " + last_line(t.host));
    shot(t.host, "chat-lobby.bmp");
    check(t.host.match()->phase() == net::Phase::Lobby && sounds.chats() == 0, "still in the lobby, no sound");
    tap(t.host, key::Down);
    tap(t.host, key::Enter);
    check(!t.host.chat().is_open(), "Enter on a button chosen with the arrow keys belongs to the button");

    // BACK, then START: the button picked with the keys must not keep Enter from the chat in the level.
    for (const int code : {key::Up, key::Up, key::Enter}) tap(t.host, code);
    check(t.playing(), "match started with the keys");
    if (!t.host.level() || !t.guest.level()) return;
    check(t.guest.chat().lines().empty(), "the level begins without the lines of the lobby");

    SideBar& bar = *t.guest.level()->side_bar();
    const SideBar::Tab before = bar.tab();
    const std::vector<int32_t> selected = t.guest.level()->game().selection();
    type_line(t.guest, "fast grab -+[] d1");
    check(bar.tab() == before && bar.pos() == SideBar::Pos::Right, "typed letters do not reach the hotkeys");
    check(t.guest.level()->game().selection() == selected && t.guest.level()->armed() == LevelPlay::Armed::None,
          "neither groups nor T");
    tap(t.guest, key::Back);
    check(t.guest.chat().typed() == "fast grab -+[] d", "backspace: " + t.guest.chat().typed());
    shot(t.guest, "chat-level-typing.bmp");
    tap(t.guest, key::Enter);
    tap(t.host, key::Enter);
    tap(t.host, key::Enter);
    check(t.host.chat().is_open(), "Enter on an empty line leaves it open");
    check(last_line(t.host) == "Bob: fast grab -+[] d", "the line arrives in the level: " + last_line(t.host));
    check(sounds.chats() == 0, "the own line makes no sound");
    for (const char c : std::string("ok")) tap(t.host, c - 'a' + 'A', std::string(1, c));
    tap(t.host, key::Enter);
    t.step();
    check(last_line(t.guest) == "Ann: ok" && sounds.chats() == 1, "the line of another player makes one sound");
    shot(t.guest, "chat-level.bmp");

    // Esc closes the line and nothing else, also while it is still held down.
    tap(t.guest, key::Enter);
    SessionInput esc;
    esc.escape = true;
    for (int i = 0; i < 5; ++i) t.guest.update(20, esc);
    check(!t.guest.chat().is_open() && !t.guest.level()->quit_dialog(), "Esc closes only the line");
    t.guest.update(20, SessionInput());
    tap(t.guest, 'S');
    check(bar.tab() == SideBar::Tab::Resource, "afterwards the hotkeys work again");
    tap(t.guest, key::Esc);
    check(t.guest.level()->quit_dialog(), "and so does Esc");

    for (int i = 0; i < 300; ++i) t.step(50);
    check(t.guest.chat().lines().empty() && t.host.chat().lines().empty(), "the lines go away");
    check(t.same_state(), "same checksum on both sides");
}

// Abweichender Stand wird erkannt; verlässt ein Spieler die Partie, gewinnt der andere; geht der Host, endet sie.
GRUNTZ_TEST_DATA(flow_net_game_desync_and_leaving) {
    const auto start = [](Two& t) {
        auto door = std::make_unique<net::MemoryAcceptor>();
        net::MemoryAcceptor* d = door.get();
        t.host.host_game(std::move(door), kNetMap);
        t.guest.join_game(d->connect());
        if (!t.in_lobby()) return false;
        // Nur die beiden Menschen: Plätze 3 und 4 niemand.
        for (int seat = 2; seat < 4; ++seat)
            for (int i = 0; i < 4; ++i) click(t.host, "SEAT" + std::to_string(seat + 1));
        return t.host.start_net_game() && t.playing();
    };
    {
        Two t(game_dir);
        check(start(t), "Partie zu zweit");
        play(t, 100);
        check(t.same_state(), "gleich nach 100 Zügen");
        // An der Senke vorbei ändern: ab jetzt laufen die Stände auseinander.
        for (const GruntInfo& g : t.guest.level()->game().grunts())
            if (g.alive) {
                t.guest.level()->game().give_tool(g.id, "SHOVEL");
                break;
            }
        check(t.until([&] { return !t.host.level() && !t.guest.level(); }, 50), "beide Seiten brechen ab");
        check(t.host.frontend().net_message().find("Out of sync") == 0 &&
                  t.guest.frontend().net_message().find("Out of sync") == 0 && !t.host.match() && !t.guest.match(),
              "Meldung Out of sync auf beiden");
        shot(t.guest, "out-of-sync.bmp");
    }
    {
        Two t(game_dir);
        check(start(t), "Partie zu zweit");
        // Der Mitspieler verlässt die Partie über Esc und Yes: sein Team scheidet aus, der Host gewinnt.
        SessionInput esc;
        esc.escape = true;
        t.guest.update(20, SessionInput());
        t.guest.update(20, esc);
        check(click(t.guest, "YES") && !t.guest.level() && !t.guest.match() &&
                  t.guest.frontend().page() == Frontend::Page::Multiplayer,
              "Mitspieler zurück im Menü");
        check(t.until([&] { return t.host.frontend().state() == Frontend::State::Booty; }, 50),
              "der Host kommt auf die Statistik");
        check(t.host.last_booty().teams[0].winner, "und hat gewonnen");
    }
    {
        Two t(game_dir);
        check(start(t), "Partie zu zweit");
        SessionInput esc;
        esc.escape = true;
        t.host.update(20, SessionInput());
        t.host.update(20, esc);
        check(click(t.host, "YES") && !t.host.match(), "Host verlässt die Partie");
        check(t.until([&] { return !t.guest.level(); }) &&
                  t.guest.frontend().net_message() == "The host closed the game.",
              "Mitspieler zurück im Menü mit Grund");
    }
}

// Die Karte des Hosts muss zur eigenen passen, und nur Battlez-Karten aus dem Archiv werden geladen.
// A mod of one player must never reach a network game, the others do not have it.
GRUNTZ_TEST_DATA(flow_net_game_without_mods) {
    const char* temp = std::getenv("TEMP");
    const std::string dir = path_join(temp ? temp : ".", "mods-net");
    Two t(game_dir);
    LevelDiff diff;
    diff.level = kNetMap;
    diff.tiles[{0, 0}] = 1;
    diff.tiles[{0, 1}] = 45;
    write_level_diff(dir, "mine", diff);
    const ModSet mods = ModSet::load(dir);
    check(!mods.level_diff(kNetMap).empty(), "the mod changes the map");
    t.host.set_mods(mods);
    auto door = std::make_unique<net::MemoryAcceptor>();
    net::MemoryAcceptor* d = door.get();
    t.host.host_game(std::move(door), kNetMap);
    t.guest.join_game(d->connect());
    check(t.in_lobby() && t.host.start_net_game() && t.playing(), "host with a mod, guest without");
    if (!t.host.level() || !t.guest.level()) return;
    check(level_checksum(t.host.level()->level()) == level_checksum(load_level(t.data, kNetMap)), "original map");
    play(t, 50);
    check(t.same_state(), "same state after 50 turns");
}

GRUNTZ_TEST_DATA(flow_net_map_checks) {
    const GameData data(game_dir);
    const std::optional<OwnMap> own = own_net_map(data, "", kNetMap);
    check(own && own->size > 1000 && own->level == kNetMap, "eigene Karte erkannt");
    if (!own) return;
    check(!net_map_allowed(data, "AREA1/WORLDZ/LEVEL1.WWD") && !net_map_allowed(data, "C:/WINDOWS/WIN.INI") &&
              !net_map_allowed(data, "GAME/MULTI/../../AREA1/WORLDZ/LEVEL1.WWD") &&
              !net_map_allowed(data, "GAME/MULTI/GIBT ES NICHT.WWD") && !net_map_allowed(data, "game/multi/x.wwd"),
          "andere Pfade werden abgelehnt");
    for (const std::string& map :
         {std::string(kNetMap), std::string("GAME/MULTI/GIBT ES NICHT.WWD"), std::string("AREA1/WORLDZ/LEVEL1.WWD")}) {
        auto door = std::make_unique<net::MemoryAcceptor>();
        net::MemoryAcceptor* d = door.get();
        net::MatchHost fake(std::move(door), "Eve");
        Session guest(data, 640, 480, nullptr);
        guest.join_game(d->connect());
        const SessionInput idle;
        for (int i = 0; i < 10; ++i) {
            fake.poll(20);
            guest.update(20, idle);
        }
        fake.set_map(map);
        fake.start(own->size, map == kNetMap ? own->hash + 1 : own->hash);  // falsche Prüfsumme bzw. falsche Karte
        for (int i = 0; i < 20; ++i) {
            fake.poll(20);
            guest.update(20, idle);
        }
        check(!guest.level() && !guest.match() && guest.frontend().net_message() == "Your copy of the map differs." &&
                  fake.take_left() == std::vector<int>{1},
              "abgelehnt: " + map);
    }
}

namespace {

// A Custom folder of one player, empty at the start and removed again.
class CustomFolder {
public:
    explicit CustomFolder(const std::string& name) {
        const char* const temp = std::getenv("TEMP");
        dir_ = path_join(temp ? temp : ".", name);
        make_directory(dir_);
        clear();
    }
    ~CustomFolder() { clear(); }
    CustomFolder(const CustomFolder&) = delete;
    CustomFolder& operator=(const CustomFolder&) = delete;
    CustomFolder(CustomFolder&&) = delete;
    CustomFolder& operator=(CustomFolder&&) = delete;

    const std::string& dir() const { return dir_; }
    void put(const std::string& name, const std::vector<uint8_t>& bytes) const {
        write_file(path_join(dir_, name), bytes);
    }
    void clear() const {
        for (const std::string& name : list_files(dir_, "*")) std::remove(path_join(dir_, name).c_str());
    }

private:
    std::string dir_;
};

constexpr char kCustomMap[] = "CUSTOM/My Map.wwd";

// Host and guest, each with a Custom folder. The host always has the map.
struct CustomGame : Two {
    explicit CustomGame(const std::string& game_dir) : Two(game_dir) {
        host_files.put("My Map.wwd", test::made_up_battle_level());
        host.frontend().set_custom_dir(host_files.dir());
        guest.frontend().set_custom_dir(guest_files.dir());
    }
    bool open() {
        auto door = std::make_unique<net::MemoryAcceptor>();
        net::MemoryAcceptor* const d = door.get();
        if (!host.host_game(std::move(door), kCustomMap)) return false;
        guest.join_game(d->connect());
        if (!in_lobby()) return false;
        for (int i = 0; i < 10; ++i) step();  // the answer about the map and back into the view
        return true;
    }
    const NetLobbyView& host_view() { return host.frontend().net_lobby(); }
    const NetLobbyView& guest_view() { return guest.frontend().net_lobby(); }

    CustomFolder host_files{"re-gruntz-custom-host"}, guest_files{"re-gruntz-custom-guest"};
};

}  // namespace

// The same file on both sides: the match starts and stays in step for 30 s.
GRUNTZ_TEST_DATA(flow_net_custom_map) {
    CustomGame t(game_dir);
    t.guest_files.put("my map.WWD", test::made_up_battle_level());  // Windows tells no upper and lower case apart
    t.host_files.put("Quest.wwd", test::made_up_level());
    t.host_files.put("Broken.wwd", {1, 2, 3});
    t.host.jump_to("host");
    const std::vector<std::string> maps = t.host.frontend().net_maps();
    check(maps.size() == 9 && maps.back() == kCustomMap,
          "after the maps of the archive only the Battlez map of the folder (" + std::to_string(maps.size()) + ")");
    check(click(t.host, "MORE") && t.host.frontend().page() == Frontend::Page::NetHost, "MORE MAPZ");
    shot(t.host, "host-custom.bmp");
    check(click(t.host, "MORE") && click(t.host, "MORE"), "and around again");
    int x = 0, y = 0;
    check(t.host.frontend().button_center("HOSTMAP9", x, y), "the own map has a button");

    check(t.open(), "guest in the lobby");
    check(t.host_view().map == "My Map" && t.guest_view().map == "My Map", "both see the name of the map");
    check(t.host_view().can_start && t.guest_view().info == "Waiting for the host to start.", "nothing is missing");
    shot(t.host, "lobby-custom-host.bmp");
    check(click(t.host, "MAP"), "MAP");
    t.step();
    check(t.host_view().map == "RUMBLE IN THE ROCKZ", "goes on to the first map: " + t.host_view().map);
    for (int i = 0; i < 8; ++i) click(t.host, "MAP");
    t.step();
    check(t.host_view().map == "My Map", "and comes back to the own one: " + t.host_view().map);
    for (int i = 0; i < 10; ++i) t.step();
    check(click(t.host, "START") && t.playing(), "the match runs");
    if (!t.host.level() || !t.guest.level()) return;
    play(t, 300);
    check(
        t.guest.match() && t.guest.match()->turns_done() >= 300 && t.host.level()->game().state() == GameState::Running,
        "30 s of game time");
    check(t.same_state(), "same state on both sides");
    shot(t.guest, "custom-match.bmp");
}

// Without the file the guest reads what to do and the host cannot start; once the file is there, it goes on.
GRUNTZ_TEST_DATA(flow_net_custom_map_missing) {
    CustomGame t(game_dir);
    check(t.open(), "guest in the lobby");
    check(t.guest_view().info == "Put My Map.wwd into your Custom folder.", "guest: " + t.guest_view().info);
    check(t.host_view().seats[1] == "Bob - NO MAP" && t.host_view().info == "Bob does not have this map.",
          "host: " + t.host_view().seats[1] + ", " + t.host_view().info);
    check(!t.host_view().can_start && !t.host.start_net_game(), "no start");
    shot(t.host, "custom-missing-host.bmp");
    shot(t.guest, "custom-missing-guest.bmp");
    t.guest_files.put("My Map.wwd", test::made_up_battle_level());
    check(t.until([&] { return t.host_view().can_start; }, 20, 300) && t.host_view().seats[1] == "Bob" &&
              t.guest_view().info == "Waiting for the host to start.",
          "the file is found without joining again");
    // The host loses the file: a message instead of a start.
    t.host_files.clear();
    check(!t.host.start_net_game(), "the host cannot start without the file");
    t.step();
    check(t.host_view().info == "This map is gone. Choose another one.", "host: " + t.host_view().info);
}

// Another file under the same name, in the lobby and in the last moment before the start.
GRUNTZ_TEST_DATA(flow_net_custom_map_changed) {
    CustomGame t(game_dir);
    std::vector<uint8_t> changed = test::made_up_battle_level();
    changed[test::kWwdTiles] = 2;
    t.guest_files.put("My Map.wwd", changed);
    const std::string differs = "Your My Map.wwd differs. Put My Map.wwd of the host into your Custom folder.";
    check(t.open(), "guest in the lobby");
    check(t.guest_view().info == differs, "guest: " + t.guest_view().info);
    check(t.host_view().seats[1] == "Bob - NO MAP" && !t.host.start_net_game(), "the host sees it and cannot start");
    shot(t.guest, "custom-changed-guest.bmp");

    t.guest_files.put("My Map.wwd", test::made_up_battle_level());
    check(t.until([&] { return t.host_view().can_start; }, 20, 300), "the right file");
    t.guest_files.put("My Map.wwd", changed);
    check(t.host.start_net_game() && t.until([&] { return !t.guest.match(); }), "changed again: the guest gives up");
    check(!t.guest.level() && t.guest.frontend().net_message() == differs,
          "with the reason: " + t.guest.frontend().net_message());
}

// Broken and hostile files and names: never a crash, never a file outside of the folder. Needs no game data.
GRUNTZ_TEST(net_custom_map_files) {
    const CustomFolder folder("re-gruntz-custom-files");
    folder.put("GRUNTZ.REZ", test::made_up_archive());
    const GameData data(folder.dir());
    const std::vector<uint8_t> good = test::made_up_battle_level();
    folder.put("Good.wwd", good);
    folder.put("Empty.wwd", {});
    folder.put("Cut.wwd", std::vector<uint8_t>(good.begin(), good.begin() + std::ptrdiff_t(good.size() / 2)));
    folder.put("Quest.wwd", test::made_up_level());
    folder.put("Alone.wwd", test::made_up_level("Battlez", 8, 6, {{"GruntCreationPoint", 1, 1, 0}}));
    folder.put("Teams.wwd", test::made_up_level("Battlez", 8, 6,
                                                {{"GruntCreationPoint", 1, 1, 0}, {"GruntCreationPoint", 2, 1, 7}}));
    folder.put(std::string(80, 'x') + ".wwd", good);
    folder.put("Note.txt", good);
    check(custom_net_maps(folder.dir()) == std::vector<std::string>{"CUSTOM/Good.wwd"}, "only the good map is listed");
    const std::optional<OwnMap> own = own_net_map(data, folder.dir(), "CUSTOM/GOOD.WWD");
    check(own && own->size == good.size() && own->hash == net::hash_bytes(good.data(), good.size()) &&
              own->level == path_join(folder.dir(), "Good.wwd"),
          "found in any case");
    for (const char* const map :
         {"CUSTOM/Empty.wwd", "CUSTOM/Cut.wwd", "CUSTOM/Quest.wwd", "CUSTOM/Alone.wwd", "CUSTOM/Teams.wwd",
          "CUSTOM/Note.txt", "CUSTOM/", "CUSTOM/.wwd", "CUSTOM/./Good.wwd", "CUSTOM/../re-gruntz-custom-files/Good.wwd",
          "CUSTOM\\Good.wwd", "CUSTOM/*.wwd", "Good.wwd", ""})
        check(!own_net_map(data, folder.dir(), map), std::string("refused: ") + map);
    check(custom_net_maps("").empty() && custom_net_maps(path_join(folder.dir(), "none")).empty(),
          "no folder, no maps");
}

// A line stays 5 s, with four or more 3 s, one after the other, at most eight.
GRUNTZ_TEST(net_chat_lines) {
    const CustomFolder folder("re-gruntz-chat-lines");
    folder.put("GRUNTZ.REZ", test::made_up_archive());
    const GameData data(folder.dir());
    Chat chat(data);
    chat.add("Ann", "one", 0);
    chat.update(4000);
    chat.add("Bob", "two", 1);
    chat.update(999);
    check(chat.lines().size() == 2, "both stand");
    chat.update(1);
    check(chat.lines().size() == 1 && chat.lines()[0].text == "Bob: two", "the first goes after 5 s");
    chat.update(4999);
    check(chat.lines().size() == 1, "the second has its own 5 s");
    for (int i = 0; i < 12; ++i) chat.add("Ann", std::to_string(i), 0);
    check(chat.lines().size() == Chat::kMaxLines && chat.lines().back().text == "Ann: 11", "at most eight");
    chat.update(1);
    chat.update(2999);
    check(chat.lines().size() == Chat::kMaxLines - 1, "a line stays there");
    chat.update(1);
    check(chat.lines().size() == Chat::kMaxLines - 2, "3 s while many stand");

    chat.open();
    check(chat.type(std::string(200, 'x'), 0, true).size() == Chat::kMaxTyped, "at most 80 characters");
    check(!chat.is_open(), "sent and closed");
}

// Menüseiten: HOST und JOIN sind wählbar, die Felder nehmen Tasten an.
GRUNTZ_TEST_DATA(flow_net_menu) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.set_net("Ann", 0, true);
    s.jump_to("main");
    const SessionInput idle;
    s.update(16, idle);
    check(click(s, "MULTIPLAYER") && s.frontend().page() == Frontend::Page::Multiplayer, "MULTIPLAYER wählbar");
    shot(s, "mehrspieler.bmp");
    check(click(s, "JOIN") && s.frontend().page() == Frontend::Page::NetJoin, "JOIN");
    const auto type = [&](std::initializer_list<int> keys, bool shift = false) {
        for (const int k : keys) {
            SessionInput in;
            in.keys = {k};
            in.pointer.shift = shift;
            s.update(16, in);
        }
    };
    type({'1', '2', '7', 0xBE, key::Num0, key::NumDecimal, '0', 0xBE, '1', 'X', key::Back});
    check(s.frontend().net_address() == "127.0.0.1", "Adresse getippt: " + s.frontend().net_address());
    check(click(s, "NAME"), "Feld Name");
    type({key::Back, key::Back, key::Back});
    type({'Z'}, true);
    type({'E', 'D'});
    check(s.frontend().net_name() == "Zed", "Name getippt: " + s.frontend().net_name());
    shot(s, "join.bmp");
    check(click(s, "BACK") && click(s, "HOST") && s.frontend().page() == Frontend::Page::NetHost, "HOST");
    // A real installation has a map in its Custom folder, listed after those of the archive (GRU-7629).
    const std::vector<std::string>& maps = s.frontend().net_maps();
    check(std::count_if(maps.begin(), maps.end(),
                        [](const std::string& m) { return m.rfind("GAME/MULTI/", 0) == 0; }) == 8 &&
              maps.front().rfind("GAME/MULTI/", 0) == 0,
          "acht Karten aus GAME/MULTI");
    shot(s, "host.bmp");
    // Beitritt zu einem Port, auf dem niemand lauscht (nur 127.0.0.1): sauber zurück ins Menü.
    check(!s.join_game(std::string("127.0.0.1:99999")) && !s.match(), "unmöglicher Port abgelehnt");
}

// The name typed on the JOIN page is kept in options.ini; a name of -name goes first and is not written (GRU-7627).
GRUNTZ_TEST_DATA(flow_net_name_is_remembered) {
    const GameData data(game_dir);
    const char* const temp = std::getenv("TEMP");
    const std::string folder = path_join(temp ? temp : ".", "re-gruntz-net-name");
    _mkdir(folder.c_str());
    const std::string file = path_join(folder, "options.ini");
    std::remove(file.c_str());
    const auto stored = [&file] {
        GameOptions o;
        read_game_options(file, o);
        return o.player_name;
    };
    {
        Session s(data, 640, 480, nullptr);
        s.set_options_file(file);
        check(s.frontend().net_name() == "Player", "no name stored: " + s.frontend().net_name());
        s.jump_to("main");
        s.update(16, SessionInput());
        check(click(s, "MULTIPLAYER") && click(s, "JOIN") && click(s, "NAME"), "JOIN, field NAME");
        for (int i = 0; i < 8; ++i) {
            SessionInput in;
            in.keys = {i < 6 ? int(key::Back) : i == 6 ? 'E' : 'D'};
            s.update(16, in);
        }
        check(s.frontend().net_name() == "ed" && stored() == "ed", "typed and written: " + stored());
    }
    {
        Session s(data, 640, 480, nullptr);
        s.set_options_file(file);
        check(s.frontend().net_name() == "ed", "the next start: " + s.frontend().net_name());
    }
    for (const bool switch_first : {true, false}) {
        Session s(data, 640, 480, nullptr);
        if (switch_first) s.set_net("Ann", 0, kLoopbackOnly);
        s.set_options_file(file);
        if (!switch_first) s.set_net("Ann", 0, kLoopbackOnly);
        check(s.frontend().net_name() == "Ann" && stored() == "ed", "-name goes first: " + s.frontend().net_name());
    }
    GameOptions long_name;
    long_name.player_name = "  A\x01name that is far too long";
    check(write_game_options(file, long_name), "written");
    Session s(data, 640, 480, nullptr);
    s.set_options_file(file);
    check(s.frontend().net_name() == "Aname that is fa", "cleaned: " + s.frontend().net_name());
}

// Derselbe Ablauf über echte Sockets auf 127.0.0.1.
GRUNTZ_TEST_DATA(flow_net_game_tcp) {
    const FineSleep fine;
    Two t(game_dir);
    t.sockets = true;
    std::string error;
    std::unique_ptr<net::TcpListener> door = net::TcpListener::open(0, true, error);
    check(door != nullptr, "lauscht auf 127.0.0.1 " + error);
    if (!door) return;
    const uint16_t port = door->port();
    check(t.host.host_game(std::move(door), kNetMap), "Host");
    check(t.guest.join_game("127.0.0.1:" + std::to_string(port)), "Beitritt über TCP");
    check(t.in_lobby(), "Lobby");
    check(t.host.start_net_game() && t.playing(), "Partie läuft");
    play(t, 600);
    check(t.guest.match() && t.guest.match()->turns_done() >= 600, "600 Züge über TCP");
    check(t.same_state(), "gleiche Prüfsumme");
}
