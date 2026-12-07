// Mehrspieler (Karte 3440), Spiellogik: mehrere menschliche Teams, fremde Gruntz, Befehlssenke, Prüfsumme und Ende der
// Partie. Braucht die Spieldaten (Battlez-Karte aus GAME/MULTI).
#include <string>
#include <vector>

#include "check.h"
#include "net_bot.h"

using namespace gruntz;
using gruntz::test::check;
using gruntz::test::kNetMap;
using gruntz::test::net_fort;
using gruntz::test::net_setup;

namespace {

struct NetBattle {
    NetBattle(const GameData& data, int local, int humans) {
        level = WwdLevel::decode(data.load(kNetMap));
        game.load(data, level);
        game.set_local_team(local);
        game.start_battle(net_setup(humans));
    }
    int32_t any_grunt(int team) const {
        for (const GruntInfo& g : game.grunts())
            if (g.team == team && g.alive) return g.id;
        return 0;
    }
    WwdLevel level;
    Game game;
};

GameCommand command(GameCommand::Kind kind, int team, int32_t a = 0, int32_t b = 0, int32_t c = 0) {
    GameCommand g;
    g.kind = kind;
    g.team = uint8_t(team);
    g.a = a;
    g.b = b;
    g.c = c;
    return g;
}

TilePos tile_of(const Game& g, int32_t id) {
    GruntInfo i;
    g.grunt(id, i);
    return i.tile;
}

}  // namespace

// Befehle tragen das Team des Absenders: fremde Gruntz, Pads und Öfen sind tabu, eigene gehorchen.
GRUNTZ_TEST_DATA(rules_multiplayer_foreign_grunts) {
    const GameData data(game_dir);
    NetBattle b(data, 0, 2);
    for (int i = 0; i < 300; ++i) b.game.tick(10);
    const int32_t theirs = b.any_grunt(0), own = b.any_grunt(1);
    const TilePos before = tile_of(b.game, theirs);
    // Team 1 will den Grunt von Team 0 wählen und schicken.
    b.game.apply(command(GameCommand::Kind::Select, 1, theirs));
    b.game.apply(command(GameCommand::Kind::Move, 1, tile_center(before.x), tile_center(before.y + 1)));
    for (int i = 0; i < 200; ++i) b.game.tick(10);
    check(tile_of(b.game, theirs) == before, "fremder Grunt bleibt stehen");
    check(b.game.selection().empty(), "die Auswahl von Team 0 bleibt leer");
    // Eigener Grunt gehorcht; die Auswahl ist je Team.
    b.game.apply(command(GameCommand::Kind::Select, 0, theirs));
    b.game.apply(command(GameCommand::Kind::Select, 1, own));
    check(b.game.selection() == std::vector<int32_t>{theirs}, "Team 0 hat seine eigene Auswahl");
    b.game.set_local_team(1);
    check(b.game.selection() == std::vector<int32_t>{own}, "Team 1 ebenso");
    const TilePos start = tile_of(b.game, own);
    bool moved = false;
    for (int dir = 0; dir < 4 && !moved; ++dir) {
        const TilePos p{start.x + (dir == 0) - (dir == 1), start.y + (dir == 2) - (dir == 3)};
        b.game.apply(command(GameCommand::Kind::Move, 1, tile_center(p.x), tile_center(p.y)));
        for (int i = 0; i < 100; ++i) b.game.tick(10);
        moved = tile_of(b.game, own) != start;
    }
    check(moved, "Team 1 schickt seinen Grunt");
    check(!b.game.valid_command(command(GameCommand::Kind::Move, 1, -1, 5)) &&
              !b.game.valid_command(command(GameCommand::Kind::Move, 4, 5, 5)) &&
              !b.game.valid_command(command(GameCommand::Kind::DropGrunt, 1, 1 << 30, 0)) &&
              !b.game.valid_command(command(GameCommand::Kind::DropGrunt, 1, 1, 1, INT32_MIN)) &&
              !b.game.valid_command(command(GameCommand::Kind::GiveSlot, 1, 12, 1)) &&
              !b.game.valid_command(command(GameCommand::Kind::Destruct, 1)) &&
              !b.game.valid_command(command(GameCommand::Kind(1), 1)),
          "unmögliche Befehle werden erkannt");
}

// Das lokale Team ist nur Anzeige: dieselben Befehle ergeben bei verschiedenem lokalem Team Zug für Zug denselben
// Stand (drei Menschen, ein Computer, 90 s mit Kämpfen, Öfen und Grunt-Maschine).
GRUNTZ_TEST_DATA(rules_multiplayer_local_team) {
    const GameData data(game_dir);
    NetBattle a(data, 0, 3), b(data, 2, 3);
    NetBattle view[3] = {{data, 0, 3}, {data, 1, 3}, {data, 2, 3}};
    int mismatches = 0, commands = 0, drops = 0, gives = 0;
    for (uint32_t turn = 0; turn < 900; ++turn) {
        std::vector<GameCommand> list;
        for (NetBattle& v : view)
            for (const GameCommand& c : test::net_bot(v.game, v.level, turn)) list.push_back(c);
        for (const GameCommand& c : list) {
            drops += c.kind == GameCommand::Kind::DropGrunt;
            gives += c.kind == GameCommand::Kind::GiveSlot;
            for (Game* g : {&a.game, &b.game, &view[0].game, &view[1].game, &view[2].game}) g->apply(c);
        }
        commands += int(list.size());
        for (Game* g : {&a.game, &b.game, &view[0].game, &view[1].game, &view[2].game}) {
            g->tick(100);
            g->take_events();
            g->take_object_changes();
            g->take_tile_changes();
        }
        mismatches += a.game.checksum() != b.game.checksum() || a.game.checksum() != view[1].game.checksum();
    }
    check(commands > 400 && drops > 0 && gives > 0, "Befehle gespielt (" + std::to_string(commands) + ", Abwürfe " +
                                                        std::to_string(drops) + ", Chips " + std::to_string(gives) +
                                                        ")");
    check(mismatches == 0, "900 Züge gleiche Prüfsumme (" + std::to_string(mismatches) + " Abweichungen)");
    const uint32_t sum = a.game.checksum();
    // Ein Werkzeug, das er noch nicht hat (nach 90 s kann er jedes tragen).
    const int32_t some = a.any_grunt(0) ? a.any_grunt(0) : a.any_grunt(3);
    GruntInfo info;
    check(a.game.grunt(some, info), "ein Grunt lebt noch");
    a.game.give_tool(some, info.tool == "SHOVEL" ? "WAND" : "SHOVEL");
    check(a.game.checksum() != sum, "eine Änderung ändert die Prüfsumme");
}

// Zwei Menschen: die Partie läuft weiter, bis nur noch ein Team oder kein Mensch übrig ist; jeder sieht sein Ergebnis.
GRUNTZ_TEST_DATA(rules_multiplayer_end) {
    const GameData data(game_dir);
    NetBattle b(data, 0, 2);
    for (int t = 2; t <= 3; ++t) {
        const TilePos f = net_fort(b.level, t);
        check(b.game.place_grunt(b.any_grunt(0), TilePos{f.x - 1, f.y - 1}, true),
              "Grunt von Team 0 neben Fort " + std::to_string(t));
        for (int i = 0; i < 250; ++i) b.game.tick(10);
    }
    for (int i = 0; i < 400; ++i) b.game.tick(10);
    check(b.game.state() == GameState::Running, "beide Computer weg, zwei Menschen: weiter");
    b.game.apply(command(GameCommand::Kind::Resign, 1));
    check(b.game.battle_team(1).defeated, "Team 1 gibt auf und scheidet aus");
    for (int i = 0; i < 350; ++i) b.game.tick(10);
    check(b.game.state() == GameState::Won, "Team 0 sieht Sieg");
    b.game.set_local_team(1);
    check(b.game.state() == GameState::Lost, "Team 1 sieht Niederlage");

    // Ohne Menschen ist Schluss, auch wenn mehrere Computer übrig sind.
    NetBattle none(data, 0, 2);
    none.game.apply(command(GameCommand::Kind::Resign, 0));
    for (int i = 0; i < 400; ++i) none.game.tick(10);
    check(none.game.state() == GameState::Running, "ein Mensch übrig: weiter");
    none.game.apply(command(GameCommand::Kind::Resign, 1));
    for (int i = 0; i < 400; ++i) none.game.tick(10);
    check(none.game.state() == GameState::Lost, "kein Mensch übrig: Ende");
}

// Mit Befehlssenke (Netzspiel) ändert die Oberfläche am Spielstand nichts; der gemeldete Befehl wirkt erst mit apply.
GRUNTZ_TEST_DATA(rules_multiplayer_command_sink) {
    const GameData data(game_dir);
    NetBattle b(data, 1, 2);
    for (int i = 0; i < 300; ++i) b.game.tick(10);
    std::vector<GameCommand> sent;
    b.game.set_command_sink([&](const GameCommand& c) { sent.push_back(c); });
    const int32_t own = b.any_grunt(1);
    const TilePos p = tile_of(b.game, own);
    const uint32_t sum = b.game.checksum();
    check(b.game.select_at(tile_center(p.x), tile_center(p.y)), "Klick auf den eigenen Grunt wird erkannt");
    check(!b.game.select_at(tile_center(tile_of(b.game, b.any_grunt(0)).x),
                            tile_center(tile_of(b.game, b.any_grunt(0)).y)),
          "fremder Grunt ist keine Auswahl");
    b.game.clear_selection();
    b.game.command_move(tile_center(p.x), tile_center(p.y + 1));
    b.game.stop_selection();
    check(sent.size() == 4 && sent[0].kind == GameCommand::Kind::Select && sent[0].a == own && sent[0].team == 1,
          "Befehle landen mit dem lokalen Team in der Senke (" + std::to_string(sent.size()) + ")");
    check(b.game.checksum() == sum && b.game.selection().empty(), "der Spielstand ist unverändert");
    b.game.apply(sent[0]);
    check(b.game.selection() == std::vector<int32_t>{own}, "erst apply wählt den Grunt");
    check(sent.size() == 4, "apply geht nicht an die Senke");
    bool private_voice = false;
    for (const GameEvent& e : b.game.take_events())
        if (e.kind == GameEventKind::Voice && e.grunt_id == own) private_voice = e.only_team == 1;
    check(private_voice, "die Antwort auf die Auswahl gilt nur Team 1");
}
