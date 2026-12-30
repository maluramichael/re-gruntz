#pragma once
// Lobby und Lockstep eines Netzspiels (docs/module-netz.md). Stern um den Host: Mitspieler schicken ihre Befehle an den
// Host, der Host ordnet sie zu Zügen von kTurnMs und verteilt jeden Zug an alle. Niemand rechnet einen Zug, den er
// nicht hat; alle führen dieselben Befehle vor demselben Zug aus. Nach jedem Zug meldet ein Mitspieler seine Prüfsumme,
// der Host vergleicht sie mit der eigenen.
// Das Spiel steckt hinter Simulation, die Leitung hinter Link: dieses Modul kennt weder Spiel noch Fenster. Nichts
// blockiert, nichts wirft nach außen.
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "net/link.h"
#include "net/protocol.h"

namespace gruntz::net {

constexpr int kTurnMs = 100;             // Länge eines Zugs
constexpr int kStepMs = 10;              // kleinster Rechenschritt
constexpr uint32_t kMaxLag = 20;         // so viele Züge darf der Host einem Mitspieler vorauslaufen (2 s)
constexpr size_t kCommandsPerTurn = 32;  // je Spieler; der Rest kommt in den nächsten Zug
constexpr size_t kMaxQueuedCommands = 256;
constexpr size_t kMaxStrangers = 8;  // Verbindungen ohne Anmeldung zugleich
constexpr int kHandshakeMs = 5000, kConnectMs = 10000, kLoadMs = 60000, kStallMs = 20000, kSilentMs = 30000;
constexpr int kPingMs = 500;  // how often the round trip is measured
// The host passes on one chat line of a player per kChatLineMs, and kChatBurst at once. More is dropped.
constexpr int kChatLineMs = 500, kChatBurst = 10;

// Round trip to the player of a seat, as the game sees it: both sides answer when they next poll, once per frame.
struct Latency {
    int seat = 0;
    int ms = 0;
};

// A chat line of any player, the own one too. The name is the one at that time: the seat may be empty later.
struct ChatLine {
    int seat = 0;
    std::string name;
    std::string text;
};

// Das laufende Spiel aus Sicht des Netzes.
class Simulation {
public:
    Simulation() = default;
    virtual ~Simulation() = default;
    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    // Ist der Befehl in diesem Spiel überhaupt möglich? Muss auf allen Rechnern dasselbe sagen.
    virtual bool valid(const NetCommand& c) const = 0;
    virtual void apply(const NetCommand& c) = 0;
    virtual void advance(int ms) = 0;  // ms ist ein Vielfaches von kStepMs
    virtual uint32_t checksum() const = 0;
    // Befehl, mit dem der Spieler eines Platzes ausscheidet, der gegangen ist.
    virtual NetCommand leave_command(int seat) const = 0;
};

enum class Phase { Connecting, Lobby, Starting, Running, Closed };

class Match {
public:
    Match() = default;
    virtual ~Match() = default;
    Match(const Match&) = delete;
    Match& operator=(const Match&) = delete;

    // Leitung abfragen und Fristen prüfen; ms = seit dem letzten Aufruf.
    void poll(int ms);
    // Weiterrechnen um bis zu ms, soweit Züge da sind. Liegen Züge auf Halde, etwas schneller.
    void run(int ms, Simulation& sim);
    // Eigener Befehl. Das Team setzt der Host nach dem Platz.
    virtual void command(const NetCommand& c) = 0;
    // Das Level ist geladen; initial ist die Prüfsumme des Anfangs.
    virtual void ready(uint32_t initial) = 0;
    virtual void leave() = 0;
    // Name dessen, auf den gewartet wird (Anzeige).
    virtual std::string waiting_for() const = 0;
    // Mit Grund abbrechen (z. B. die eigene Karte passt nicht).
    void reject(Reason r) {
        if (phase_ != Phase::Closed) fail(r);
    }

    Phase phase() const { return phase_; }
    Reason reason() const { return reason_; }
    int seat() const { return seat_; }
    const LobbyInfo& lobby() const { return lobby_; }
    uint32_t turns_done() const { return next_turn_; }
    uint32_t desync_turn() const { return desync_turn_; }
    int stalled_ms() const { return stalled_ms_; }  // seit wann kein Zug da ist
    // Plätze, die seit dem letzten Aufruf gegangen sind.
    std::vector<int> take_left() {
        std::vector<int> out;
        out.swap(left_);
        return out;
    }

    // Round trips measured since the last call: the host has every player, a player only the host.
    std::vector<Latency> take_latencies() {
        std::vector<Latency> out;
        out.swap(latencies_);
        return out;
    }
    // Sends a line to everybody and puts it into the own list. Not part of the turns, so it works while the game waits.
    void chat(const std::string& text);
    bool can_chat() const { return phase_ == Phase::Lobby || phase_ == Phase::Starting || phase_ == Phase::Running; }
    // Lines since the last call.
    std::vector<ChatLine> take_chat() {
        std::vector<ChatLine> out;
        out.swap(chat_);
        return out;
    }
    // Messages to and from all others since the start.
    uint64_t messages_sent() const { return messages_sent_; }
    uint64_t messages_received() const { return messages_received_; }

protected:
    virtual void do_poll(int ms) = 0;
    virtual void tell(const Message& m) = 0;  // to everyone the own side is connected to
    void note_chat(int seat, const std::string& text);
    // Every message goes through these two, for the counters.
    void post(Link& link, const Bytes& message);
    bool take(Link& link, Bytes& message);
    // Answers a Ping and notes the round trip of a Pong from seat. false: m is neither.
    bool handle_latency(Link& link, int seat, const Message& m);
    // Nächsten Zug in turns_ legen (Host: erzeugen). false: noch keiner da.
    virtual bool fetch_turn(Simulation& sim) = 0;
    virtual void turn_done(uint32_t turn, uint32_t sum) = 0;
    virtual void fail(Reason r) = 0;

    Phase phase_ = Phase::Connecting;
    Reason reason_ = Reason::None;
    int seat_ = 0;
    LobbyInfo lobby_;
    std::deque<std::vector<NetCommand>> turns_;  // noch nicht fertig gerechnete Züge
    uint32_t next_turn_ = 0;                     // so viele Züge sind gerechnet
    uint32_t desync_turn_ = 0;
    std::vector<int> left_;

private:
    int into_turn_ = 0;  // schon gerechnete ms des laufenden Zugs
    int budget_ = 0;
    int stalled_ms_ = 0;
    uint32_t clock_ms_ = 0;  // sum of the polled time, the stamp of a Ping
    int since_ping_ms_ = 0;
    std::vector<Latency> latencies_;
    std::vector<ChatLine> chat_;
    uint64_t messages_sent_ = 0;
    uint64_t messages_received_ = 0;
};

class MatchHost : public Match {
public:
    MatchHost(std::unique_ptr<Acceptor> acceptor, const std::string& name);
    ~MatchHost() override;

    // Lobby. Plätze 1 bis 3; einen Platz mit Mitspieler ändert nur kick.
    void set_map(const std::string& map, uint32_t size = 0, uint32_t hash = 0);
    void set_max_gruntz(int n);
    void set_seat(int seat, SeatKind kind);
    void kick(int seat);
    // The player of this seat has said that the chosen map is missing or different there.
    bool map_missing(int seat) const;
    // Karte gewählt und mindestens ein Gegner, and nobody is known to miss the map. Who has not answered yet does not
    // hold up the start: the answer only helps the lobby, every player checks the map again at the start.
    bool can_start() const;
    // In the started game a connection broke or the match failed; a player who just leaves does not count.
    bool connection_broke() const { return broke_; }
    // Offene Plätze werden None, alle bekommen Karte und Plätze. Danach ready().
    bool start(uint32_t map_size, uint32_t map_hash);

    void command(const NetCommand& c) override;
    void ready(uint32_t initial) override;
    void leave() override;
    std::string waiting_for() const override;

protected:
    void do_poll(int ms) override;
    void tell(const Message& m) override;
    bool fetch_turn(Simulation& sim) override;
    void turn_done(uint32_t turn, uint32_t sum) override;
    void fail(Reason r) override;

private:
    struct Client {
        std::unique_ptr<Link> link;
        int seat = -1;  // -1: noch nicht angemeldet
        int age_ms = 0;
        bool ready = false;
        bool gone = false;
        bool has_map = true;  // the last MapCheck, about the file with this size and hash
        uint32_t map_size = 0, map_hash = 0;
        uint32_t initial = 0;
        uint32_t acked = 0;  // so viele Züge hat er gerechnet
        std::deque<NetCommand> input;
        int chat_ms = kChatBurst * kChatLineMs;          // saved up time, a line costs kChatLineMs
        std::deque<std::pair<uint32_t, uint32_t>> sums;  // gemeldet, noch nicht verglichen (Zug, Prüfsumme)
    };
    void handle(Client& c, const Message& m);
    void drop(Client& c, Reason r);
    void relay_chat(Client& from, const Message& m);
    void broadcast(const Message& m, const Client* except = nullptr);
    void broadcast_lobby();
    void check_ready();
    void compare_sums();
    void shut(Reason bye, Reason own);

    std::unique_ptr<Acceptor> acceptor_;
    std::vector<std::unique_ptr<Client>> clients_;
    std::deque<NetCommand> own_;
    std::vector<int> departed_;  // ihr Abschied kommt in den nächsten Zug
    std::deque<uint32_t> sums_;  // eigene Prüfsummen ab sums_base_
    uint32_t sums_base_ = 0;
    uint32_t sent_ = 0;  // erzeugte Züge
    bool host_ready_ = false;
    bool broke_ = false;
    uint32_t initial_ = 0;
};

class MatchClient : public Match {
public:
    MatchClient(std::unique_ptr<Link> link, const std::string& name);
    ~MatchClient() override;

    // In the lobby: tells the host whether the own file is the one lobby() describes.
    void report_map(bool has_map);

    void command(const NetCommand& c) override;
    void ready(uint32_t initial) override;
    void leave() override;
    std::string waiting_for() const override;

protected:
    void do_poll(int ms) override;
    void tell(const Message& m) override;
    bool fetch_turn(Simulation& sim) override;
    void turn_done(uint32_t turn, uint32_t sum) override;
    void fail(Reason r) override;

private:
    void handle(const Message& m);
    void host_gone(Reason r);
    void send(const Message& m);

    std::unique_ptr<Link> link_;
    int silent_ms_ = 0;
    bool gone_ = false;  // der Host ist weg; vorhandene Züge werden noch gerechnet
};

}  // namespace gruntz::net
