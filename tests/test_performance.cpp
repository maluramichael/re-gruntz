// The performance display of anvil (re/perf.h, GRU-7137): settings, Ctrl+F11, the round trip of a network game, and
// that it is never drawn into the game's own picture.
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include <re/perf.h>

#include "app.h"
#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "core/game_options.h"
#include "flow/keys.h"
#include "flow/net_game.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "net/memory_link.h"
#include "net_bot.h"

using namespace gruntz;
using namespace gruntz::test;
using re::perf::Level;

namespace {

constexpr int kF10 = key::kFKeyBase + 10, kF11 = key::kFKeyBase + 11;
constexpr bool kCtrl = true, kAlone = false;
constexpr bool kBackground = true, kForeground = false;
constexpr bool kLoopback = true;

std::string options_file() {
    const char* temp = std::getenv("TEMP");
    return path_join(temp ? temp : ".", "re-gruntz-test-performance.ini");
}

void tap(Session& s, int k, bool ctrl) {
    SessionInput in;
    in.keys = {k};
    in.ctrl = ctrl;
    s.update(20, in);
}

bool same_picture(const Surface& a, const Surface& b) {
    for (int i = 0; i < a.width() * a.height(); ++i)
        if (a.pixels()[i] != b.pixels()[i]) return false;
    return true;
}

}  // namespace

// Off by default, both settings survive options.ini, and no unattended run may show the display.
GRUNTZ_TEST(performance_settings) {
    GameOptions o;
    check(o.performance_display == Level::Off && o.performance_corner == re::perf::Corner::TopRight,
          "off by default, top right");
    o.performance_display = Level::Detailed;
    o.performance_corner = re::perf::Corner::BottomLeft;
    check(write_game_options(options_file(), o), "written");
    GameOptions back;
    read_game_options(options_file(), back);
    check(back == o, "read back: detailed, bottom left");
    std::remove(options_file().c_str());

    Options run;
    check(performance_display_allowed(run, kForeground), "a normal game may show it");
    check(!performance_display_allowed(run, kBackground),
          "not in test screenshots and comparison pictures (background)");
    run.solve = true;
    check(!performance_display_allowed(run, kForeground), "not under the autopilot");
}

// Both sides of a network game measure the round trip with Ping and Pong and count their messages.
GRUNTZ_TEST(performance_latency) {
    auto door = std::make_unique<net::MemoryAcceptor>();
    net::MemoryAcceptor* d = door.get();
    net::MatchHost host(std::move(door), "Ann");
    net::MatchClient guest(d->connect(), "Bob");
    std::vector<net::Latency> at_host, at_guest;
    for (int i = 0; i < 40; ++i) {
        host.poll(50);
        guest.poll(50);
        for (const net::Latency& l : host.take_latencies()) at_host.push_back(l);
        for (const net::Latency& l : guest.take_latencies()) at_guest.push_back(l);
    }
    check(at_host.size() >= 2 && at_guest.size() >= 2, "a measurement every half second on both sides");
    if (at_host.empty() || at_guest.empty()) return;
    check(at_host.back().seat == 1 && at_guest.back().seat == 0, "the host measures seat 1, the guest the host");
    // The other side answers at its next poll, the answer is read at the own next one.
    check(at_host.back().ms == 50 && at_guest.back().ms == 50, "one poll of 50 ms there and back");
    check(host.messages_sent() > 4 && guest.messages_received() > 4, "messages counted");
    check(guest.phase() == net::Phase::Lobby && host.phase() == net::Phase::Lobby, "the lobby is not disturbed");
}

// Ctrl+F11 works in menu and level, is saved, stays when the F10 menu is used afterwards, does nothing in a run that
// does not allow it, and never changes the game's own picture.
GRUNTZ_TEST_DATA(performance_key_in_session) {
    const GameData data(game_dir);
    std::remove(options_file().c_str());
    Session s(data, 640, 480, nullptr);
    s.set_options_file(options_file());
    re::perf::Display& perf = s.performance();
    tap(s, kF11, kCtrl);
    check(perf.level() == Level::Off, "a test run does not allow it: the key does nothing");
    perf.set_allowed(true);
    tap(s, kF11, kAlone);
    check(perf.level() == Level::Off, "F11 alone does nothing");
    tap(s, kF11, kCtrl);
    check(perf.level() == Level::Small, "Ctrl+F11 in the menu: small");
    GameOptions saved;
    read_game_options(options_file(), saved);
    check(saved.performance_display == Level::Small, "stored in options.ini");

    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    for (int i = 0; i < 50; ++i) s.update(20, SessionInput());
    tap(s, kF11, kCtrl);
    check(perf.level() == Level::Detailed, "Ctrl+F11 in a level: detailed");
    tap(s, kF10, kAlone);
    check(s.menu_open(), "F10 opens the menu");
    tap(s, kF11, kCtrl);
    check(perf.level() == Level::Off, "Ctrl+F11 with the menu open: off");
    tap(s, key::kArrowLeft, kAlone);  // the menu writes its values: it must not bring the old level back
    read_game_options(options_file(), saved);
    check(saved.performance_display == Level::Off && perf.level() == Level::Off, "the menu keeps the new level");
    tap(s, kF10, kAlone);

    Surface off(640, 480), on(640, 480);
    s.draw(off);
    perf.set_level(Level::Detailed);
    perf.frame(1.0);
    s.draw(on);
    check(same_picture(off, on), "the game's picture is the same with the display on");
    std::remove(options_file().c_str());
}

// In a network lobby the display gets the latency of the other player, and forgets it when the game is left.
GRUNTZ_TEST_DATA(performance_network_session) {
    const GameData data(game_dir);
    Session host(data, 640, 480, nullptr), guest(data, 640, 480, nullptr);
    host.set_net("Ann", 0, kLoopback);
    guest.set_net("Bob", 0, kLoopback);
    host.performance().set_allowed(true);
    host.performance().set_level(Level::Detailed);
    auto door = std::make_unique<net::MemoryAcceptor>();
    net::MemoryAcceptor* d = door.get();
    check(host.host_game(std::move(door), kNetMap), "hosting");
    guest.join_game(d->connect());
    double now = 0;
    const auto run = [&] {
        for (int i = 0; i < 100; ++i) {
            host.update(20, SessionInput());
            guest.update(20, SessionInput());
            host.performance().frame(now += 0.02);
        }
    };
    const auto shows = [&](const std::string& text) {
        for (const std::string& line : host.performance().lines())
            if (line.find(text) != std::string::npos) return true;
        return false;
    };
    run();
    check(shows("bob  20 ms"), "the host sees the guest's round trip");
    guest.match()->leave();
    run();
    check(!shows("bob"), "gone with the player");
}
