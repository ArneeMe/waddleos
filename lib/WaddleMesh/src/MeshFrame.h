#pragma once

// Waddle packets on the air inside a Meshtastic frame, so the many Meshtastic
// nodes around carry them further. Meshtastic's LongFast settings (869.525 MHz,
// 250 kHz, SF11, CR 4/5, sync word 0x2B) and its 16-byte header go in front of
// our own packet, which stays as it is (encrypted). A Meshtastic node in the
// default rebroadcast mode relays a packet it cannot decrypt, as long as its
// hop limit is above 0 and its id is not 0 (meshtastic/firmware
// src/mesh/NextHopRouter.cpp perhapsRebroadcast); it skips a (from, id) it has
// seen before (PacketHistory.cpp). So "from" and "id" come from our packet's
// header (without the hops left): every copy of a packet, from any of our units, has the
// same pair, and the Meshtastic mesh carries it once.
//
// Meshtastic header (src/mesh/RadioInterface.h, PacketHeader, little-endian):
//   to u32 (0xFFFFFFFF: everyone), from u32, id u32,
//   flags u8 (hop limit bits 0-2, want ack 0x08, via MQTT 0x10, hop start bits 5-7),
//   channel u8 (a hash; ours matches no Meshtastic channel), next hop u8, relay node u8.

#include <cstddef>
#include <cstdint>

namespace mesh::frame {

constexpr size_t SIZE = 16;
// The channel hash byte of our frames. Not 0 (Meshtastic treats channel 0 as
// direct messages) and not 8 (the public LongFast channel).
constexpr uint8_t CHANNEL = 0x57;
// Meshtastic's default hop limit (HOP_RELIABLE); its nodes cap it at 7.
constexpr uint8_t HOPS = 3;

// packet (one of ours) behind a Meshtastic header into out (len + SIZE bytes).
// Returns the bytes written, or 0 when packet is not one of ours.
size_t wrap(const uint8_t* packet, size_t len, uint8_t* out);
// Our packet inside a received frame, or false for anything else (Meshtastic's
// own traffic, other LoRa).
bool unwrap(const uint8_t* frame, size_t len, const uint8_t*& packet, size_t& packetLen);

}  // namespace mesh::frame
