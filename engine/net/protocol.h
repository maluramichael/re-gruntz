#pragma once
// Nachrichten des Mehrspielers (docs/module-netz.md). Alles kommt von einem Gegenüber, dem man nicht trauen darf:
// decode prüft jede Länge, Anzahl, Art, Teamnummer und Zeichenkette und gibt bei jedem Verstoß false zurück, ohne zu
// werfen. Zahlen stehen little-endian, Zeichenketten als Längenbyte und druckbares ASCII.
#include <cstdint>
#include <string>
#include <vector>

#include "net/link.h"

namespace gruntz::net {

constexpr uint32_t kMagic = 0x315A4752;  // "RGZ1"
// 2: Schrittzeit (Karte 3537) und Fallenpause (Karte 3536) wie in der Exe. Bei jeder Änderung der Spielregeln
// hochzählen, sonst läuft der Stand auseinander.
// 3: Ping and Pong for the latency of the performance display (GRU-7137).
// 4: A full goo well of every team cooks as soon as an oven is free, not only team 0 (GRU-7606).
// 5: Lobby carries size and hash of the map, players answer with MapCheck (GRU-7629).
// 6: Chat (GRU-7631).
constexpr uint16_t kProtocolVersion = 6;
constexpr int kSeats = 4;
constexpr size_t kMaxName = 16;
constexpr size_t kMaxMapPath = 80;
constexpr size_t kMaxChat = 80;  // as in the level of the original (Gruntz.exe 1.01, 0x00421d70)
constexpr size_t kMaxCommandsPerMessage = 128;

// Befehl eines Spielers. Das Modul kennt die Bedeutung nicht; die Werte prüft das Spiel (Simulation::valid).
struct NetCommand {
    uint8_t team = 0;
    uint8_t kind = 0;
    bool add = false;
    int32_t a = 0, b = 0, c = 0, d = 0;
};

enum class SeatKind : uint8_t { None, Open, Human, Easy, Normal, Hard };

struct Seat {
    SeatKind kind = SeatKind::Open;
    std::string name;  // nur bei Human
};

// Stand vor der Partie; Platz i ist Team i, Platz 0 der Host.
struct LobbyInfo {
    std::string map;
    uint8_t max_gruntz = 8;
    Seat seats[kSeats];
    uint32_t map_size = 0, map_hash = 0;  // of the host's file, the own one has to be the same
};

// Warum eine Verbindung oder die Partie endet.
enum class Reason : uint8_t {
    None,
    Left,           // selbst gegangen
    ConnectFailed,  // Verbindung kam nicht zustande
    Lost,           // Verbindung abgerissen
    HostLeft,
    Full,
    InGame,  // die Partie läuft schon
    Version,
    Kicked,
    Map,  // eigene Karte weicht ab oder fehlt
    Desync,
    Protocol,  // unsinnige Daten
    Timeout,
    Count
};

enum class MessageType : uint8_t {
    Hello = 1,  // Mitspieler: Version, Name
    Welcome,    // Host: eigener Platz
    Lobby,      // Host: Plätze, Karte mit Größe und Prüfsumme
    Start,      // Host: wie Lobby, jetzt geht es los
    Ready,      // Mitspieler: Level geladen, Prüfsumme des Anfangs
    Input,      // Mitspieler: neue Befehle
    Turn,       // Host: Nummer und alle Befehle dieses Zugs
    Ack,        // Mitspieler: Zug ausgeführt, Prüfsumme danach
    Desync,     // Host: Stände weichen ab (Zug)
    Left,       // Host: ein Platz ist gegangen
    Bye,        // beide: Ende mit Grund
    Ping,       // both: the sender's clock, for the round trip
    Pong,       // both: the stamp of a Ping, sent back at once
    MapCheck,   // player: does the own map have this size and hash?
    Chat,       // both: a line of a player; the host passes it on and sets the seat
    Count
};

struct Message {
    MessageType type = MessageType::Bye;
    uint16_t version = kProtocolVersion;
    std::string name;
    uint8_t seat = 0;
    LobbyInfo lobby;
    uint32_t turn = 0;
    uint32_t sum = 0;
    uint32_t stamp = 0;    // Ping, Pong
    bool has_map = false;  // MapCheck, about lobby.map_size and lobby.map_hash
    std::string text;      // Chat
    Reason reason = Reason::None;
    std::vector<NetCommand> commands;
};

Bytes encode(const Message& m);
bool decode(const Bytes& bytes, Message& m);

// Nur druckbares ASCII, höchstens kMaxName Zeichen, nie leer (dann fallback).
std::string clean_name(const std::string& name, const std::string& fallback);

// A chat line: printable ASCII, at most kMaxChat characters, no spaces at the ends. May be empty.
std::string clean_chat(const std::string& text);

// FNV-1a, für den Vergleich der Kartendateien.
uint32_t hash_bytes(const uint8_t* data, size_t size);

}  // namespace gruntz::net
