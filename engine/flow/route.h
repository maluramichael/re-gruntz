#pragma once
// Routen des Durchlaufs (Karte 3544, docs/durchspielen.md): Zeilenbefehle eines Spielers und das Warten auf ihre
// Wirkung. Benutzt vom Fahrer (flow/campaign_player.h) und vom Wegsucher (tools/route). Hier steht nur, was ein
// Spieler mit Maus und Tastatur auch kann: wählen, hinschicken, Werkzeug und Spielzeug benutzen, Zauberstab, Chip aus
// der Grunt-Maschine geben, Grunt aus dem Ofen absetzen. Gelesen wird der Zustand, geändert nur über diese Befehle
// (tests/test_playthrough_rules.cpp prüft das am Quelltext).
//
// Befehle, je Zeile einer, '#' beginnt einen Kommentar. G = Nummer des eigenen Grunts, X Y = Kachel.
//   walk G X Y     hinschicken, warten bis er steht
//   go G X Y       hinschicken, nicht warten
//   use G X Y      Werkzeug auf die Kachel (nur, wenn der Zeiger es dort anbietet), warten bis er fertig ist
//   toy G X Y      Spielzeug auf die Kachel, ebenso
//   toyon G E      Spielzeug auf den Grunt E, dort wo er gerade steht (Klick auf den laufenden Gegner)
//   fire G E       wie useon, ohne auf das Ende zu warten (gleich danach weiterklicken)
//   fire G X Y     dasselbe auf eine Kachel
//   useon G E      Werkzeug auf den Grunt E, ebenso (Fernwaffe: Wurf auf seine jetzige Kachel)
//   attack G E     auf den Grunt E losgehen, warten bis E oder G nicht mehr da ist
//   storm X1 Y1 X2 Y2 [G...]  Schlacht: jeder untätige eigene Grunt (außer den genannten) klickt den nächsten Gegner
//                  im Rechteck an, bis keiner mehr darin steht
//   cast G         Zauberstab
//   cast G nowait  dasselbe, ohne auf das Ende zu warten (gleich danach wegklicken)
//   read G         Schriftrolle lesen (Klick auf ihr Symbol in den Action Optionz)
//   give S G       Chip aus Platz S (0 bis 11) der Grunt-Maschine an G
//   drop X Y       gebackenen Grunt auf den Erschaffungspunkt setzen
//   stop G         G bleibt stehen (Taste Z)
//   wait MS        Spielzeit verstreichen lassen
//   until at G X Y | until idle G | until walkable X Y | until blocked X Y | until ready G | until won
//   expect at G X Y | expect tool G NAME | expect alive G | expect gone E
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "game/game.h"
#include "game/items.h"

namespace gruntz::playthrough {

constexpr int kStepMs = 50;          // Spielzeit je Bild des Läufers
constexpr int kSettleMs = 1600;      // so lange untätig heißt: der Befehl ist erledigt (Warten auf Gruntz: 5 x 300 ms)
constexpr int kOrderCapMs = 120000;  // längstes Warten auf einen Befehl
constexpr int kAttackCapMs = 90000;

// Der Spielstand, an dem gespielt wird. game() ist nullptr, sobald das Level zu Ende ist (gewonnen oder verloren).
struct Host {
    virtual ~Host() = default;
    virtual Game* game() = 0;
    virtual void step() = 0;  // kStepMs Spielzeit, Hilfebücher schließt der Läufer dabei
    virtual bool won() = 0;
};

class Runner {
public:
    explicit Runner(Host& host) : host_(host) {}

    // Eine Zeile ausführen. false: error() sagt, woran es hing.
    bool run(const std::string& line) {
        error_.clear();
        std::istringstream in(line.substr(0, line.find('#')));
        std::string verb;
        if (!(in >> verb)) return true;
        std::vector<std::string> a;
        for (std::string s; in >> s;) a.push_back(s);
        const auto num = [&](size_t i) { return i < a.size() ? std::atoi(a[i].c_str()) : -1; };
        Game* g = host_.game();
        if (!g) {
            if ((verb == "until" && !a.empty() && a[0] == "won") || verb == "wait") return won_or_fail();
            return fail("das Level ist schon zu Ende");
        }
        if (verb == "wait") return pass(num(0));
        if (verb == "walk") return order(num(0), TilePos{num(1), num(2)}, Order::Move, true);
        if (verb == "go") return order(num(0), TilePos{num(1), num(2)}, Order::Move, false);
        if (verb == "use") return order(num(0), TilePos{num(1), num(2)}, Order::Use, true);
        if (verb == "toy") return order(num(0), TilePos{num(1), num(2)}, Order::Toy, true);
        if (verb == "attack") return attack(num(0), num(1));
        if (verb == "fire" && a.size() > 2) return order(num(0), TilePos{num(1), num(2)}, Order::Use, false);
        if (verb == "toyon" || verb == "useon" || verb == "fire") {
            // Erst warten, bis der Grunt bereit ist, dann auf die Kachel klicken, auf der der andere jetzt steht.
            if (!ready(num(0))) return false;
            GruntInfo other;
            if (!info(num(1), other)) return fail("Grunt " + std::to_string(num(1)) + " ist weg");
            return order(num(0), other.tile, verb == "toyon" ? Order::Toy : Order::Use, verb != "fire");
        }
        if (verb == "storm" && a.size() >= 4) {
            std::vector<int> spare;
            for (size_t i = 4; i < a.size(); ++i) spare.push_back(num(i));
            return storm(TilePos{num(0), num(1)}, TilePos{num(2), num(3)}, spare);
        }
        if (verb == "cast") {
            if (!ready(num(0))) return false;
            if (!pick(num(0)) || !host_.game()->command_cast()) return fail("Zaubern geht nicht");
            if (a.size() > 1 && a[1] == "nowait") return true;
            return settle(num(0), TilePos{-1, -1});
        }
        if (verb == "read") return read(num(0));
        if (verb == "stop") {
            if (!pick(num(0))) return false;
            host_.game()->stop_selection();
            return settle(num(0), TilePos{-1, -1});
        }
        if (verb == "give") return give(num(0), num(1));
        if (verb == "drop") return drop(TilePos{num(0), num(1)});
        if (verb == "until" || verb == "expect") {
            if (a.empty()) return fail("Bedingung fehlt");
            const bool waiting = verb == "until";
            for (int t = 0;; t += kStepMs) {
                if (condition(a)) return true;
                if (!waiting || t >= kOrderCapMs) return fail("Bedingung nicht erfüllt: " + line);
                host_.step();
                if (!host_.game()) return a[0] == "won" ? won_or_fail() : fail("das Level ist zu Ende");
            }
        }
        return fail("unbekannter Befehl: " + verb);
    }

    const std::string& error() const { return error_; }

private:
    enum class Order { Move, Use, Toy };

    bool fail(const std::string& what) {
        error_ = what;
        return false;
    }
    bool won_or_fail() { return host_.won() ? true : fail("Level verloren"); }
    bool pass(int ms) {
        for (int t = 0; t < ms && host_.game(); t += kStepMs) host_.step();
        return host_.game() ? true : won_or_fail();
    }
    bool info(int id, GruntInfo& out) { return host_.game() && host_.game()->grunt(id, out) && out.alive; }
    // Auswählen wie ein Linksklick auf den Grunt (nur, wenn er nicht schon allein gewählt ist).
    bool pick(int id) {
        GruntInfo i;
        if (!info(id, i) || i.team != 0) return fail("Grunt " + std::to_string(id) + " gibt es nicht (mehr)");
        const std::vector<int32_t> sel = host_.game()->selection();
        if (sel.size() == 1 && sel.front() == id) return true;
        return host_.game()->select(id) ? true : fail("Grunt " + std::to_string(id) + " lässt sich nicht wählen");
    }
    // Ausdauer für Werkzeug und Zauber: erst bei vollem Balken nimmt das Spiel den Befehl an.
    bool ready(int id) {
        for (int t = 0; t <= kOrderCapMs; t += kStepMs) {
            GruntInfo i;
            if (!info(id, i)) return fail("Grunt " + std::to_string(id) + " ist weg");
            if (i.stamina >= 20 && !i.busy) return true;
            host_.step();
            if (!host_.game()) return fail("das Level ist zu Ende");
        }
        return fail("Grunt " + std::to_string(id) + " wird nicht bereit");
    }
    // Warten, bis der Grunt auf der Zielkachel ruht oder eine Weile untätig ist.
    bool settle(int id, TilePos target) {
        int idle = 0;
        for (int t = 0; t <= kOrderCapMs; t += kStepMs) {
            host_.step();
            if (!host_.game()) return won_or_fail();
            GruntInfo i;
            if (!info(id, i)) return fail("Grunt " + std::to_string(id) + " ist gestorben");
            if (i.action == GruntAction::Exit) continue;  // Abgang: bis zum Sieg warten
            idle = i.busy ? 0 : idle + kStepMs;
            if (!i.busy && i.tile == target) return true;
            if (idle >= kSettleMs) return true;
        }
        return fail("Grunt " + std::to_string(id) + " kommt nicht zur Ruhe");
    }
    bool order(int id, TilePos p, Order what, bool wait_for_it) {
        if (what != Order::Move && !ready(id)) return false;
        if (!pick(id)) return false;
        Game& g = *host_.game();
        const int32_t x = tile_center(p.x), y = tile_center(p.y);
        bool ok = false;
        if (what == Order::Move) {
            ok = g.command_move(x, y);
        } else {
            if (!g.can_act(id, p, what == Order::Use ? Game::Aim::Tool : Game::Aim::Toy))
                return fail("der Zeiger bietet dort nichts an");
            ok = what == Order::Use ? g.command_use(x, y) : g.command_toy(x, y);
        }
        GruntInfo i;
        if (!ok && !(info(id, i) && i.tile == p)) return fail("Befehl nicht angenommen");
        return wait_for_it ? settle(id, what == Order::Move ? p : TilePos{-1, -1}) : true;
    }
    bool attack(int id, int enemy) {
        int idle = kSettleMs;
        for (int t = 0; t <= kAttackCapMs; t += kStepMs) {
            GruntInfo me, other;
            if (!info(enemy, other)) return true;
            if (!info(id, me)) return fail("Grunt " + std::to_string(id) + " ist gestorben");
            idle = me.busy ? 0 : idle + kStepMs;
            if (idle >= kSettleMs) {  // noch einmal klicken, wie ein Spieler
                if (!pick(id)) return false;
                host_.game()->command_move(tile_center(other.tile.x), tile_center(other.tile.y));
                idle = 0;
            }
            host_.step();
            if (!host_.game()) return won_or_fail();
        }
        return fail("der Gegner " + std::to_string(enemy) + " fällt nicht");
    }
    // Eigene Grunts setzen nach dem ersten Schlag nicht nach (Karte 3976): wie ein Spieler immer wieder klicken.
    bool storm(TilePos from, TilePos to, const std::vector<int>& spare) {
        constexpr int kIds = 256, kClickMs = 400;
        int idle[kIds] = {};
        for (int t = 0; t <= 2 * kAttackCapMs; t += kStepMs) {
            std::vector<std::pair<int, GruntInfo>> own, foes;
            for (int id = 1; id < kIds; ++id) {
                GruntInfo i;
                if (!info(id, i)) continue;
                if (i.team != 0) {
                    if (i.tile.x >= from.x && i.tile.x <= to.x && i.tile.y >= from.y && i.tile.y <= to.y)
                        foes.emplace_back(id, i);
                } else if (std::find(spare.begin(), spare.end(), id) == spare.end()) {
                    own.emplace_back(id, i);
                }
            }
            if (foes.empty()) return true;
            if (own.empty()) return fail("kein eigener Grunt mehr für die Schlacht");
            for (const auto& mine : own) {
                const int id = mine.first;
                const GruntInfo& me = mine.second;
                idle[id] = me.busy ? 0 : idle[id] + kStepMs;
                if (idle[id] < kClickMs) continue;
                const auto distance = [&](const std::pair<int, GruntInfo>& f) {
                    return std::max(std::abs(f.second.tile.x - me.tile.x), std::abs(f.second.tile.y - me.tile.y));
                };
                const auto foe = std::min_element(foes.begin(), foes.end(),
                                                  [&](const auto& l, const auto& r) { return distance(l) < distance(r); });
                if (!pick(id)) return false;
                host_.game()->command_move(tile_center(foe->second.tile.x), tile_center(foe->second.tile.y));
                idle[id] = 0;
            }
            host_.step();
            if (!host_.game()) return won_or_fail();
        }
        return fail("die Schlacht endet nicht");
    }
    // Wie LevelPlay::use_slot für das Symbol der Schriftrolle: command_toy auf die eigene Kachel.
    bool read(int id) {
        for (int t = 0; t <= kOrderCapMs; t += kStepMs) {
            GruntInfo i;
            if (!info(id, i)) return fail("Grunt " + std::to_string(id) + " ist weg");
            if (i.toy != "SCROLL") return fail("Grunt " + std::to_string(id) + " hat keine Schriftrolle");
            if (!i.busy) {
                if (!pick(id)) return false;
                if (!host_.game()->command_toy(tile_center(i.tile.x), tile_center(i.tile.y)))
                    return fail("Befehl nicht angenommen");
                return settle(id, TilePos{-1, -1});
            }
            host_.step();
            if (!host_.game()) return fail("das Level ist zu Ende");
        }
        return fail("Grunt " + std::to_string(id) + " wird nicht bereit");
    }
    bool give(int slot, int id) {
        for (int t = 0; t <= kOrderCapMs; t += kStepMs) {
            Game& g = *host_.game();
            const std::vector<std::string> slots = g.machine_slots();
            if (slot < 0 || slot >= int(slots.size())) return fail("Platz gibt es nicht");
            GruntInfo i;
            if (!info(id, i)) return fail("Grunt " + std::to_string(id) + " ist weg");
            // Wie beim Ziehen: erst, wenn der Chip auf seinem Platz liegt.
            if (!slots[size_t(slot)].empty() && g.time_ms() - g.machine_slot_time(slot) >= 1000 && !i.busy &&
                g.give_slot(slot, id))
                return settle(id, TilePos{-1, -1});
            host_.step();
            if (!host_.game()) return fail("das Level ist zu Ende");
        }
        return fail("Chip lässt sich nicht geben");
    }
    bool drop(TilePos p) {
        for (int t = 0; t <= kOrderCapMs; t += kStepMs) {
            Game& g = *host_.game();
            if (g.cooked_grunts() > 0 && g.creation_pad(p) && g.drop_cooked_grunt(p) != 0) return pass(2500);
            host_.step();
            if (!host_.game()) return fail("das Level ist zu Ende");
        }
        return fail("kein Grunt zum Absetzen");
    }
    bool condition(const std::vector<std::string>& a) {
        const auto num = [&](size_t i) { return i < a.size() ? std::atoi(a[i].c_str()) : -1; };
        Game& g = *host_.game();
        GruntInfo i;
        if (a[0] == "at") return info(num(1), i) && i.tile == TilePos{num(2), num(3)} && !i.busy;
        if (a[0] == "idle") return info(num(1), i) && !i.busy;
        if (a[0] == "ready") return info(num(1), i) && !i.busy && i.stamina >= 20;
        if (a[0] == "alive") return info(num(1), i);
        if (a[0] == "gone") return !info(num(1), i);
        if (a[0] == "tool") return info(num(1), i) && a.size() > 2 && i.tool.compare(0, a[2].size(), a[2]) == 0;
        // Eine gesunkene Brücke ist Wasser, keine Wand: auch das sperrt.
        const uint64_t closed = kTraitNogo | kTraitSolid | kTraitWater | kTraitDeath | kTraitHole;
        if (a[0] == "walkable") return (g.traits(TilePos{num(1), num(2)}) & closed) == 0;
        if (a[0] == "blocked") return (g.traits(TilePos{num(1), num(2)}) & closed) != 0;
        return false;  // "won": das Spiel läuft noch
    }

    Host& host_;
    std::string error_;
};

}  // namespace gruntz::playthrough
