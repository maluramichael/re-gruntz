// Netzmodul (Karte 3440, engine/net) ohne Spieldaten: Protokoll samt kaputten Paketen, Lobby und Lockstep mit einer
// kleinen Ersatzsimulation, einmal über Verbindungen im Speicher und einmal über TCP auf 127.0.0.1. Nie auf 0.0.0.0
// lauschen: sonst fragt die Windows-Firewall mit einem Dialog nach.
#include "os_compat.h"  // zuerst: unter Windows winsock2.h vor windows.h

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "check.h"
#include "net/match.h"
#include "net/memory_link.h"
#include "net/tcp.h"

using namespace gruntz::net;
using gruntz::test::check;

namespace {

// Sleep(1) dauert sonst rund 15 ms: für die Socket-Fälle den Systemtakt auf 1 ms stellen.
struct FineSleep {
    FineSleep() { timeBeginPeriod(1); }
    ~FineSleep() { timeEndPeriod(1); }
    FineSleep(const FineSleep&) = delete;
    FineSleep& operator=(const FineSleep&) = delete;
};

// Deterministische Ersatzsimulation: der Stand ist eine Prüfsumme über alles, was in welcher Reihenfolge geschah.
struct FakeSim : Simulation {
    uint32_t state = 1;
    int into = 0;
    std::vector<uint32_t> turns;  // Stand nach jedem Zug
    std::vector<NetCommand> applied;

    void mix(uint32_t v) { state = state * 1664525u + v + 1013904223u; }
    bool valid(const NetCommand& c) const override { return c.team < kSeats && c.kind > 0 && c.kind < 10; }
    void apply(const NetCommand& c) override {
        applied.push_back(c);
        mix(uint32_t(c.team) * 100u + c.kind);
        mix(uint32_t(c.a));
    }
    void advance(int ms) override {
        mix(uint32_t(ms));
        into += ms;
        if (into >= kTurnMs) {
            into -= kTurnMs;
            turns.push_back(state);
        }
    }
    uint32_t checksum() const override { return state; }
    NetCommand leave_command(int seat) const override {
        NetCommand c;
        c.team = uint8_t(seat);
        c.kind = 9;
        return c;
    }
};

NetCommand command(int kind, int32_t a) {
    NetCommand c;
    c.kind = uint8_t(kind);
    c.a = a;
    return c;
}

// Host und Mitspieler samt Simulationen in einem Prozess.
struct Table {
    MatchHost* host = nullptr;
    std::vector<std::unique_ptr<Match>> match;
    std::vector<std::unique_ptr<FakeSim>> sim;
    bool sockets = false;

    void add(std::unique_ptr<Match> m) {
        match.push_back(std::move(m));
        sim.push_back(std::make_unique<FakeSim>());
    }
    void step(int ms) {
        for (size_t i = 0; i < match.size(); ++i) {
            if (!match[i]) continue;
            match[i]->poll(ms);
            match[i]->run(ms, *sim[i]);
        }
        if (sockets) Sleep(0);
    }
    template <class F>
    bool until(F done, int ms = 20, int rounds = 20000) {
        for (int i = 0; i < rounds; ++i) {
            if (done()) return true;
            step(ms);
            if (sockets && i > 200) Sleep(1);
        }
        return done();
    }
    // Alle bis zum Start: Karte, Ready mit gleichem Anfang.
    bool start() {
        host->set_map("GAME/MULTI/TEST.WWD");
        if (!host->start(1234, 5678)) return false;
        if (!until([&] {
                for (auto& m : match)
                    if (m && m->phase() != Phase::Starting) return false;
                return true;
            }))
            return false;
        for (size_t i = 0; i < match.size(); ++i)
            if (match[i]) match[i]->ready(sim[i]->checksum());
        return until([&] { return host->phase() == Phase::Running; });
    }
    // Gemeinsam gerechnete Züge sind gleich; gibt ihre Zahl zurück, -1 bei Abweichung.
    long long common() const {
        size_t n = SIZE_MAX;
        for (size_t i = 0; i < match.size(); ++i)
            if (match[i]) n = std::min(n, sim[i]->turns.size());
        for (size_t t = 0; t < n; ++t)
            for (size_t i = 1; i < match.size(); ++i)
                if (match[i] && sim[i]->turns[t] != sim[0]->turns[t]) return -1;
        return n == SIZE_MAX ? 0 : (long long)n;
    }
};

// Viele Züge mit Befehlen aller drei Spieler.
void play(Table& t, size_t turns) {
    int n = 0;
    t.until(
        [&] {
            if (++n % 3 == 0)
                for (size_t i = 0; i < t.match.size(); ++i)
                    if (t.match[i]) t.match[i]->command(command(1 + (n + int(i)) % 8, n * 7 + int(i)));
            for (size_t i = 0; i < t.match.size(); ++i)
                if (t.match[i] && t.sim[i]->turns.size() < turns) return false;
            return true;
        },
        50, 60000);
}

int teams_in(const FakeSim& s) {
    int bits = 0;
    for (const NetCommand& c : s.applied) bits |= 1 << c.team;
    return bits;
}

}  // namespace

GRUNTZ_TEST(net_protocol) {
    Message m;
    m.type = MessageType::Turn;
    m.turn = 123456;
    NetCommand c;
    c.team = 3;
    c.kind = 'M';
    c.add = true;
    c.a = -5;
    c.b = 1 << 30;
    m.commands = {c, c};
    Message back;
    check(decode(encode(m), back) && back.turn == 123456 && back.commands.size() == 2 && back.commands[1].a == -5 &&
              back.commands[1].b == 1 << 30 && back.commands[1].team == 3 && back.commands[1].add,
          "Zug hin und zurück");
    Message l;
    l.type = MessageType::Start;
    l.lobby.map = "GAME/MULTI/RUMBLE IN THE ROCKZ.WWD";
    l.lobby.max_gruntz = 15;
    l.lobby.seats[1] = Seat{SeatKind::Human, "Zed"};
    l.lobby.seats[2].kind = SeatKind::Hard;
    l.lobby.map_size = 99;
    l.lobby.map_hash = 0xdeadbeef;
    check(decode(encode(l), back) && back.lobby.map == l.lobby.map && back.lobby.max_gruntz == 15 &&
              back.lobby.seats[1].name == "Zed" && back.lobby.seats[2].kind == SeatKind::Hard &&
              back.lobby.map_hash == 0xdeadbeef,
          "Start hin und zurück");

    // Jede Nachrichtenart: an jeder Stelle abgeschnitten oder mit Überhang ist sie kaputt.
    std::vector<Message> all = {m, l};
    for (const MessageType type :
         {MessageType::Hello, MessageType::Welcome, MessageType::Lobby, MessageType::Ready, MessageType::Input,
          MessageType::Ack, MessageType::Desync, MessageType::Left, MessageType::Bye, MessageType::Ping,
          MessageType::Pong, MessageType::MapCheck, MessageType::Chat}) {
        Message x = type == MessageType::Lobby ? l : m;
        x.type = type;
        x.name = "Ann";
        x.text = "hello there";
        x.seat = 1;
        all.push_back(x);
    }
    int accepted = 0;
    for (const Message& x : all) {
        const Bytes full = encode(x);
        check(decode(full, back), "Art " + std::to_string(int(x.type)) + " lesbar");
        for (size_t n = 0; n < full.size(); ++n) accepted += decode(Bytes(full.begin(), full.begin() + long(n)), back);
        Bytes longer = full;
        longer.push_back(0);
        accepted += decode(longer, back);
    }
    check(accepted == 0, "abgeschnitten oder zu lang wird abgelehnt (" + std::to_string(accepted) + " angenommen)");

    Bytes bad = encode(m);
    bad[6] = 4;  // Team 4 im ersten Befehl
    check(!decode(bad, back), "Teamnummer 4 abgelehnt");
    bad = encode(m);
    bad[5] = 200;  // Anzahl
    check(!decode(bad, back), "zu viele Befehle abgelehnt");
    Message hello;
    hello.type = MessageType::Hello;
    hello.name = "abc";
    bad = encode(hello);
    bad.back() = 7;  // Steuerzeichen im Namen
    check(!decode(bad, back), "Steuerzeichen im Namen abgelehnt");
    bad = encode(hello);
    bad[1] ^= 1;
    check(!decode(bad, back), "falsche Kennung abgelehnt");
    bad = encode(l);
    bad[1 + 1 + l.lobby.map.size()] = 0;  // MaxGruntz 0
    check(!decode(bad, back), "MaxGruntz 0 abgelehnt");
    check(!decode(Bytes(kMaxMessage + 1, 1), back) && !decode(Bytes{0}, back) && !decode(Bytes{99}, back),
          "zu lang und unbekannte Art abgelehnt");
    Message chat;
    chat.type = MessageType::Chat;
    chat.seat = 2;
    chat.text = std::string(kMaxChat, 'x');
    check(decode(encode(chat), back) && back.seat == 2 && back.text == chat.text, "chat line there and back");
    chat.text += 'y';
    check(decode(encode(chat), back) && back.text.size() == kMaxChat, "a chat line that is too long is cut off");
    bad = encode(chat);
    bad[2] = uint8_t(kMaxChat + 1);
    bad.push_back('y');
    check(!decode(bad, back), "a packet with a longer chat line is refused");
    for (const uint8_t code : {uint8_t(0), uint8_t(10), uint8_t(127), uint8_t(200)}) {
        bad = encode(chat);
        bad.back() = code;
        check(!decode(bad, back), "chat with character " + std::to_string(int(code)) + " refused");
    }
    bad = encode(chat);
    bad[1] = kSeats;
    check(!decode(bad, back) && !decode(Bytes{uint8_t(MessageType::Chat), 1, 0}, back),
          "chat with a wrong seat or without text refused");
    check(clean_chat("  hi\n\x7f there \xe4 ") == "hi there" && clean_chat(" \t ").empty(), "chat text is cleaned");
    // Zufallsbytes: nie ein Absturz.
    uint32_t r = 12345;
    for (int i = 0; i < 20000; ++i) {
        Bytes junk(r % 80);
        for (uint8_t& v : junk) {
            r = r * 1664525u + 1013904223u;
            v = uint8_t(r >> 16);
        }
        if (!junk.empty()) junk[0] = uint8_t(1 + r % uint32_t(MessageType::Count));
        decode(junk, back);
        r = r * 1664525u + 1013904223u;
    }
    check(clean_name("  Zed\n\x01  ", "x") == "Zed" && clean_name("", "Player") == "Player" &&
              clean_name("abcdefghijklmnopqrstuvwxyz", "").size() == kMaxName,
          "Namen werden bereinigt");
}

GRUNTZ_TEST(net_lockstep_memory) {
    Table t;
    auto acceptor = std::make_unique<MemoryAcceptor>();
    MemoryAcceptor* door = acceptor.get();
    auto host = std::make_unique<MatchHost>(std::move(acceptor), "Ann");
    t.host = host.get();
    t.add(std::move(host));
    t.add(std::make_unique<MatchClient>(door->connect(), "Bob"));
    t.add(std::make_unique<MatchClient>(door->connect(), "Cid"));
    check(t.until([&] { return t.match[2]->phase() == Phase::Lobby && !t.match[2]->lobby().seats[2].name.empty(); }),
          "zwei Mitspieler in der Lobby");
    check(t.match[1]->seat() == 1 && t.match[2]->seat() == 2 && t.match[1]->lobby().seats[0].name == "Ann" &&
              t.match[1]->lobby().seats[2].name == "Cid",
          "Plätze und Namen kommen an");
    check(t.start(), "Start");
    check(t.match[1]->lobby().map_hash == 5678 && t.match[1]->lobby().seats[3].kind == SeatKind::None,
          "offener Platz wird None, Prüfsumme der Karte kommt mit");
    play(t, 3000);
    check(t.common() >= 3000, "3000 Züge gleich (" + std::to_string(t.common()) + ")");
    check(teams_in(*t.sim[0]) == 7 && teams_in(*t.sim[1]) == 7, "Befehle aller drei Spieler mit ihrem Platz als Team");
    check(t.match[0]->phase() == Phase::Running && t.match[2]->phase() == Phase::Running, "alle laufen noch");

    // Ein Mitspieler geht: sein Abschied steht in einem Zug, die anderen spielen gleich weiter.
    t.match[2]->leave();
    t.match[2].reset();
    play(t, t.sim[0]->turns.size() + 100);
    const auto leaves = std::count_if(t.sim[1]->applied.begin(), t.sim[1]->applied.end(),
                                      [](const NetCommand& c) { return c.kind == 9 && c.team == 2 && c.a == 0; });
    check(leaves >= 1 && t.common() > 3000, "Abschied von Platz 2 in einem Zug, Stände gleich");
    check(t.match[1]->take_left() == std::vector<int>{2} && t.host->take_left() == std::vector<int>{2},
          "beide erfahren, wer ging");

    // Der Host geht: der Mitspieler rechnet noch, was er hat, und ist dann zu.
    t.host->leave();
    check(t.until([&] { return t.match[1]->phase() == Phase::Closed; }) && t.match[1]->reason() == Reason::HostLeft,
          "Mitspieler merkt das Ende des Hosts");
    check(t.common() > 3000, "auch die letzten Züge gleich");
    check(!t.host->connection_broke(), "wer geht, ist keine abgerissene Verbindung");
}

GRUNTZ_TEST(net_lockstep_desync) {
    Table t;
    auto acceptor = std::make_unique<MemoryAcceptor>();
    MemoryAcceptor* door = acceptor.get();
    auto host = std::make_unique<MatchHost>(std::move(acceptor), "Ann");
    t.host = host.get();
    t.add(std::move(host));
    t.add(std::make_unique<MatchClient>(door->connect(), "Bob"));
    t.until([&] { return t.match[1]->phase() == Phase::Lobby; });
    check(t.start(), "Start");
    play(t, 50);
    t.sim[1]->mix(1);  // ein Stand läuft weg
    const size_t at = t.sim[1]->turns.size();
    check(t.until([&] { return t.match[0]->phase() == Phase::Closed && t.match[1]->phase() == Phase::Closed; }),
          "beide beenden die Partie");
    check(t.match[0]->reason() == Reason::Desync && t.match[1]->reason() == Reason::Desync, "Grund: Out of sync");
    check(t.match[0]->desync_turn() >= at && t.match[0]->desync_turn() <= at + 1 &&
              t.match[1]->desync_turn() == t.match[0]->desync_turn(),
          "erkannt im Zug der Abweichung (" + std::to_string(t.match[0]->desync_turn()) + ")");
    check(t.host->connection_broke(), "Out of sync zählt als gescheiterte Partie");

    // Schon ein anderer Anfang (andere Fassung) trennt den Mitspieler vor dem ersten Zug.
    Table u;
    auto a2 = std::make_unique<MemoryAcceptor>();
    MemoryAcceptor* d2 = a2.get();
    auto h2 = std::make_unique<MatchHost>(std::move(a2), "Ann");
    u.host = h2.get();
    u.add(std::move(h2));
    u.add(std::make_unique<MatchClient>(d2->connect(), "Bob"));
    u.until([&] { return u.match[1]->phase() == Phase::Lobby; });
    u.sim[1]->mix(7);
    u.start();
    check(u.until([&] { return u.match[1]->phase() == Phase::Closed; }) && u.match[1]->reason() == Reason::Version,
          "abweichender Anfang: getrennt mit Grund Version");
}

GRUNTZ_TEST(net_lobby_and_hostile_peers) {
    Table t;
    auto acceptor = std::make_unique<MemoryAcceptor>();
    MemoryAcceptor* door = acceptor.get();
    auto owned = std::make_unique<MatchHost>(std::move(acceptor), "Ann");
    MatchHost* host = owned.get();
    t.host = host;
    t.add(std::move(owned));
    check(!host->can_start(), "ohne Karte und Gegner kein Start");
    host->set_map("GAME/MULTI/TEST.WWD");
    host->set_seat(1, SeatKind::Hard);
    host->set_seat(2, SeatKind::None);
    host->set_seat(0, SeatKind::None);
    host->set_max_gruntz(99);
    check(host->can_start() && host->lobby().seats[0].kind == SeatKind::Human && host->lobby().max_gruntz == 15,
          "Computer-Gegner genügt, Platz 0 bleibt, MaxGruntz begrenzt");
    t.add(std::make_unique<MatchClient>(door->connect(), "Bob"));
    check(t.until([&] { return t.match[1]->phase() == Phase::Lobby; }) && t.match[1]->seat() == 3,
          "Bob bekommt den einzigen offenen Platz");
    host->set_seat(3, SeatKind::Easy);
    check(host->lobby().seats[3].kind == SeatKind::Human, "besetzten Platz ändert set_seat nicht");
    t.add(std::make_unique<MatchClient>(door->connect(), "Cid"));
    check(t.until([&] { return t.match[2]->phase() == Phase::Closed; }) && t.match[2]->reason() == Reason::Full,
          "voll: abgewiesen");
    host->kick(3);
    check(t.until([&] { return t.match[1]->phase() == Phase::Closed; }) && t.match[1]->reason() == Reason::Kicked &&
              host->lobby().seats[3].kind == SeatKind::Open,
          "rauswerfen leert den Platz");

    // Feindliche Gegenüber: Müll, falsche Reihenfolge, falsche Version. Der Host trennt sie und lebt weiter.
    const auto raw_closed = [&](Link& l) {
        Bytes in;
        for (int i = 0; i < 20; ++i) t.step(20);
        while (l.receive(in)) {
        }
        return !l.open();
    };
    const std::unique_ptr<Link> junk = door->connect();
    junk->send(Bytes{250, 1, 2, 3});
    check(raw_closed(*junk), "Müll: getrennt");
    const std::unique_ptr<Link> early = door->connect();
    Message input;
    input.type = MessageType::Input;
    early->send(encode(input));
    check(raw_closed(*early), "Befehle vor der Anmeldung: getrennt");
    const std::unique_ptr<Link> old = door->connect();
    Message hello;
    hello.type = MessageType::Hello;
    hello.version = kProtocolVersion + 1;
    old->send(encode(hello));
    for (int i = 0; i < 20; ++i) t.step(20);
    Bytes in;
    Message reply;
    check(old->receive(in) && decode(in, reply) && reply.type == MessageType::Bye && reply.reason == Reason::Version,
          "falsche Version: Abschied mit Grund");
    const std::unique_ptr<Link> silent = door->connect();
    for (int i = 0; i < kHandshakeMs / 100 + 5; ++i) t.step(100);
    check(raw_closed(*silent), "wer sich nicht meldet, fliegt nach der Frist");

    // Ein angemeldeter Gegner schickt im Spiel Unmögliches: er wird getrennt, die Partie läuft weiter.
    hello.version = kProtocolVersion;
    hello.name = "Eve";
    const std::unique_ptr<Link> eve = door->connect();
    eve->send(encode(hello));
    t.step(20);
    check(host->start(1, 2), "Start mit Eve");
    t.step(20);
    Message ready;
    ready.type = MessageType::Ready;
    ready.sum = t.sim[0]->checksum();
    eve->send(encode(ready));
    host->ready(t.sim[0]->checksum());
    check(t.until([&] { return host->phase() == Phase::Running && t.sim[0]->turns.size() > 2; }), "läuft");
    Message cheat;
    cheat.type = MessageType::Input;
    cheat.commands = {command(200, 1)};  // unbekannte Art
    eve->send(encode(cheat));
    check(raw_closed(*eve), "unmöglicher Befehl: getrennt");
    const size_t turns = t.sim[0]->turns.size();
    for (int i = 0; i < 50; ++i) t.step(20);
    check(host->phase() == Phase::Running && t.sim[0]->turns.size() > turns, "der Host spielt weiter");

    // Ein Host, der Unsinn schickt, beendet die Verbindung beim Mitspieler sauber.
    LinkPair p = memory_pair();
    MatchClient victim(std::move(p.b), "Bob");
    p.a->send(Bytes{6, 0, 0, 0, 0, 255});
    victim.poll(10);
    check(victim.phase() == Phase::Closed && victim.reason() == Reason::Protocol, "Mitspieler trennt bei Unsinn");
}

// Chat runs beside the turns: everybody gets a line once, with the seat the host knows, whatever the packet says.
GRUNTZ_TEST(net_chat) {
    Table t;
    auto acceptor = std::make_unique<MemoryAcceptor>();
    MemoryAcceptor* door = acceptor.get();
    auto owned = std::make_unique<MatchHost>(std::move(acceptor), "Ann");
    t.host = owned.get();
    t.add(std::move(owned));
    t.add(std::make_unique<MatchClient>(door->connect(), "Bob"));
    t.match[1]->chat("too early");
    check(t.match[1]->take_chat().empty(), "no chat before the lobby");
    check(t.until([&] { return t.match[1]->phase() == Phase::Lobby; }), "Bob is in the lobby");
    Message hello;
    hello.type = MessageType::Hello;
    hello.name = "Eve";
    const std::unique_ptr<Link> eve = door->connect();
    eve->send(encode(hello));
    t.step(20);

    const auto heard = [&](size_t who) {
        t.step(20);
        t.step(20);
        std::string all;
        for (const ChatLine& l : t.match[who]->take_chat()) all += std::to_string(l.seat) + l.name + ":" + l.text + "|";
        return all;
    };
    t.match[1]->chat("  hi\n ");
    t.match[1]->chat("   ");
    check(heard(0) == "1Bob:hi|" && heard(1) == "1Bob:hi|", "a line of Bob reaches the host, and himself once");
    t.match[0]->chat("welcome");
    check(heard(1) == "0Ann:welcome|" && heard(0) == "0Ann:welcome|", "a line of the host");
    Message fake;
    fake.type = MessageType::Chat;
    fake.seat = 0;
    fake.text = "I am the host";
    eve->send(encode(fake));
    check(heard(1) == "2Eve:I am the host|" && heard(0) == "2Eve:I am the host|",
          "the seat in the packet does not count");
    for (int i = 0; i < 50; ++i) eve->send(encode(fake));
    t.step(20);
    t.step(20);
    const size_t passed = t.match[1]->take_chat().size();
    check(passed > 0 && passed <= size_t(kChatBurst), "a flood is cut off (" + std::to_string(passed) + ")");
    t.host->kick(2);

    check(t.start(), "match runs");
    t.match[0]->take_chat();
    for (int i = 0; i < 30; ++i) {
        t.match[size_t(i % 2)]->chat("line " + std::to_string(i));
        for (int k = 0; k < 50; ++k) t.step(20);
    }
    check(t.match[0]->take_chat().size() == 30 && t.match[1]->take_chat().size() == 30, "30 lines during the match");
    check(t.common() > 100, "the states stay equal (" + std::to_string(t.common()) + " turns)");
}

// A player says that the map is missing: no start until that is settled. An old answer does not count.
GRUNTZ_TEST(net_map_check) {
    Table t;
    auto acceptor = std::make_unique<MemoryAcceptor>();
    MemoryAcceptor* const door = acceptor.get();
    auto owned = std::make_unique<MatchHost>(std::move(acceptor), "Ann");
    MatchHost* const host = owned.get();
    t.host = host;
    t.add(std::move(owned));
    auto client = std::make_unique<MatchClient>(door->connect(), "Bob");
    MatchClient* const bob = client.get();
    t.add(std::move(client));
    t.until([&] { return bob->phase() == Phase::Lobby; });
    const auto choose = [&](const char* map, uint32_t size, uint32_t hash) {
        host->set_map(map, size, hash);
        for (int i = 0; i < 5; ++i) t.step(20);
    };
    const auto answer = [&](bool has_map) {
        bob->report_map(has_map);
        for (int i = 0; i < 5; ++i) t.step(20);
    };
    choose("CUSTOM/A.wwd", 10, 20);
    check(bob->lobby().map_size == 10 && bob->lobby().map_hash == 20, "size and hash are known in the lobby");
    check(!host->map_missing(1) && host->can_start(), "no answer yet does not hold up the start");
    answer(false);
    check(host->map_missing(1) && !host->can_start() && !host->start(10, 20), "missing: no start");
    choose("CUSTOM/B.wwd", 11, 21);
    check(!host->map_missing(1) && host->can_start(), "another map: the old answer does not count");
    choose("CUSTOM/A.wwd", 10, 20);
    check(host->map_missing(1), "back to the first map: it does");
    answer(true);
    check(!host->map_missing(1) && host->can_start(), "the file is there now");
    answer(false);
    host->kick(1);
    check(!host->map_missing(1), "nobody on the seat, nothing missing");
}

GRUNTZ_TEST(net_flow_control) {
    Table t;
    auto acceptor = std::make_unique<MemoryAcceptor>();
    MemoryAcceptor* door = acceptor.get();
    auto owned = std::make_unique<MatchHost>(std::move(acceptor), "Ann");
    t.host = owned.get();
    t.add(std::move(owned));
    t.add(std::make_unique<MatchClient>(door->connect(), "Bob"));
    t.until([&] { return t.match[1]->phase() == Phase::Lobby; });
    check(t.start(), "Start");
    play(t, 20);
    // Der Mitspieler rechnet nicht mehr (Fenster hängt): der Host läuft höchstens kMaxLag Züge voraus.
    const size_t before = t.sim[1]->turns.size();
    for (int i = 0; i < 300; ++i) {
        t.match[0]->poll(20);
        t.match[0]->run(20, *t.sim[0]);
    }
    check(t.sim[0]->turns.size() <= before + kMaxLag + 3,
          "Host wartet (" + std::to_string(t.sim[0]->turns.size() - before) + " Züge voraus)");
    check(t.host->waiting_for() == "Bob" && t.host->stalled_ms() > 1000, "und weiß, auf wen");
    // Er kommt zurück und holt auf.
    play(t, before + 200);
    check(t.common() > (long long)before + 150, "danach gleich weiter");
    // Bleibt er weg, wird er nach der Frist getrennt.
    for (int i = 0; i < kStallMs / 100 + 60; ++i) {
        t.match[0]->poll(100);
        t.match[0]->run(100, *t.sim[0]);
    }
    check(t.host->take_left() == std::vector<int>{1} && t.host->phase() == Phase::Running, "getrennt, Host spielt");
    check(t.host->connection_broke(), "die Verbindung ist abgerissen");
}

// Ein Mitspieler lädt lange: wer schon bereit ist, wartet mit und gibt nicht vorher auf.
GRUNTZ_TEST(net_slow_loader) {
    Table t;
    auto acceptor = std::make_unique<MemoryAcceptor>();
    MemoryAcceptor* door = acceptor.get();
    auto owned = std::make_unique<MatchHost>(std::move(acceptor), "Ann");
    MatchHost* host = owned.get();
    t.host = host;
    t.add(std::move(owned));
    t.add(std::make_unique<MatchClient>(door->connect(), "Bob"));
    t.add(std::make_unique<MatchClient>(door->connect(), "Cid"));
    t.until([&] { return t.match[2]->phase() == Phase::Lobby; });
    host->set_map("GAME/MULTI/TEST.WWD");
    check(host->start(1, 2), "Start");
    t.step(20);
    host->ready(t.sim[0]->checksum());
    t.match[1]->ready(t.sim[1]->checksum());
    for (int i = 0; i < 450; ++i) t.step(100);  // 45 s: Cid lädt noch
    check(t.match[1]->phase() == Phase::Running && host->phase() == Phase::Starting && host->waiting_for() == "Cid",
          "Bob wartet nach 45 s noch, der Host weiß auf wen");
    t.match[2]->ready(t.sim[2]->checksum());
    play(t, 20);
    check(t.common() >= 20, "danach läuft die Partie zu dritt");
}

GRUNTZ_TEST(net_tcp_loopback) {
    const FineSleep fine;
    std::string error;
    std::unique_ptr<TcpListener> listener = TcpListener::open(0, true, error);
    check(listener != nullptr, "lauscht auf 127.0.0.1 " + error);
    if (!listener) return;
    const uint16_t port = listener->port();
    Table t;
    t.sockets = true;
    auto owned = std::make_unique<MatchHost>(std::move(listener), "Ann");
    t.host = owned.get();
    t.add(std::move(owned));
    for (const char* name : {"Bob", "Cid"}) {
        ConnectError failure;
        std::unique_ptr<Link> link = tcp_connect("127.0.0.1", port, failure);
        check(link != nullptr, "Verbindung " + failure.text);
        if (!link) return;
        t.add(std::make_unique<MatchClient>(std::move(link), name));
    }
    check(t.until([&] { return t.match[1]->phase() == Phase::Lobby && t.match[2]->phase() == Phase::Lobby; }),
          "zwei Mitspieler über TCP in der Lobby");
    check(t.start(), "Start über TCP");
    play(t, 1000);
    check(t.common() >= 1000, "1000 Züge über TCP gleich (" + std::to_string(t.common()) + ")");

    // Rohe Verbindung mit kaputtem Rahmen (Länge 65535) und eine mit Müll: sauber getrennt.
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    for (const std::string& junk :
         {std::string("\xff\xff\x01\x02", 4), std::string("\x00\x00", 2), std::string("\x03\x00\xfa\xfa\xfa", 5)}) {
        const SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in a = {};
        a.sin_family = AF_INET;
        a.sin_port = htons(port);
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        const bool sent = s != SOCKET(-1) && connect(s, reinterpret_cast<const sockaddr*>(&a), sizeof(a)) == 0 &&
                          send(s, junk.data(), int(junk.size()), 0) == int(junk.size());
        u_long on = 1;
        ioctlsocket(s, FIONBIO, &on);
        bool closed = false;
        for (int i = 0; i < 2000 && !closed; ++i) {
            t.step(20);
            Sleep(1);
            char buf[64];
            const auto n = recv(s, buf, sizeof(buf), 0);  // int on Windows, ssize_t elsewhere
            closed = n == 0 || (n < 0 && WSAGetLastError() != WSAEWOULDBLOCK);
        }
        closesocket(s);
        check(sent && closed, "kaputte Daten über TCP: getrennt");
    }
    WSACleanup();
    check(t.host->phase() == Phase::Running, "die Partie läuft weiter");
    play(t, t.sim[0]->turns.size() + 100);
    check(t.common() >= 1000, "und bleibt gleich");

    // Verbindungsabriss: ein Mitspieler verschwindet ohne Abschied (Objekt weg), der Host macht weiter.
    t.match[2].reset();
    check(t.until([&] { return !t.host->take_left().empty(); }), "Abriss bemerkt");
    t.host->leave();
    check(t.until([&] { return t.match[1]->phase() == Phase::Closed; }), "Ende kommt beim Mitspieler an");

    // Niemand lauscht: die Verbindung scheitert, ohne zu hängen.
    ConnectError refused;
    std::unique_ptr<Link> nobody = tcp_connect("127.0.0.1", port, refused);
    check(!refused.local_network_blocked, "a closed port is not the local network permission");
    if (nobody) {
        MatchClient lonely(std::move(nobody), "Bob");
        for (int i = 0; i < 3000 && lonely.phase() != Phase::Closed; ++i) {
            lonely.poll(10);
            Sleep(1);
        }
        check(lonely.phase() == Phase::Closed &&
                  (lonely.reason() == Reason::ConnectFailed || lonely.reason() == Reason::Timeout),
              "kein Host: Verbindung scheitert");
    }
}
