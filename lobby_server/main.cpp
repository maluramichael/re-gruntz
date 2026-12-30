// gruntz-lobby: Lobby-Server für re-gruntz (docs/module-netz.md). Hosts melden ihre Sitzungen an und frischen sie alle
// 10 s auf, Spieler fragen die Liste ab und lassen sich beim Beitreten vermitteln (Lochstanzen). Die Schleife, die
// Optionen und -health liefert der gemeinsame Lobby-Kern (anvil include/re/lobby_server.h), das Protokoll des Spiels
// steht in engine/net/lobby.h. Der Server leitet nie Spielverkehr weiter.
//
// Aufruf: gruntz-lobby -help (Optionen, jede auch als Umgebungsvariable GRUNTZ_LOBBY_<NAME>, z. B. GRUNTZ_LOBBY_PORT)
#include "net/lobby.h"
#include "re/lobby_server.h"

int main(int argc, char** argv) {
    static const re::lobby::ServerSpec spec{"gruntz-lobby",
                                            "Lobby-Server fuer re-gruntz (zeigt, wer hostet; kein Spielverkehr)",
                                            "GRUNTZ_LOBBY",
                                            gruntz::net::kSpec.default_port,
                                            300,
                                            "gzlb-1",
                                            "gruntz"};
    return re::lobby::serve<gruntz::net::LobbyProtocol>(spec, argc, argv);
}
