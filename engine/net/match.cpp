#include "net/match.h"

#include <algorithm>
#include <exception>

namespace gruntz::net {

namespace {

Message of(MessageType type) {
    Message m;
    m.type = type;
    return m;
}

Message bye(Reason r) {
    Message m = of(MessageType::Bye);
    m.reason = r;
    return m;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------
// Gemeinsam

void Match::poll(int ms) {
    if (phase_ == Phase::Closed) return;
    try {
        const int passed = std::max(0, ms);
        clock_ms_ += uint32_t(passed);
        since_ping_ms_ += passed;
        do_poll(passed);
        if (since_ping_ms_ >= kPingMs && phase_ != Phase::Closed) {
            since_ping_ms_ = 0;
            Message m = of(MessageType::Ping);
            m.stamp = clock_ms_;
            tell(m);
        }
    } catch (const std::exception&) {
        fail(Reason::Protocol);
    }
}

void Match::post(Link& link, const Bytes& message) {
    ++messages_sent_;
    link.send(message);
}

bool Match::take(Link& link, Bytes& message) {
    if (!link.receive(message)) return false;
    ++messages_received_;
    return true;
}

bool Match::handle_latency(Link& link, int seat, const Message& m) {
    if (m.type == MessageType::Ping) {
        Message pong = of(MessageType::Pong);
        pong.stamp = m.stamp;
        post(link, encode(pong));
        return true;
    }
    if (m.type != MessageType::Pong) return false;
    // A stamp from the future is made up.
    if (m.stamp <= clock_ms_) latencies_.push_back({seat, int(clock_ms_ - m.stamp)});
    return true;
}

void Match::chat(const std::string& text) {
    Message m = of(MessageType::Chat);
    m.seat = uint8_t(seat_);
    m.text = clean_chat(text);
    if (m.text.empty() || !can_chat()) return;
    note_chat(seat_, m.text);
    tell(m);
}

void Match::note_chat(int seat, const std::string& text) {
    chat_.push_back({seat, lobby_.seats[seat].name, text});
}

void Match::run(int ms, Simulation& sim) {
    if (phase_ != Phase::Running || ms <= 0) return;
    try {
        budget_ += ms;
        // Züge auf Halde (Schwankung der Leitung, Ruckler): schneller rechnen, bis sie abgebaut sind.
        if (turns_.size() > 2) budget_ += ms;
        if (turns_.size() > 8) budget_ += kTurnMs;
        budget_ = std::min(budget_, 5 * kTurnMs);
        bool stalled = false;
        while (budget_ >= kStepMs && phase_ == Phase::Running) {
            if (into_turn_ == 0) {
                if (turns_.empty() && !fetch_turn(sim)) {
                    stalled = true;
                    break;
                }
                for (const NetCommand& c : turns_.front()) {
                    // Der Host lässt nur Mögliches in einen Zug. Kommt doch Unsinn, taugt die Gegenseite nicht.
                    if (!sim.valid(c)) {
                        fail(Reason::Protocol);
                        return;
                    }
                    sim.apply(c);
                }
            }
            sim.advance(kStepMs);
            into_turn_ += kStepMs;
            budget_ -= kStepMs;
            stalled_ms_ = 0;
            if (into_turn_ >= kTurnMs) {
                into_turn_ = 0;
                turns_.pop_front();
                turn_done(next_turn_++, sim.checksum());
            }
        }
        if (stalled) {
            stalled_ms_ += ms;
            budget_ = std::min(budget_, int(kStepMs));  // Wartezeit nicht nachholen
        }
    } catch (const std::exception&) {
        fail(Reason::Protocol);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Host

MatchHost::MatchHost(std::unique_ptr<Acceptor> acceptor, const std::string& name) : acceptor_(std::move(acceptor)) {
    phase_ = Phase::Lobby;
    lobby_.seats[0].kind = SeatKind::Human;
    lobby_.seats[0].name = clean_name(name, "Player 1");
}

MatchHost::~MatchHost() {
    MatchHost::leave();
}

void MatchHost::set_map(const std::string& map, uint32_t size, uint32_t hash) {
    if (phase_ != Phase::Lobby) return;
    lobby_.map = map.substr(0, kMaxMapPath);
    lobby_.map_size = size;
    lobby_.map_hash = hash;
    broadcast_lobby();
}

void MatchHost::set_max_gruntz(int n) {
    if (phase_ != Phase::Lobby) return;
    lobby_.max_gruntz = uint8_t(std::max(1, std::min(15, n)));
    broadcast_lobby();
}

void MatchHost::set_seat(int seat, SeatKind kind) {
    if (phase_ != Phase::Lobby || seat < 1 || seat >= kSeats || kind == SeatKind::Human) return;
    if (lobby_.seats[seat].kind == SeatKind::Human) return;
    lobby_.seats[seat].kind = kind;
    broadcast_lobby();
}

void MatchHost::kick(int seat) {
    for (auto& c : clients_)
        if (c->seat == seat && !c->gone) drop(*c, Reason::Kicked);
}

bool MatchHost::map_missing(int seat) const {
    // An answer about the map chosen before does not count any more.
    return std::any_of(clients_.begin(), clients_.end(), [&](const std::unique_ptr<Client>& c) {
        return c->seat == seat && !c->gone && !c->has_map && c->map_size == lobby_.map_size &&
               c->map_hash == lobby_.map_hash;
    });
}

bool MatchHost::can_start() const {
    if (phase_ != Phase::Lobby || lobby_.map.empty()) return false;
    bool opponent = false;
    for (int i = 1; i < kSeats; ++i) {
        if (map_missing(i)) return false;
        opponent |= lobby_.seats[i].kind != SeatKind::None && lobby_.seats[i].kind != SeatKind::Open;
    }
    return opponent;
}

bool MatchHost::start(uint32_t map_size, uint32_t map_hash) {
    if (!can_start()) return false;
    for (Seat& s : lobby_.seats)
        if (s.kind == SeatKind::Open) s.kind = SeatKind::None;
    lobby_.map_size = map_size;
    lobby_.map_hash = map_hash;
    phase_ = Phase::Starting;
    Message m = of(MessageType::Start);
    m.lobby = lobby_;
    for (auto& c : clients_) {
        if (c->gone) continue;
        if (c->seat < 0) {
            drop(*c, Reason::InGame);
            continue;
        }
        c->age_ms = 0;
        post(*c->link, encode(m));
    }
    return true;
}

void MatchHost::command(const NetCommand& c) {
    if (phase_ != Phase::Running && phase_ != Phase::Starting) return;
    if (own_.size() >= kMaxQueuedCommands) return;
    own_.push_back(c);
    own_.back().team = 0;
}

void MatchHost::ready(uint32_t initial) {
    if (phase_ != Phase::Starting) return;
    host_ready_ = true;
    initial_ = initial;
    check_ready();
}

void MatchHost::leave() {
    if (phase_ != Phase::Closed) shut(Reason::HostLeft, Reason::Left);
}

std::string MatchHost::waiting_for() const {
    for (const auto& c : clients_) {
        if (c->gone || c->seat < 0) continue;
        if ((phase_ == Phase::Starting && !c->ready) || sent_ - c->acked > kMaxLag) return lobby_.seats[c->seat].name;
    }
    return {};
}

void MatchHost::do_poll(int ms) {
    if (acceptor_)
        for (int i = 0; i < 16; ++i) {
            std::unique_ptr<Link> link = acceptor_->accept();
            if (!link) break;
            size_t strangers = 0;
            for (const auto& c : clients_) strangers += !c->gone && c->seat < 0;
            if (strangers >= kMaxStrangers) {
                link->close();
                continue;
            }
            auto c = std::make_unique<Client>();
            c->link = std::move(link);
            clients_.push_back(std::move(c));
        }
    // Über den Index: drop und handle ändern die Liste nicht, nur ihre Einträge.
    for (auto& entry : clients_) {
        Client& c = *entry;
        c.age_ms += ms;
        c.chat_ms = std::min(c.chat_ms + ms, kChatBurst * kChatLineMs);
        Bytes bytes;
        for (int i = 0; i < 256 && !c.gone && phase_ != Phase::Closed && take(*c.link, bytes); ++i) {
            Message m;
            if (!decode(bytes, m))
                drop(c, Reason::Protocol);
            else
                handle(c, m);
        }
        if (c.gone) continue;
        if (!c.link->open())
            drop(c, Reason::Lost);
        else if (c.seat < 0 && c.age_ms > kHandshakeMs)
            drop(c, Reason::Timeout);
        else if (phase_ == Phase::Starting && !c.ready && c.age_ms > kLoadMs)
            drop(c, Reason::Timeout);
        else if (phase_ == Phase::Running && sent_ - c.acked > kMaxLag && c.age_ms > kStallMs)
            drop(c, Reason::Timeout);
    }
    clients_.erase(std::remove_if(clients_.begin(), clients_.end(), [](const auto& c) { return c->gone; }),
                   clients_.end());
    if (phase_ == Phase::Starting) check_ready();
    if (phase_ == Phase::Running) compare_sums();
}

void MatchHost::handle(Client& c, const Message& m) {
    if (m.type == MessageType::Bye) {
        drop(c, m.reason == Reason::Map ? Reason::Map : Reason::Left);
        return;
    }
    if (c.seat < 0) {
        if (m.type != MessageType::Hello) return drop(c, Reason::Protocol);
        if (m.version != kProtocolVersion) return drop(c, Reason::Version);
        if (phase_ != Phase::Lobby) return drop(c, Reason::InGame);
        for (int i = 1; i < kSeats && c.seat < 0; ++i)
            if (lobby_.seats[i].kind == SeatKind::Open) c.seat = i;
        if (c.seat < 0) return drop(c, Reason::Full);
        lobby_.seats[c.seat].kind = SeatKind::Human;
        lobby_.seats[c.seat].name = clean_name(m.name, "Player " + std::to_string(c.seat + 1));
        Message w = of(MessageType::Welcome);
        w.seat = uint8_t(c.seat);
        post(*c.link, encode(w));
        broadcast_lobby();
        return;
    }
    if (handle_latency(*c.link, c.seat, m)) return;
    if (m.type == MessageType::Chat) return relay_chat(c, m);
    switch (m.type) {
        case MessageType::MapCheck:
            // May cross the Start on the way, but never comes after the own Ready.
            if ((phase_ != Phase::Lobby && phase_ != Phase::Starting) || c.ready) return drop(c, Reason::Protocol);
            c.has_map = m.has_map;
            c.map_size = m.lobby.map_size;
            c.map_hash = m.lobby.map_hash;
            break;
        case MessageType::Ready:
            if (phase_ != Phase::Starting || c.ready) return drop(c, Reason::Protocol);
            c.ready = true;
            c.initial = m.sum;
            c.age_ms = 0;
            break;
        case MessageType::Input:
            if (phase_ != Phase::Starting && phase_ != Phase::Running) return drop(c, Reason::Protocol);
            for (NetCommand cmd : m.commands) {
                cmd.team = uint8_t(c.seat);  // wer schickt, bestimmt das Team, nicht der Inhalt
                c.input.push_back(cmd);
            }
            if (c.input.size() > kMaxQueuedCommands) drop(c, Reason::Protocol);
            break;
        case MessageType::Ack:
            if (phase_ != Phase::Running || m.turn != c.acked || m.turn >= sent_) return drop(c, Reason::Protocol);
            ++c.acked;
            c.age_ms = 0;
            c.sums.emplace_back(m.turn, m.sum);
            break;
        default:
            drop(c, Reason::Protocol);
            break;
    }
}

void MatchHost::relay_chat(Client& from, const Message& m) {
    const std::string text = clean_chat(m.text);
    if (text.empty() || from.chat_ms < kChatLineMs) return;
    from.chat_ms -= kChatLineMs;
    note_chat(from.seat, text);
    Message out = of(MessageType::Chat);
    out.seat = uint8_t(from.seat);  // who sends decides, not what the packet says
    out.text = text;
    broadcast(out, &from);
}

void MatchHost::drop(Client& c, Reason r) {
    if (c.gone) return;
    c.gone = true;
    post(*c.link, encode(bye(r)));
    c.link->close();
    if (c.seat < 0) return;
    left_.push_back(c.seat);
    if (phase_ != Phase::Lobby && r != Reason::Left && r != Reason::Kicked) broke_ = true;
    if (phase_ == Phase::Lobby) {
        lobby_.seats[c.seat] = Seat();
        broadcast_lobby();
    } else if (phase_ != Phase::Closed) {
        departed_.push_back(c.seat);
        Message m = of(MessageType::Left);
        m.seat = uint8_t(c.seat);
        broadcast(m);
    }
}

void MatchHost::broadcast(const Message& m, const Client* except) {
    const Bytes bytes = encode(m);
    for (auto& c : clients_)
        if (!c->gone && c->seat >= 0 && c.get() != except) post(*c->link, bytes);
}

void MatchHost::tell(const Message& m) {
    broadcast(m);
}

void MatchHost::broadcast_lobby() {
    Message m = of(MessageType::Lobby);
    m.lobby = lobby_;
    broadcast(m);
}

void MatchHost::check_ready() {
    if (phase_ != Phase::Starting || !host_ready_) return;
    for (const auto& c : clients_)
        if (!c->gone && c->seat >= 0 && !c->ready) return;
    // Schon der Anfang muss gleich sein, sonst rechnet dort eine andere Fassung oder Karte.
    for (auto& c : clients_)
        if (!c->gone && c->seat >= 0 && c->initial != initial_) drop(*c, Reason::Version);
    phase_ = Phase::Running;
}

bool MatchHost::fetch_turn(Simulation& sim) {
    if (phase_ != Phase::Running) return false;
    for (const auto& c : clients_)
        if (!c->gone && c->seat >= 0 && sent_ - c->acked > kMaxLag) return false;
    std::vector<NetCommand> turn;
    turn.reserve(departed_.size() + size_t(kSeats) * kCommandsPerTurn);
    for (const int seat : departed_) turn.push_back(sim.leave_command(seat));
    departed_.clear();
    for (size_t i = 0; i < kCommandsPerTurn && !own_.empty(); ++i) {
        if (sim.valid(own_.front())) turn.push_back(own_.front());
        own_.pop_front();
    }
    for (auto& c : clients_)
        for (size_t i = 0; i < kCommandsPerTurn && !c->gone && !c->input.empty(); ++i) {
            if (!sim.valid(c->input.front())) {
                drop(*c, Reason::Protocol);
                break;
            }
            turn.push_back(c->input.front());
            c->input.pop_front();
        }
    Message m = of(MessageType::Turn);
    m.turn = sent_++;
    m.commands = turn;
    broadcast(m);
    turns_.push_back(std::move(turn));
    return true;
}

void MatchHost::turn_done(uint32_t, uint32_t sum) {
    sums_.push_back(sum);
    compare_sums();
}

void MatchHost::compare_sums() {
    uint32_t keep = sums_base_ + uint32_t(sums_.size());  // ab hier braucht noch jemand die eigenen Summen
    for (auto& c : clients_) {
        if (c->gone || c->seat < 0) continue;
        while (!c->sums.empty() && c->sums.front().first < sums_base_ + sums_.size()) {
            const uint32_t turn = c->sums.front().first;
            if (turn < sums_base_ || c->sums.front().second != sums_[turn - sums_base_]) {
                desync_turn_ = turn;
                Message m = of(MessageType::Desync);
                m.turn = turn;
                broadcast(m);
                shut(Reason::Desync, Reason::Desync);
                return;
            }
            c->sums.pop_front();
        }
        keep = std::min(keep, c->sums.empty() ? c->acked : c->sums.front().first);
    }
    while (sums_base_ < keep && !sums_.empty()) {
        sums_.pop_front();
        ++sums_base_;
    }
}

void MatchHost::fail(Reason r) {
    shut(r, r);
}

void MatchHost::shut(Reason bye_reason, Reason own) {
    if (phase_ == Phase::Closed) return;
    if (phase_ != Phase::Lobby && own != Reason::Left) broke_ = true;
    phase_ = Phase::Closed;
    reason_ = own;
    for (auto& c : clients_) {
        if (c->gone) continue;
        c->gone = true;
        post(*c->link, encode(bye(bye_reason)));
        c->link->close();
    }
    acceptor_.reset();
}

// ---------------------------------------------------------------------------------------------------------------
// Mitspieler

MatchClient::MatchClient(std::unique_ptr<Link> link, const std::string& name) : link_(std::move(link)) {
    seat_ = 1;
    Message m = of(MessageType::Hello);
    m.name = clean_name(name, "Player");
    post(*link_, encode(m));
}

MatchClient::~MatchClient() {
    MatchClient::leave();
}

void MatchClient::send(const Message& m) {
    if (!gone_ && phase_ != Phase::Closed) post(*link_, encode(m));
}

void MatchClient::tell(const Message& m) {
    if (phase_ != Phase::Connecting) send(m);
}

void MatchClient::report_map(bool has_map) {
    if (phase_ != Phase::Lobby) return;
    Message m = of(MessageType::MapCheck);
    m.lobby.map_size = lobby_.map_size;
    m.lobby.map_hash = lobby_.map_hash;
    m.has_map = has_map;
    send(m);
}

void MatchClient::command(const NetCommand& c) {
    if (phase_ != Phase::Running) return;
    Message m = of(MessageType::Input);
    m.commands.push_back(c);
    m.commands.back().team = uint8_t(seat_);
    send(m);
}

void MatchClient::ready(uint32_t initial) {
    if (phase_ != Phase::Starting) return;
    Message m = of(MessageType::Ready);
    m.sum = initial;
    send(m);
    phase_ = Phase::Running;
    silent_ms_ = 0;
}

void MatchClient::leave() {
    if (phase_ == Phase::Closed) return;
    send(bye(Reason::Left));
    link_->close();
    phase_ = Phase::Closed;
    if (reason_ == Reason::None) reason_ = Reason::Left;
}

std::string MatchClient::waiting_for() const {
    return lobby_.seats[0].name;
}

void MatchClient::do_poll(int ms) {
    if (gone_) return;
    silent_ms_ += ms;
    Bytes bytes;
    for (int i = 0; i < 256 && !gone_ && phase_ != Phase::Closed && take(*link_, bytes); ++i) {
        Message m;
        if (!decode(bytes, m)) return fail(Reason::Protocol);
        // Pings and chat come even when the host has no turns: they must not hold off the timeout.
        if (m.type != MessageType::Ping && m.type != MessageType::Pong && m.type != MessageType::Chat) silent_ms_ = 0;
        handle(m);
    }
    if (gone_ || phase_ == Phase::Closed) return;
    if (!link_->open())
        host_gone(phase_ == Phase::Connecting ? Reason::ConnectFailed : Reason::Lost);
    else if (phase_ == Phase::Connecting && silent_ms_ > kConnectMs)
        fail(Reason::Timeout);
    else if (phase_ == Phase::Starting && silent_ms_ > kLoadMs)
        fail(Reason::Timeout);
    // Vor dem ersten Zug wartet der Host vielleicht noch auf einen, der lädt.
    else if (phase_ == Phase::Running && turns_.empty() && silent_ms_ > (next_turn_ ? kSilentMs : kLoadMs + kSilentMs))
        fail(Reason::Timeout);
}

void MatchClient::handle(const Message& m) {
    if (handle_latency(*link_, 0, m)) return;
    switch (m.type) {
        case MessageType::Welcome:
            if (phase_ != Phase::Connecting || m.seat == 0) return fail(Reason::Protocol);
            seat_ = m.seat;
            phase_ = Phase::Lobby;
            break;
        case MessageType::Lobby:
            if (phase_ != Phase::Lobby) return fail(Reason::Protocol);
            lobby_ = m.lobby;
            break;
        case MessageType::Start:
            if (phase_ != Phase::Lobby || m.lobby.seats[seat_].kind != SeatKind::Human) return fail(Reason::Protocol);
            lobby_ = m.lobby;
            phase_ = Phase::Starting;
            break;
        case MessageType::Turn:
            // Lückenlos und nie weiter voraus, als der Host darf.
            if (phase_ != Phase::Running || m.turn != next_turn_ + turns_.size() || turns_.size() > kMaxLag + 4)
                return fail(Reason::Protocol);
            turns_.push_back(m.commands);
            break;
        case MessageType::Chat:
            if (!can_chat() || m.seat == seat_ || lobby_.seats[m.seat].kind != SeatKind::Human)
                return fail(Reason::Protocol);
            note_chat(m.seat, clean_chat(m.text));
            break;
        case MessageType::Left:
            if (m.seat == 0 || m.seat == seat_) return fail(Reason::Protocol);
            left_.push_back(m.seat);
            break;
        case MessageType::Desync:
            desync_turn_ = m.turn;
            host_gone(Reason::Desync);
            break;
        case MessageType::Bye:
            host_gone(m.reason == Reason::None ? Reason::HostLeft : m.reason);
            break;
        default:
            fail(Reason::Protocol);
            break;
    }
}

void MatchClient::host_gone(Reason r) {
    if (gone_) return;
    gone_ = true;
    reason_ = r;
    link_->close();
    // Schon empfangene Züge rechnet run noch: sonst fehlte das Ende der Partie, wenn der Host zuerst fertig ist.
    if (phase_ != Phase::Running || turns_.empty() || r == Reason::Desync) phase_ = Phase::Closed;
}

bool MatchClient::fetch_turn(Simulation&) {
    if (gone_) phase_ = Phase::Closed;
    return false;
}

void MatchClient::turn_done(uint32_t turn, uint32_t sum) {
    Message m = of(MessageType::Ack);
    m.turn = turn;
    m.sum = sum;
    send(m);
}

void MatchClient::fail(Reason r) {
    if (phase_ == Phase::Closed) return;
    send(bye(r));
    link_->close();
    phase_ = Phase::Closed;
    reason_ = r;
}

}  // namespace gruntz::net
