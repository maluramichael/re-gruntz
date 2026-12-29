#include "flow/match_reporter.h"

#include "core/background.h"
#include "core/lobby_setting.h"
#include "core/log.h"

#ifndef REGRUNTZ_VERSION
#define REGRUNTZ_VERSION "dev"
#endif

namespace gruntz {

namespace {
constexpr uint32_t kThisComputer = 0x7f000001;
}

void MatchReporter::begin(int humans) {
    players_ = humans >= 2 ? humans : 0;
    pings_.clear();
}

void MatchReporter::ping(int round_trip_ms) {
    if (players_) pings_.push_back(round_trip_ms);
}

void MatchReporter::end(re::match::Ending ending, int duration_seconds, bool consent,
                        const std::optional<net::NetAddress>& server) {
    if (!players_) return;
    re::match::Record r;
    r.game = kReportGame;
    r.version = REGRUNTZ_VERSION;
    r.mode = kReportMode;
    r.players = players_;
    r.duration_seconds = duration_seconds;
    re::match::set_ping(r, pings_);  // lost_percent stays 0: the game runs over TCP
    r.ending = ending;
    players_ = 0;
    if (!server) return;
    // Hidden and test runs tell nobody outside; a server on this computer is how they check the report.
    const re::match::When when{consent, background_mode() && server->ip != kThisComputer};
    sender_.start(r, when, server->ip, server->port, now_,
                  [](const std::string& text) { log_line("%s", text.c_str()); });
}

void MatchReporter::update(int ms) {
    now_ += ms / 1000.0;
    sender_.pump(now_);
}

}  // namespace gruntz
