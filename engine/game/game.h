#pragma once
// Spiellogik von Gruntz (Meilenstein 4): Levelzustand aus dem WWD, Grunts mit Auswahl, Laufbefehl,
// Wegsuche, Werkzeugen, Schaltern, Tod und Ausgang. Zeichnet nichts und braucht keine Windows-Header.
// Die Darstellung bekommt je Grunt eine GruntPose (game/grunt_pose.h), dazu Kachelwechsel, Objektwechsel
// und Ereignisse für Ton und Effekte. Regeln und Herkunft: docs/module-game.md.
//
// Zeit: die Logik rechnet in festen Schritten zu 10 ms (kStepMs). tick(ms) sammelt Zeit an und rechnet so
// viele Schritte, wie hineinpassen; gleiche Eingaben ergeben immer denselben Ablauf.
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "game/grunt_pose.h"
#include "game/tile_rules.h"

namespace gruntz {

class GameData;
struct WwdLevel;

struct TilePos {
    int32_t x = 0, y = 0;
    bool operator==(const TilePos& o) const { return x == o.x && y == o.y; }
    bool operator!=(const TilePos& o) const { return !(*this == o); }
};

enum class GameState : uint8_t { Running, Won, Lost };

// Why the local player lost. The numbers are those of the original and of the pictures DIALOG/REASON (Gruntz.exe 1.01,
// 0x0047c2a0): "Lost all Gruntz", "Time expired", "Fortress overtaken", "Lost Warpstone".
enum class LostReason : uint8_t { None = 0, NoGruntz = 3, TimeUp = 4, FortTaken = 5, WarpstoneLost = 6 };

enum class GameEventKind : uint8_t {
    Sound,        // Geräusch an Position: sound = Archivpfad mit .WAV (GRUNTZ.REZ)
    Voice,        // Grunt spricht: sound = Pfad in GRUNTZ.VRZ ("VOICES/...WAV"), grunt_id gesetzt
    Animation,    // Effekt an Position: animation (ANI ohne Endung), images (Bildersatz), z. B. Felsbruch, Erde
    Step,         // Grunt beginnt einen Schritt (für Schrittgeräusche, sound leer)
    Pickup,       // grunt_id hebt detail auf (Darstellung: GRUNTZ/ANIZ/PICKUPS/<animation-Name>)
    ToolUse,      // grunt_id benutzt sein Werkzeug detail auf Kachel (x, y)
    Death,        // grunt_id stirbt, detail = Todesart (SINK, HOLE, EXPLODE, DEATH ...)
    Help,         // Hilfebuch aufgehoben, detail = Textnummer (smarts des InGameText)
    Checkpoint,   // Kontrollpunkt erreicht (Fahne bei x, y)
    LevelExit,    // Grunt mit Warpstein am Ausgang: alle eigenen Grunts gehen ab
    Won,          // Level geschafft (nach dem Abgang)
    Lost,         // kein eigener Grunt mehr am Leben
    SecretLevel,  // eigener Grunt mit dem verlangten Werkzeug/Spielzeug auf dem SecretLevelTrigger: detail = Levelpfad
    Conquered,    // Battlez: Fort erobert, detail = "<Verlierer> <Sieger>" (Teamnummern), grunt_id = Eroberer
    FortAlert,    // Battlez: an enemy is near the fort at (x, y), only for its owner (only_team)
};

// Befehl des Spielers mit Levelzeit (Karte 3262, Speichern). Die Logik läuft in festen Schritten mit eigenem
// Zufallsgenerator; dieselben Befehle zur selben Levelzeit ergeben denselben Zustand. Ein Spielstand ist deshalb Level
// + Befehlsliste, Laden spielt sie nach (Game::apply). Auch die Auswahl zählt: sie lässt Grunts sprechen und zieht
// dabei Zufallszahlen.
struct GameCommand {
    enum class Kind : char {
        Select = 'S',
        SelectRect = 'R',
        ClearSelection = 'C',
        Move = 'M',
        Use = 'U',
        Toy = 'T',
        GiveSlot = 'G',
        DropGrunt = 'D',
        Deselect = 'X',
        Stop = 'Z',
        Shred = 'H',
        Cast = 'W',
        Destruct = 'K',
        Resign = 'Q',  // Battlez: das Team gibt auf (Netzspiel, ein Spieler geht)
        // Changes by a mod (mod_commands.cpp), never accepted from the network
        SetHealth = 'E',
        SetTool = 'L',
        SetToy = 'Y',
        PutItem = 'I'
    };
    uint32_t time_ms = 0;
    Kind kind = Kind::Select;
    int32_t a = 0, b = 0, c = 0, d = 0;
    bool add = false;
    uint8_t team = 0;  // Team, dem der Befehl gehört (Mehrspieler, Karte 3440); die Logik lehnt fremde Gruntz ab
};

struct GameEvent {
    GameEventKind kind = GameEventKind::Sound;
    uint32_t time_ms = 0;
    int32_t grunt_id = 0;
    int32_t x = 0, y = 0;   // Weltpixel
    std::string sound;      // Archivpfad mit Endung, nur gesetzt, wenn die Datei in den Spieldaten liegt
    std::string animation;  // z. B. "AREA1/ANIZ/ROCKBREAK" oder "GRUNTZ/ANIZ/PICKUPS/GAUNTLETZ"
    std::string images;     // z. B. "AREA1/IMAGEZ/ROCKBREAK"
    std::string detail;
    bool on_top = false;  // Animation über den Grunts statt am Boden (Einschlag eines Geschosses)
    int only_team = -1;   // Rückmeldung nur an dieses Team (Antwort auf seine Befehle), -1: für alle
};

// Neue Kachelnummer der Hauptebene an (x, y) in Kacheln. Die Darstellung zeichnet diese Kachel neu.
struct TileChange {
    int32_t x = 0, y = 0;
    int32_t tile = 0;
};

// Gegenstand am Boden verschwindet (aufgehoben) oder erscheint (unter Fels oder Ziegel freigelegt).
struct ObjectChange {
    enum class Kind : uint8_t {
        Removed,
        Added,
        Moved,
        Recolor,
        PlayExtra
    } kind = Kind::Removed;  // Moved: item_id an (x, y); Recolor: wwd_index bekommt color (und image_set, wenn
                             // gesetzt), without wwd_index item_id gets the picture image_set, ani, color in place;
                             // PlayExtra: das Zusatzbild von wwd_index (Warlord auf dem Fort) spielt ani einmal
    int32_t wwd_index = -1;  // Index in WwdLevel::main_plane().objects, -1 für neue Gegenstände
    int32_t item_id = 0;     // eigene Nummer des Gegenstands
    int32_t x = 0, y = 0;    // Weltpixel (Kachelmitte)
    std::string item;        // z. B. "COIN", "GAUNTLETZ"
    std::string
        image_set;  // Archivpfad des Bildersatzes, nur bei Added (z. B. "GAME/IMAGEZ/INGAMEICONZ/POWERUPZ/COIN")
    std::string ani, color;  // Animation (mit .ANI) und Farbe bzw. Lichtfarbe (Pfützen, Wurmlöcher, Fallen)
    int layer = 0;       // 0 am Boden, 1 wie Grunts nach der Höhe sortiert (Fallen, Scheinwerfer), 2 über allem (UFO)
    int only_team = -1;  // nur dieses Team sieht es (Blick des Spions in eine Kiste), -1: alle
};

// Lesbarer Zustand eines Grunts (für Anzeige, Tests und Seitenleiste).
struct GruntInfo {
    int32_t id = 0;
    int team = 0;      // 0 = Spieler in Questz; in Battlez 0 bis 3
    TilePos tile;      // Kachel, auf der der Grunt steht (beim Laufen: Startkachel)
    std::string tool;  // intern: "", "GAUNTLETZ", "WARPSTONEZ1", "TOOBWATER" ...
    std::string toy;
    std::string powerup;  // "", "GHOST", "SUPERSPEED" ... (20 s oder Dauer am Chip, CONVERSION ohne Ende)
    std::string ai;       // leer = Spieler oder ohne KI
    int health = 20;
    int stamina = 20;
    bool alive = true;
    bool busy = false;  // Aktion läuft (Laufen, Werkzeug, Aufheben, Tod ...)
    GruntAction action = GruntAction::Idle;
};

class Game {
public:
    static constexpr int32_t kTileSize = 32;
    static constexpr uint32_t kStepMs = 10;
    // Vorlauf zeitgesteuerter Objekte beim Start vom Ladebildschirm (Karte 3536). Im Original läuft die Levelzeit,
    // während der Bildschirm auf den Klick wartet; die Engine nimmt dafür fest 3 s (docs/entscheidungen.md).
    static constexpr uint32_t kLoadingLeadMs = 3000;

    Game();
    ~Game();
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    // Baut den Levelzustand aus der Hauptebene. data dient nur zum Prüfen von Ton- und Bildpfaden
    // (Ereignisse nennen nur vorhandene Dateien) und muss während load gültig sein. quest_level = Nummer des
    // Questz-Levels (1 bis 32, bestimmt das Warpstein-Teil), 0 = keine. lead_ms: so lange liefen selbstlaufende
    // Brücken und Fallen schon, wenn die Levelzeit bei 0 beginnt (in Battlez ohne Wirkung).
    void load(const GameData& data, const WwdLevel& level, int quest_level = 0, uint32_t lead_ms = 0);
    // Easy Mode des Originals (Gruntz.exe, Registry "Easy Mode", ab Werk aus). Gilt ab dem nächsten load, nie in
    // Battlez.
    void set_easy(bool easy) { easy_ = easy; }
    bool easy() const;  // das geladene Level läuft im Easy Mode

    // Mehrspieler (Karte 3440, docs/module-netz.md). Das lokale Team ist reine Anzeige: Auswahl, Öfen, Maschine,
    // Zeiger, Farben unter dem Fluch und Sieg oder Niederlage in state() gelten für dieses Team. Am Spielablauf ändert
    // es nichts, zwei Spielstände mit verschiedenem lokalem Team bleiben bei denselben Befehlen gleich.
    void set_local_team(int team);
    int local_team() const { return local_team_; }
    // Mit Senke (Netzspiel) verändern die Befehlsfunktionen unten nichts: sie reichen den Befehl an die Senke weiter
    // und melden, ob er nach dem jetzigen Stand etwas täte. Ausgeführt wird er erst mit apply, auf allen Rechnern
    // gleich.
    using CommandSink = std::function<void(const GameCommand&)>;
    void set_command_sink(CommandSink sink) { sink_ = std::move(sink); }
    // Sind Art, Team und Werte eines Befehls in diesem Level überhaupt möglich? Für Befehle aus dem Netz.
    bool valid_command(const GameCommand& c) const;
    // Prüfsumme über den Spielzustand (ohne Ereignisse und alles Lokale), gegen Auseinanderlaufen im Netzspiel.
    uint32_t checksum() const;
    int winner() const;  // Battlez: Team, das übrig ist; -1 offen oder keines
    // Spielt in diesem Level ein Mensch dieses Team? Questz: Team 0. Battlez: ein Platz ohne Computer.
    bool is_human(int team) const;
    // Das lokale Team gibt auf: seine Gruntz sprengen sich, es scheidet aus (nur Battlez).
    bool resign();

    // Eingabe in Weltpixeln der Hauptebene.
    // Auswahl: eigener Grunt auf der Kachel unter (x, y). add = zur Auswahl hinzufügen. true bei Treffer;
    // ohne Treffer bleibt die Auswahl unverändert (der Klick ist dann ein Befehl).
    bool select_at(int32_t x, int32_t y, bool add = false);
    // Alle eigenen Grunts im Rechteck (Weltpixel, Ecken beliebig).
    int select_rect(int32_t x0, int32_t y0, int32_t x1, int32_t y1, bool add = false);
    bool select(int32_t grunt_id, bool add = false);
    // Strg+Linksklick (Hilfe "Hot Keyz"): aus der Auswahl nehmen; Z: die gewählten Gruntz bleiben stehen (Laufbefehl
    // und Angriffsziel verwerfen, ein begonnener Schritt wird beendet); Schredder: Gegenstand der Grunt-Maschine
    // verwerfen.
    bool deselect(int32_t grunt_id);
    bool stop_selection();
    bool discard_slot(int slot);
    void clear_selection();
    std::vector<int32_t> selection() const;

    // Laufbefehl für die Auswahl zur Kachel unter (x, y). false, wenn kein ausgewählter Grunt einen Weg hat.
    bool command_move(int32_t x, int32_t y);
    // Wie command_move, aber mit Werkzeug: der Grunt geht neben die Kachel und wendet sein Werkzeug an
    // (Schaufel gräbt, Gauntletz bricht Fels und Ziegel). Steht ein Gegner dort, greift er an. Passt das
    // Werkzeug nicht, läuft er hin (wie Dizgruntled: Linksklick = useTool, Rechtsklick = nur laufen).
    bool command_use(int32_t x, int32_t y);
    // Spielzeug des einen ausgewählten Grunts (Dizgruntled ToyController): auf einen Gegner -> er spielt damit,
    // auf eine freie Kachel -> Spielzeugkiste, auf den Grunt selbst -> er spielt selbst. false ohne Spielzeug.
    bool command_toy(int32_t x, int32_t y);
    // Zauberstab des einen ausgewählten Grunts: er zaubert dort, wo er steht (Spielhilfe "Magic Wandz": Klick auf das
    // Symbol in den Action Optionz genügt). Ein laufender Schritt wird beendet. false ohne Stab oder ohne Ausdauer.
    bool command_cast();
    // Spielhilfe "Destruct Button" (nur Questz): alle eigenen Gruntz sprengen sich, der König springt von seinem Fort
    // und ertrinkt; danach ist das Level verloren. false in Battlez oder wenn nichts mehr läuft.
    bool command_destruct();

    // "Kann der Grunt an dieser Kachel etwas Besonderes tun?" Danach richten sich Mauszeiger und Linksklick
    // (Spielhilfe "Using the Mouse", "Dynamic Mouse Pointer"). Ändert nichts; Ausdauer und Erreichbarkeit zählen nicht
    // (vermutet). Pointer: ohne Vormerkung (Gauntletz, Schaufel, Goober, Ziegel, Spion auf passender Kachel, sonst nur
    // Gegner). Tool und Toy: über die Action Optionz vorgemerkt.
    enum class Aim : uint8_t { Pointer, Tool, Toy };
    bool can_act(int32_t grunt_id, TilePos p, Aim aim) const;
    int tool_range(int32_t grunt_id) const;  // Reichweite der Fernwaffe in Kacheln, 0 = keine
    bool creation_pad(TilePos p) const;      // eigener Erschaffungspunkt

    // Zeit vorrücken (wird in Schritte zu kStepMs zerlegt, Rest bleibt für den nächsten Aufruf).
    void tick(uint32_t ms);

    // Darstellung
    std::vector<GruntPose> poses() const;
    std::vector<TileChange> take_tile_changes();
    std::vector<ObjectChange> take_object_changes();
    std::vector<GameEvent> take_events();
    GameState state() const;
    LostReason lost_reason() const;      // None unless state() is Lost
    uint32_t lost_dialog_delay() const;  // ms from Lost to the dialog of the defeat
    uint32_t time_ms() const;

    // Zustand
    const TileRules& rules() const;
    int32_t tiles_x() const;
    int32_t tiles_y() const;
    int32_t tile(TilePos p) const;          // -1 außerhalb
    uint64_t traits(TilePos p) const;       // Merkmale der aktuellen Kachel
    std::vector<GruntInfo> grunts() const;  // lebende und sterbende Grunts
    bool grunt(int32_t id, GruntInfo& out) const;
    int32_t grunt_at(TilePos p) const;  // 0 = keiner
    // Eigener Grunt, der gestorben ist (nicht abgegangen); grunts() und grunt() kennen ihn nicht mehr.
    bool fallen(int32_t grunt_id) const;
    // Gegenstände, die gerade am Boden liegen (sichtbar, nicht verdeckt).
    struct Item {
        int32_t id = 0;
        int32_t wwd_index = -1;
        TilePos tile;
        std::string item;
    };
    std::vector<Item> items() const;
    int hidden_items() const;            // noch verdeckt (unter Fels oder Ziegel)
    int coins() const;                   // vom Spieler eingesammelte Münzen
    std::string secret_letters() const;  // eingesammelte Buchstaben (W, A, R, P)
    // Endstatistik (Spielhilfe "Completing a Questz Level or World"). Secretz sind der geheime Schalter und der geheime
    // Teleporter (Spielhilfe "Secretz": je einer pro Level); survivors zählt beim Sieg.
    struct QuestStats {
        int survivors = 0, tools = 0, toys = 0, powerups = 0, secrets = 0, secrets_total = 0;
    };
    QuestStats quest_stats() const;
    // Fehlende Ton- oder Bildpfade, die die Logik nennen wollte (sollte 0 sein).
    size_t missing_assets() const;

    // Wegsuche wie für einen Laufbefehl: Kacheln ab der nächsten bis zum Ziel (oder bis neben das Ziel bei
    // use_tool), leer, wenn es keinen Weg gibt oder der Grunt schon da ist.
    std::vector<TilePos> find_path(int32_t grunt_id, TilePos to, bool use_tool = false) const;

    // Hilfen für Tests und Schummeltasten.
    void set_tile(TilePos p, int32_t tile);  // wie ein Auslöser: Grunt darauf prüft Tod
    bool give_tool(int32_t grunt_id, const std::string& tool);
    bool set_health(int32_t grunt_id, int health);  // 0 bis 20, für Tests (Anzeige der Seitenleiste)
    bool give_toy(int32_t grunt_id, const std::string& toy, int spell = 0);  // für Tests und Werkzeuge
    // Changes a mod makes (docs/modding.md, mod_commands.cpp): like the helpers above, but checked and logged as
    // commands. Health 1 to 20; tool "" takes it away; item names as in game/items.h, without the warpstone.
    bool mod_set_health(int32_t grunt_id, int health);
    bool mod_set_tool(int32_t grunt_id, const std::string& tool);
    bool mod_set_toy(int32_t grunt_id, const std::string& toy, int spell = 0);
    bool mod_put_item(TilePos p, const std::string& item);
    // Grunt-Maschine (Dizgruntled TeamController): 12 Plätze, Reihe 0 Werkzeuge, 1 Spielzeuge, 2 Rest; ein Megaphon
    // füllt den nächsten Gegenstand nach 1000 ms ein. give_slot gibt ihn einem ruhenden eigenen Grunt.
    // Alle Befehle seit dem Start (bzw. seit dem wiederhergestellten Zustand) und einen davon ausführen.
    const std::vector<GameCommand>& commands() const;
    void apply(const GameCommand& c);
    std::vector<std::string> machine_slots() const;  // des lokalen Teams, ebenso die beiden folgenden
    uint32_t machine_slot_time(int slot) const;      // Levelzeit, zu der der Platz gefüllt wurde
    std::string next_megaphone_item() const;         // kommt mit dem nächsten Megaphon, "" wenn keiner mehr
    int goo(int team = -1) const;  // Pfützen im Brunnen, 4 = voll (beim Kochen auch mehr), -1: lokales Team
    // Fünf Öfen je Team; ein voller Brunnen backt im ersten freien (Gruntz.exe 1.01, FUN_005055b0 und FUN_00505840,
    // derselbe Weg in Questz und Battlez).
    static constexpr int kOvens = 5;
    bool oven(int index, int team = -1) const;  // Ofen 0 bis 4 hat einen gekochten Grunt
    bool give_slot(int slot, int32_t grunt_id);
    // Grunt-Pfützen am Boden (beim Glibber-Tod entstanden oder aus dem Level), Goober saugt sie auf; vier Pfützen
    // kochen in 5 s einen Grunt (Dizgruntled ToolController.cookGrunt). cooked_grunts zählt die fertigen des Teams,
    // drop_cooked_grunt setzt einen davon auf den eigenen Erschaffungspunkt p (Nummer des neuen Grunts, 0 = nicht
    // möglich), und zwar den aus Ofen oven, sonst den ersten vollen. In der Seitenleiste zieht der Spieler ihn dorthin.
    std::vector<TilePos> puddles() const;
    // Rollende Kugeln (Kachel, Richtung, ms je Kachel), für die Karten des Wegsuchers (tools/route).
    struct BallInfo {
        TilePos tile;
        int dx = 0, dy = 0, rate = 0;
    };
    std::vector<BallInfo> rolling_balls() const;
    int cooked_grunts(int team = -1) const;
    int32_t drop_cooked_grunt(TilePos p, int oven = -1);
    // Grunt auf eine freie Kachel setzen. arrive = false: ohne Prüfung der Kachel; true: wie angekommen
    // (Gegenstand aufheben, Schalter, Tod), etwa nach einem Teleporter.
    bool place_grunt(int32_t grunt_id, TilePos p, bool arrive = false);

    // Battlez (Karte 3406, docs/module-battlez.md): vier Teams, jeder Platz Mensch (difficulty -1), Computer (0 leicht,
    // 1 normal, 2 schwer) oder nicht im Spiel; im Einzelspiel ist nur Platz 0 Mensch. Die Partie endet, wenn kein
    // Mensch oder höchstens ein Team übrig ist. start_battle setzt die Plätze und stellt je eigenem
    // Erschaffungspunkt einen Grunt hin; ohne den Aufruf bleibt eine Battlez-Karte leer.
    struct BattleSetup {
        bool active[4] = {true, true, true, true};
        int difficulty[4] = {-1, 1, 1, 1};
        int max_gruntz[4] = {8, 8, 8, 8};
    };
    struct BattleTeamInfo {
        bool in_game = false, defeated = false;
        int difficulty = -1;
        int grunts = 0, max_gruntz = 8;
        int well = 0;                                                                       // Goo im Brunnen 0 bis 100
        int forts = 0, kills = 0, made = 0, tools = 0, toys = 0, powerups = 0, curses = 0;  // Statistik der Booty-Seite
    };
    // Zeitlimit (Stoppuhr): set_time_limit(0) schaltet es aus; der Gegenstand STOPWATCH addiert 60 s. time_left_ms ist
    // 0 ohne Limit. Bei Ablauf sterben die eigenen Gruntz.
    void set_time_limit(uint32_t ms);
    uint32_t time_left_ms() const;
    // Gegenstand auf den Boden legen (Tests, Schummeltasten), wirkt wie jeder andere beim Draufgehen.
    bool drop_item(TilePos p, const std::string& item);
    enum Curse { BlackScreen = 0, MiniCam = 1, RandomColorz = 2, ScreenShake = 3 };
    bool is_battle() const;
    void start_battle(const BattleSetup& setup);
    BattleTeamInfo battle_team(int team) const;
    int fort_owner(int group) const;                 // wem das Fort der Gruppe gehört (nach Eroberung der Sieger)
    int curse_remaining(int team, int curse) const;  // Millisekunden, 0 = nicht verflucht
    void give_curse(int team, int curse, uint32_t ms = 30000);  // für Tests: Fluch auf ein Team legen

    // Ganzer Spielzustand als Kopie (Kontrollpunkt, Dizgruntled saveLevel am CheckpointFlag) und zurück.
    struct Impl;
    std::shared_ptr<const Impl> snapshot() const;
    void restore(const std::shared_ptr<const Impl>& s);

    // Impl: defined in game/game_impl.h, private to engine/game/ (declared public for the helper functions there)

private:
    // Anfang jeder Befehlsfunktion: true = ausführen (und ins Protokoll), false = an die Senke gegeben.
    bool begin_command(GameCommand::Kind kind, int32_t a = 0, int32_t b = 0, int32_t c = 0, int32_t d = 0,
                       bool add = false);
    void apply_mod_command(const GameCommand& c);

    std::unique_ptr<Impl> impl_;
    CommandSink sink_;
    int local_team_ = 0;
    bool easy_ = false;
    bool applying_ = false;  // apply läuft: Team aus dem Befehl, nie an die Senke
};

// Kachel unter Weltpixeln.
inline TilePos tile_at(int32_t x, int32_t y) {
    const auto tile = [](int32_t v) { return v >= 0 ? v / Game::kTileSize : -1 - (-1 - v) / Game::kTileSize; };
    return TilePos{tile(x), tile(y)};
}
// Mitte einer Kachel in Weltpixeln (Dizgruntled math.ts coordToPosition).
inline int32_t tile_center(int32_t t) {
    return t * Game::kTileSize + Game::kTileSize / 2;
}

}  // namespace gruntz
