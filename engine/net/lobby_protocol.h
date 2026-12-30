#pragma once
// The lobby protocol of this game (docs/module-netz.md): how host and player talk to the lobby server (lobby_server/).
// An own protocol, not compatible with the online service of the original, which is switched off. Packets and code are
// re/lobby_protocol.h of anvil; here is only what belongs to this game, and the functions without the ProtocolSpec.
// Released programs speak these packets, tests/test_lobby.cpp pins their bytes (lobby_golden_bytes).
#include <cstdint>
#include <string>
#include <vector>

#include "net/wire.h"
#include "re/lobby_protocol.h"

namespace gruntz::net {

constexpr uint16_t kLobbyVersion = 1;
constexpr uint16_t kDefaultLobbyPort = 26201;
constexpr uint8_t kModeBattlez = 1;  // SessionInfo::mode, so far the only kind of network game

// Without the later fields (session_state): released programs and servers do not know them.
inline constexpr re::lobby::ProtocolSpec kSpec{{'G', 'Z', 'L', 'B'}, kLobbyVersion, kDefaultLobbyPort, "Gruntz", false};

using re::lobby::kListPageSize;
using re::lobby::kListRequestBytes;
using re::lobby::kLobbyHeaderSize;
using re::lobby::kMaxDatagram;
using re::lobby::kMaxSessionNameBytes;

using re::lobby::AddressMsg;
using re::lobby::ListingEntry;
using re::lobby::ListingMsg;
using re::lobby::LobbyHeader;
using re::lobby::LobbyMsg;
using re::lobby::LobbyRefuse;
using re::lobby::RegisteredMsg;
using re::lobby::SessionInfo;  // game_version: pack_game_version (net/lobby_client.h)

using re::lobby::decode_address_msg;
using re::lobby::lobby_msg_name;
using re::lobby::lobby_refuse_text;

// Names are shown without any further check.
inline std::string clean_session_name(const std::string& raw) {
    return re::net::clean_name(raw, kMaxSessionNameBytes);
}

inline bool is_lobby_packet(const uint8_t* data, size_t size) {
    return re::lobby::is_lobby_packet(kSpec, data, size);
}
inline bool read_lobby_header(ByteReader& reader, LobbyHeader* header, uint16_t* version = nullptr) {
    return re::lobby::read_lobby_header(kSpec, reader, header, version);
}

inline std::vector<uint8_t> encode_register(uint32_t nonce, const SessionInfo& info) {
    return re::lobby::encode_register(kSpec, nonce, info);
}
inline bool decode_register(ByteReader& reader, SessionInfo* info) {
    return re::lobby::decode_register(kSpec, reader, info);
}
inline std::vector<uint8_t> encode_registered(uint32_t nonce, const RegisteredMsg& msg) {
    return re::lobby::encode_registered(kSpec, nonce, msg);
}
inline bool decode_registered(ByteReader& reader, RegisteredMsg* msg) {
    return re::lobby::decode_registered(kSpec, reader, msg);
}
inline std::vector<uint8_t> encode_unregister(uint32_t nonce, uint64_t key) {
    return re::lobby::encode_unregister(kSpec, nonce, key);
}
inline std::vector<uint8_t> encode_list(uint32_t nonce, uint16_t page) {
    return re::lobby::encode_list(kSpec, nonce, page);
}
inline std::vector<uint8_t> encode_listing(uint32_t nonce, const ListingMsg& msg) {
    return re::lobby::encode_listing(kSpec, nonce, msg);
}
inline bool decode_listing(ByteReader& reader, ListingMsg* msg) {
    return re::lobby::decode_listing(kSpec, reader, msg);
}
inline std::vector<uint8_t> encode_join(uint32_t nonce, uint32_t id) {
    return re::lobby::encode_join(kSpec, nonce, id);
}
inline std::vector<uint8_t> encode_address_msg(LobbyMsg type, uint32_t nonce, const AddressMsg& msg) {
    return re::lobby::encode_address_msg(kSpec, type, nonce, msg);
}
inline std::vector<uint8_t> encode_refused(uint32_t nonce, LobbyRefuse reason) {
    return re::lobby::encode_refused(kSpec, nonce, reason);
}

}  // namespace gruntz::net
