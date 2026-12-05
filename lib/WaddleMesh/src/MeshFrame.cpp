#include "MeshFrame.h"

#include <cstring>

#include "MeshPacket.h"

namespace mesh::frame {

namespace {

uint32_t fnv1a(const uint8_t* data, const size_t len, uint32_t h = 2166136261u) {
  for (size_t i = 0; i < len; i++) {
    h ^= data[i];
    h *= 16777619u;
  }
  return h;
}

// Not 0 (Meshtastic ignores it) and not the broadcast address.
uint32_t usable(const uint32_t v) { return v == 0 || v == 0xFFFFFFFFu ? 0x57414444u : v; }

}  // namespace

size_t wrap(const uint8_t* packet, const size_t len, uint8_t* out) {
  Header h;
  if (len > MAX_PACKET || !readHeader(packet, len, h)) return 0;
  // The header without the hops left, which each relay lowers: the same for
  // every copy, and different for each piece of a long message.
  uint8_t fixed[HEADER_SIZE];
  memcpy(fixed, packet, HEADER_SIZE);
  fixed[3] &= 0x10;
  const uint8_t who[3] = {fixed[0], fixed[2], fixed[4]};  // magic, network, sender
  const uint32_t from = usable(fnv1a(who, sizeof(who)));
  const uint32_t id = usable(fnv1a(fixed, sizeof(fixed)));
  put32(out, 0xFFFFFFFFu);
  put32(out + 4, from);
  put32(out + 8, id);
  out[12] = uint8_t(HOPS | (HOPS << 5));
  out[13] = CHANNEL;
  out[14] = 0;                    // no next-hop preference: flooded
  out[15] = uint8_t(from & 0xFF);  // relay node: the last byte of from
  memcpy(out + SIZE, packet, len);
  return len + SIZE;
}

bool unwrap(const uint8_t* frame, const size_t len, const uint8_t*& packet, size_t& packetLen) {
  if (len <= SIZE || frame[13] != CHANNEL) return false;
  packet = frame + SIZE;
  packetLen = len - SIZE;
  Header h;
  return readHeader(packet, packetLen, h);
}

}  // namespace mesh::frame
