// Chat of a network game (GRU-7631): two sessions in one process, and the list of lines by itself.
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "flow/chat.h"
#include "flow/keys.h"
#include "flow/session.h"
#include "made_up_files.h"
#include "net/memory_link.h"
#include "net_bot.h"
#include "two_sessions.h"

using namespace gruntz;
using gruntz::test::check;
using gruntz::test::CustomFolder;
using gruntz::test::kNetMap;
using gruntz::test::shot;
using gruntz::test::Two;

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

void open_lobby(Two& t) {
    auto door = std::make_unique<net::MemoryAcceptor>();
    net::MemoryAcceptor* d = door.get();
    check(t.host.host_game(std::move(door), kNetMap), "hosted");
    t.guest.join_game(d->connect());
    check(t.in_lobby(), "both in the lobby");
    t.step();
}

// Host and guest in the level. The host starts with the keys: the button picked there (BACK, then START) must not keep
// Enter from the chat afterwards.
bool start_match(Two& t) {
    open_lobby(t);
    type_line(t.guest, "see you there");
    tap(t.guest, key::Enter);
    for (const int code : {key::Up, key::Up, key::Enter}) tap(t.host, code);
    const bool runs = t.playing() && t.host.level() && t.guest.level();
    check(runs, "match started with the keys");
    return runs;
}

}  // namespace

GRUNTZ_TEST_DATA(flow_net_chat_lobby) {
    SoundList sounds;
    Two t(game_dir, &sounds);
    open_lobby(t);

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
}

GRUNTZ_TEST_DATA(flow_net_chat_level) {
    SoundList sounds;
    Two t(game_dir, &sounds);
    if (!start_match(t)) return;
    check(t.guest.chat().lines().empty(), "the level begins without the lines of the lobby");

    const SideBar& bar = *t.guest.level()->side_bar();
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
}

GRUNTZ_TEST_DATA(flow_net_chat_escape) {
    SoundList sounds;
    Two t(game_dir, &sounds);
    if (!start_match(t)) return;
    const SideBar& bar = *t.guest.level()->side_bar();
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

    type_line(t.host, "gg");
    tap(t.host, key::Enter);
    t.step();
    check(last_line(t.guest) == "Ann: gg", "lines arrive behind the question too");
    for (int i = 0; i < 300; ++i) t.step(50);
    check(t.guest.chat().lines().empty() && t.host.chat().lines().empty(), "the lines go away");
    check(t.same_state(), "same checksum on both sides");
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

    const bool enter = true;
    chat.open();
    check(chat.type(std::string(200, 'x'), 0, enter).size() == Chat::kMaxTyped, "at most 80 characters");
    check(!chat.is_open(), "sent and closed");
}
