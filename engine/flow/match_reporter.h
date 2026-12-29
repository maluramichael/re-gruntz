#pragma once
// The anonymous match report of a hosted network game (anvil docs/match-report.md, docs/module-netz.md): what the
// host measured, sent once to the lobby server and only with the consent of the player.
#include <cstdint>
#include <optional>
#include <vector>

#include "net/address.h"
#include "re/match_sender.h"

namespace gruntz {

class MatchReporter {
public:
    // A hosted game starts. With less than two human players nothing is ever sent.
    void begin(int humans);
    void ping(int round_trip_ms);
    // Once per begin, further calls do nothing. consent: the tick box of the launcher.
    void end(re::match::Ending ending, int duration_seconds, bool consent,
             const std::optional<net::NetAddress>& server);
    // Once per frame: waits for the answer of the server.
    void update(int ms);

private:
    re::match::Sender sender_;
    std::vector<int> pings_;
    int players_ = 0;  // 0: no game to report
    double now_ = 0;   // seconds
};

}  // namespace gruntz
