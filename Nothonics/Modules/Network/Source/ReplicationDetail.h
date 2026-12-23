#pragma once

#include <Nothonics/Network/Replication.h>

namespace nt::network {

constexpr u32 kMessages = 256;       // that are remembered for each player
constexpr u32 kMessageBytes = 1000;  // so that each is one packet
constexpr u32 kLateBy = 6;           // so much newer ones have arrived: this one is lost
constexpr u32 kMostInputs = 64;      // that wait for their step
constexpr u32 kMostFrames = 128;      // of a client, that wait for the server
constexpr f64 kKeyframeSeconds = 5.0;
constexpr u32 kReplayMagic = 0x5052544E; // "NTRP"
enum RecordKind : u8 { kChanges, kEverything, kEvent };

namespace detail {
void append(BitWriter& s, const Bits& bits);
void take(BitWriter& s, Bits& out);
void take(BitReader from, u32 count, Bits& out); // the next ones, without moving the reader
} // namespace detail

inline ReplicatedTypes copyOf(const ReplicatedTypes& types) { return types.copy(); }

} // namespace nt::network
