// Battlez (Karte 3406): Teams, Forts, Goo-Brunnen, Computergegner, Flüche. Wird mitten in struct Game::Impl
// (game.cpp) eingebunden und nutzt dessen Mitglieder. Belege, Zahlen und Offenes: docs/module-battlez.md.
// Quellen der Zahlen: GAME/ATTRIBUTEZ.TXT ([Battlez], [Multiplayer], [Warlordz], [Powerupz]) und Gruntz.exe 1.01.

// ---- Zahlen (ATTRIBUTEZ.TXT) ----
static constexpr uint32_t kBattleTickMs = 100;
static constexpr uint32_t kTimePerGoo = 600;   // [Multiplayer] TimePerGoo: Brunnen +1
static constexpr int kWellFull = 100;          // bei 100 backt ein Grunt
static constexpr uint32_t kOvenBakeMs = 5000;  // GruntOvenDelay 200 ms mal 25 Schritte
static constexpr uint32_t kTimePerResource =
    15000;  // [Multiplayer] TimePerResource: Grunt-Maschine liefert einen Gegenstand
static constexpr uint32_t kBattleEndDelay = 3000;    // Verzögerung bis Sieg/Niederlage (FUN_0047c2a0)
static constexpr uint32_t kBattleExitMs = 2000;      // Ausgangs-Animation des erobernden Grunts (Dauer vermutet)
static constexpr uint32_t kCurseMs = 30000;          // Fluchdauer (FUN_004d8a30 und Geschwister)
static constexpr int kGruntRatio = 25;               // [Battlez] GruntRatio
static constexpr int kDefenderChance = 25;           // [Battlez] DefenderChance
static constexpr uint32_t kAiGruntTimeMs = 15000;    // [Battlez] GruntCreationTime
static constexpr uint32_t kAiResourceTimeMs = 1750;  // [Battlez] ResourceCreationTime
static constexpr int kAiPercent[3] = {100, 50, 33};  // easy; normal (Schlüsselfehler der Exe: 50 statt 66); hard

struct BattleTeam {
    bool in_game = false;
    bool defeated = false;
    int difficulty = -1;  // -1 Mensch, 0 easy, 1 normal, 2 hard
    int max_gruntz = 8;
    int well = 0;  // Goo im Brunnen 0 bis 100
    uint32_t next_goo = 0, next_item = 0, next_grunt = 0, next_resource = 0;
    uint32_t oven_done[Game::kOvens] = {};  // Zeitpunkt, zu dem der backende Grunt fertig ist, 0 = keiner
    int forts = 0, kills = 0, made = 0, tools = 0, toys = 0, powerups = 0, curses = 0;
    uint32_t curse_until[4] = {};  // BLACKSCREEN, MINICAM, RANDOMCOLORZ, SCREENSHAKE (Levelzeit, 0 = aus)
};
struct BattlePointObj {
    TilePos tile;
    int group = 0;  // Team laut Level (smarts)
};
struct FlagObj {
    int wwd_index = -1;
    TilePos tile;
    int group = 0;
    int owner = 0;
};
bool battle = false;
bool battle_started = false;
bool battle_over = false;
int battle_winner = -1;  // Team, das übrig ist, -1: niemand bzw. noch offen
BattleTeam bt[4];
std::vector<BattlePointObj> waypoints;
std::vector<BattlePointObj> guardpoints;
std::vector<FlagObj> flags;

int alive_count(int team) const {
    int n = 0;
    for (const Grunt& g : grunts)
        if (g.team == team && g.alive() && !g.exiting) ++n;
    return n;
}
int oven_count(int team) const {
    int n = 0;
    for (int i = 0; i < Game::kOvens; ++i) n += ovens[team][i] || bt[team].oven_done[i];
    return n;
}
static uint32_t ai_time(uint32_t base, int difficulty) {
    return uint32_t(base * 0.01 * kAiPercent[std::max(0, std::min(2, difficulty))]);
}

// Neuer Grunt auf einer Kachel (Erschaffungspunkt). nullptr, wenn sie belegt ist.
Grunt* spawn_battle_grunt(int team, TilePos p, const char* entrance) {
    if (!valid(p) || occ[size_t(index(p))]) return nullptr;
    Grunt g;
    g.id = next_grunt_id();
    g.team = team;
    g.color = team_color_name(team);
    g.tile = p;
    g.rate = tool_info(g.tool).rate;
    g.guard = p;
    if (bt[team].difficulty >= 0) {
        int defenders = 0;
        for (const Grunt& o : grunts)
            if (o.team == team && o.alive() && o.ai == "BattleDefender") ++defenders;
        const bool defender =
            int(random(100)) < kDefenderChance && defenders < std::max(1, bt[team].max_gruntz * kGruntRatio / 100);
        g.ai = defender ? "BattleDefender" : "BattleAttacker";
        g.alert_distance = defender ? 8 : 3;  // Verteidiger: 8 Kacheln (FUN_004334b0)
    }
    occ[size_t(index(p))] = g.id;
    set_action(g, GruntAction::Entrance);
    g.entrance_kind = entrance;
    if (g.entrance_kind == "DROP") g.safe_until = now + kEntranceSafe;
    grunts.push_back(g);
    schedule_grunt(grunts.back(), kDropEntrance, TaskKind::FinishEntrance);
    ++bt[team].made;
    return &grunts.back();
}
// Erster freier Erschaffungspunkt, den das Team gerade besitzt.
bool spawn_on_free_pad(int team) {
    for (const CreationPointObj& c : creation_points)
        if (c.team == team && spawn_battle_grunt(team, c.tile, "DROP")) return true;
    return false;
}

void start_battle(const Game::BattleSetup& s) {
    if (!battle) return;
    battle_started = true;
    battle_over = false;
    battle_winner = -1;
    for (int t = 0; t < 4; ++t) {
        selection[t].clear();
        for (std::string& slot : slots[t]) slot.clear();
        BattleTeam& b = bt[t];
        b = BattleTeam{};
        b.in_game = s.active[t];
        b.difficulty = std::max(-1, std::min(2, s.difficulty[t]));  // -1 Mensch, auf jedem Platz
        b.max_gruntz = std::max(1, std::min(15, s.max_gruntz[t]));
        b.next_goo = now + kTimePerGoo;
        b.next_item = now + kTimePerResource;
        if (b.difficulty >= 0) {
            b.next_grunt = now + ai_time(kAiGruntTimeMs, b.difficulty);
            b.next_resource = now + ai_time(kAiResourceTimeMs, b.difficulty);
        }
        for (int i = 0; i < Game::kOvens; ++i) ovens[t][i] = false;
        goo_count[t] = 0;
    }
    for (FortObj& f : forts) {
        f.owner = f.team;
        f.active = f.team >= 0 && f.team < 4 && bt[f.team].in_game;
    }
    // Start: ein Grunt je eigenem Erschaffungspunkt, höchstens MaxGruntz (FUN_004d2b50, FUN_00425bb0).
    for (int t = 0; t < 4; ++t) {
        if (!bt[t].in_game) continue;
        for (const CreationPointObj& c : creation_points)
            if (c.team == t && alive_count(t) < bt[t].max_gruntz) spawn_battle_grunt(t, c.tile, "DROP");
    }
    schedule(kBattleTickMs, Task{TaskKind::BattleTick, 0, 0, {}, 0});
}

// Gegenstand der Grunt-Maschine des Menschen nach ATTRIBUTEZ [Multiplayer] (Werkzeuge 60 %, Spielzeuge 30 %, Ziegel
// 10 %, Werkzeuge gewichtet) oder der Computer-KI nach [Battlez] (65/25/10, Werkzeuge gleich). Spielzeuge in beiden
// gleich. Ziegel erscheinen hier als Werkzeug BRICK.
std::string battle_random_item(bool human) {
    static const char* const kTools[] = {"BOMB",   "BOOMERANG",    "BRICK",  "CLUB",    "GAUNTLETZ", "GLOVEZ",
                                         "GOOBER", "GRAVITYBOOTZ", "GUNHAT", "NERFGUN", "ROCK",      "SHIELD",
                                         "SHOVEL", "SPRING",       "SPY",    "SWORD",   "TIMEBOMB",  "TOOB",
                                         "WAND",   "WELDER",       "WINGZ"};
    static const char* const kToys[] = {"BABYWALKER", "BEACHBALL", "BIGWHEEL", "GOKART",    "JACKINTHEBOX",
                                        "JUMPROPE",   "POGOSTICK", "SCROLL",   "SQUEAKTOY", "YOYO"};
    // [Multiplayer] Bombz bis Wingz, Reihenfolge wie kTools.
    static const int kWeights[] = {125, 60,  100, 100, 200, 100, 200, 100, 60, 75, 60,
                                   100, 200, 100, 100, 75,  100, 100, 60,  60, 60};
    const uint32_t r = random(100);
    if (r < (human ? 60u : 65u)) {
        if (!human) return kTools[random(21)];
        int total = 0;
        for (const int weight : kWeights) total += weight;
        int roll = int(random(uint32_t(total)));
        size_t i = 0;
        while (roll >= kWeights[i]) roll -= kWeights[i++];
        return kTools[i];
    }
    if (r < 90) return kToys[random(10)];
    return "BRICK";
}

void battle_give_machine_item(int team) {
    const std::string item = battle_random_item(true);
    const ItemType type = item_type(item);
    const int row = type == ItemType::Tool ? 0 : type == ItemType::Toy ? 1 : 2;
    for (int s = 0; s < 4; ++s)
        if (slots[team][row * 4 + s].empty()) {
            slots[team][row * 4 + s] = item;
            slot_time[team][row * 4 + s] = now;
            ++bt[team].tools;  // Statistik "Toolz/Toyz" zählt gefundene oder ausgegebene Gegenstände
            if (type == ItemType::Toy) {
                --bt[team].tools;
                ++bt[team].toys;
            }
            return;
        }
}

void battle_ai_resource(int team) {
    std::vector<Grunt*> pool;
    for (Grunt& g : grunts)
        if (g.team == team && g.alive() && !g.exiting && !g.ai.empty()) pool.push_back(&g);
    if (pool.empty()) return;
    // Wer noch kein Werkzeug trägt, bekommt zuerst eins; sonst in 10 % der Runden ein Zufallsgrunt (FUN_00425d20).
    std::vector<Grunt*> bare;
    for (Grunt* g : pool)
        if (g->tool.empty() && !busy(*g)) bare.push_back(g);
    Grunt* target = !bare.empty() ? bare[random(uint32_t(bare.size()))]
                                  : (random(10) == 0 ? pool[random(uint32_t(pool.size()))] : nullptr);
    if (!target) return;
    const std::string item = battle_random_item(false);
    if (item_type(item) == ItemType::Toy) {
        target->toy = item;
        ++bt[team].toys;
    } else {
        target->tool = item;
        target->rate = tool_info(item).rate;
        ++bt[team].tools;
    }
}

void battle_tick() {
    if (state != GameState::Running || battle_over) return;
    for (int t = 0; t < 4; ++t) {
        BattleTeam& b = bt[t];
        if (!b.in_game || b.defeated) continue;
        while (now >= b.next_goo) {
            b.next_goo += kTimePerGoo;
            if (b.well < kWellFull) ++b.well;
        }
        // Brunnen voll: der Grunt backt im ersten freien Ofen, der Brunnen läuft von vorn (FUN_005055b0).
        if (b.well >= kWellFull) {
            for (int i = 0; i < Game::kOvens; ++i)
                if (!ovens[t][i] && !b.oven_done[i]) {
                    b.oven_done[i] = now + kOvenBakeMs;
                    b.well = 0;
                    break;
                }
        }
        for (int i = 0; i < Game::kOvens; ++i)
            if (b.oven_done[i] && now >= b.oven_done[i]) {
                b.oven_done[i] = 0;
                ovens[t][i] = true;
                if (b.difficulty < 0) {
                    const size_t first = events.size();
                    sound("GAME/SOUNDZ/COOKINGCOMPLETE", 0, 0);
                    private_since(first, t);
                }
            }
        if (b.difficulty < 0) {
            if (now >= b.next_item) {
                b.next_item += kTimePerResource;
                battle_give_machine_item(t);
            }
            continue;
        }
        // Computerteam: neuer Grunt im Takt, Werkzeug-Runde im Takt (FUN_00425d20).
        if (now >= b.next_grunt) {
            b.next_grunt = now + ai_time(kAiGruntTimeMs, b.difficulty);
            if (alive_count(t) < b.max_gruntz) spawn_on_free_pad(t);
        }
        if (now >= b.next_resource) {
            b.next_resource = now + ai_time(kAiResourceTimeMs, b.difficulty);
            battle_ai_resource(t);
        }
        // Das Goo der Computerteams geht in ihre Grunts über den Takt oben, der Brunnen bleibt unbenutzt.
        b.well = 0;
    }
    schedule(kBattleTickMs, Task{TaskKind::BattleTick, 0, 0, {}, 0});
}

// Eroberung (FUN_0043f510): ein Grunt eines anderen Teams im 3x3-Feld des Forts. Der Besitzer scheidet aus, seine
// Gruntz sprengen sich, Erschaffungspunkte und Fahnen gehen an den Eroberer, der Eroberer verbraucht sich.
bool try_conquer(Grunt& g, TilePos p) {
    if (!battle || !battle_started || battle_over || g.team < 0 || g.team > 3) return false;
    if (!bt[g.team].in_game || bt[g.team].defeated) return false;
    for (FortObj& f : forts) {
        if (!f.active || f.owner == g.team || chebyshev(f.center, p) > 1) continue;
        conquer(f, g);
        return true;
    }
    return false;
}
void conquer(FortObj& f, Grunt& by) {
    const int loser = f.owner, winner = by.team;
    f.owner = winner;
    f.active = false;
    bt[loser].defeated = true;
    ++bt[winner].forts;
    static const char* const kWarlords[4] = {"KING", "NAPOLEAN", "PATTON", "VIKING"};
    for (CreationPointObj& c : creation_points)
        if (c.team == loser) {
            c.team = winner;
            ObjectChange ch;
            ch.kind = ObjectChange::Kind::Recolor;
            ch.wwd_index = c.wwd_index;
            ch.color = team_color_name(winner);
            object_changes.push_back(ch);
        }
    for (FlagObj& fl : flags)
        if (fl.owner == loser) {
            fl.owner = winner;
            ObjectChange ch;
            ch.kind = ObjectChange::Kind::Recolor;
            ch.wwd_index = fl.wwd_index;
            ch.color = team_color_name(winner);
            ch.image_set = std::string("GAME/IMAGEZ/FORTRESSFLAGZ/") + kWarlords[winner];
            object_changes.push_back(ch);
        }
    for (Grunt& g : grunts)
        if (g.team == loser && g.alive() && !g.exiting) explode(g);
    interrupt(by);
    by.walking = false;
    by.exiting = true;
    set_action(by, GruntAction::Exit);
    schedule(kBattleExitMs, Task{TaskKind::BattleExit, by.id, 0, {}, 0});
    GameEvent& e = push_event(GameEventKind::Conquered, tile_center(f.center.x), tile_center(f.center.y), by.id);
    e.detail = std::to_string(loser) + " " + std::to_string(winner);
    sound("GAME/SOUNDZ/FINISHLEVEL", tile_center(f.center.x), tile_center(f.center.y));
    battle_check_end();
}
void battle_exit(int32_t grunt_id) {
    for (Grunt& g : grunts)
        if (g.id == grunt_id) {
            if (valid(g.tile) && occ[size_t(index(g.tile))] == g.id) occ[size_t(index(g.tile))] = 0;
            g.removed = true;
        }
    check_lost();
}
// Ende der Partie: kein Mensch oder höchstens ein Team ist übrig (3 s Verzögerung). Im Einzelspiel wie bisher: Sieg,
// wenn kein Computer mehr da ist, Niederlage, wenn das Fort des Menschen fällt.
void battle_check_end() {
    if (battle_over || state != GameState::Running) return;
    int alive = 0, humans = 0, last = -1;
    for (int t = 0; t < 4; ++t) {
        if (!bt[t].in_game || bt[t].defeated) continue;
        ++alive;
        last = t;
        if (bt[t].difficulty < 0) ++humans;
    }
    if (humans > 0 && alive > 1) return;
    battle_over = true;
    battle_winner = alive == 1 ? last : -1;
    schedule(kBattleEndDelay, Task{TaskKind::BattleEnd, 0, 0, {}, 0});
}
void battle_end() {
    if (state != GameState::Running) return;
    // Internes Ergebnis: hat ein Mensch gewonnen? Was der lokale Spieler sieht, sagt Game::state().
    const bool won = battle_winner >= 0 && bt[battle_winner].difficulty < 0;
    state = won ? GameState::Won : GameState::Lost;
    push_event(won ? GameEventKind::Won : GameEventKind::Lost, 0, 0);
}
// Ausscheiden auch ohne Fort-Verlust: keine Gruntz mehr und keine in den Öfen (FUN_0047c2a0, Fall 4).
void battle_check_no_grunts() {
    if (battle_over || !battle_started) return;
    bool out = false;
    for (int t = 0; t < 4; ++t) {
        if (!human(t) || bt[t].defeated || alive_count(t) != 0 || oven_count(t) != 0) continue;
        bt[t].defeated = true;
        out = true;
    }
    if (out) battle_check_end();
}
// Ein Spieler gibt auf (Netzspiel): seine Gruntz sprengen sich, sein Team scheidet aus.
bool resign(int team) {
    if (!battle || !battle_started || battle_over || state != GameState::Running) return false;
    if (!bt[team].in_game || bt[team].defeated) return false;
    bt[team].defeated = true;
    selection[team].clear();
    for (Grunt& g : grunts)
        if (g.team == team && g.alive() && !g.exiting) explode(g);
    battle_check_end();
    return true;
}

// Computergegner (FUN_00426750): Verteidiger laufen die WayPoints ihres Teams ab, Angreifer marschieren zum Fort
// eines zufällig gewählten lebenden Gegners.
bool battle_ai(Grunt& g) {
    if (!battle || !battle_started || battle_over) return false;
    if (g.ai == "BattleDefender") {
        std::vector<TilePos> mine;
        for (const BattlePointObj& wp : waypoints)
            if (wp.group == g.team) mine.push_back(wp.tile);
        if (mine.empty()) return false;
        return walk_to(g, mine[random(uint32_t(mine.size()))]);
    }
    if (g.ai == "BattleAttacker") {
        if (g.battle_target < 0 || g.battle_target > 3 || bt[g.battle_target].defeated ||
            !bt[g.battle_target].in_game) {
            std::vector<int> cand;
            for (int t = 0; t < 4; ++t)
                if (t != g.team && bt[t].in_game && !bt[t].defeated) cand.push_back(t);
            if (cand.empty()) return false;
            g.battle_target = cand[random(uint32_t(cand.size()))];
        }
        for (const FortObj& f : forts)
            if (f.team == g.battle_target) return walk_to(g, f.center) || walk_to(g, f.center, true);
    }
    return false;
}

// Flüche (FUN_004d8a30 und Geschwister): 30 s, wirken auf die anderen menschlichen Teams, nicht auf den Aufheber.
static int curse_index(const std::string& item) {
    if (item == "BLACKSCREEN") return 0;
    if (item == "MINICAM") return 1;
    if (item == "RANDOMCOLORZ") return 2;
    if (item == "SCREENSHAKE") return 3;
    return -1;
}
void apply_curse(Grunt& g, const std::string& item) {
    const int k = curse_index(item);
    if (k < 0 || !battle || g.team < 0 || g.team > 3) return;
    ++bt[g.team].curses;
    for (int t = 0; t < 4; ++t)
        if (t != g.team && bt[t].in_game && !bt[t].defeated && bt[t].difficulty < 0)
            bt[t].curse_until[k] = now + kCurseMs;
}

// Zeitlimit und Stoppuhr (Karte 3406): FUN_0049bbc0 zeigt GAME_TIMER, bei 0 sterben die Gruntz des lokalen Teams
// (FUN_0047a3e0, Tod vermutet); der Gegenstand STOPWATCH (0x4b) addiert StopwatchMinutes 1 / StopwatchSeconds 0
// ([Powerupz]) und wirkt nur, wenn das Level ein Limit hat. Kein ausgelieferter Level hat eins (alle 54 geprüft).
static constexpr uint32_t kStopwatchMs = 60000;
uint32_t time_limit_end = 0;  // Levelzeit, zu der die Zeit abläuft, 0 = kein Limit
void set_time_limit(uint32_t ms) {
    time_limit_end = ms ? now + ms : 0;
    if (ms) schedule(ms, Task{TaskKind::TimeUp, 0, 0, {}, 0});
}
void add_time(uint32_t ms) {
    if (!time_limit_end || state != GameState::Running) return;
    time_limit_end += ms;
    schedule(time_limit_end - now, Task{TaskKind::TimeUp, 0, 0, {}, 0});
}
void time_up() {
    if (!time_limit_end || now < time_limit_end || state != GameState::Running) return;
    time_limit_end = 0;
    for (Grunt& g : grunts)
        if (human(g.team) && g.alive() && !g.exiting) explode(g);
}
