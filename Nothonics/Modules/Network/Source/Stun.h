#pragma once

// STUN (RFC 5389) with what ICE adds (RFC 8445): the question whether a way between two addresses works. Not in browsers

#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/Socket.h>

#include "Wire.h"

namespace nt::network {

struct Stun {
    enum Kind : u32 { Request = 0x0001, Success = 0x0101, Error = 0x0111 };
    u32 kind = 0;
    u8 id[12] = {};
    String user;                  // "theirs:ours" of a request
    platform::NetAddress address; // that a success tells
    bool chosen = false;          // the way that is to be used
    Array<u8> toProve;            // what the proof is for
    u8 proof[20] = {};
    bool hasProof = false;

    // False: it is something else, or damaged
    static bool looksLikeIt(Span<const u8> packet);
    static bool read(Span<const u8> packet, Stun& out);
    bool provenBy(StringView password) const;
};
// Requests of the side that decides which way is used
void writeStunRequest(const u8 (&id)[12], StringView user, StringView password, u64 tieBreak, Array<u8>& out);
void writeStunSuccess(const u8 (&id)[12], const platform::NetAddress& address, StringView password, Array<u8>& out);

} // namespace nt::network
