#pragma once

// Proof of who a player is. The service where players log in and the game servers share a key, which no player has:
//
//   service:  Array<u8> bytes = sealToken(key, {.player = 17, .expires = now + 60, .name = "Ada"});     // to the player, over https
//   player:   host.connect(server, bytes, &serverKey);
//   server:   host.onJoin = [&](JoinRequest& r) { Token t; return openToken(key, r.data, now, t) && !isHere(t.player); };
//
// A token works until it expires. The server should let each player in only once, as above.

#include <Nothonics/Network/Crypto.h>

namespace nt::network {

struct Token {
    u64 player = 0;
    i64 expires = 0; // seconds since 1970
    String name;     // up to 100 bytes
    Array<u8> data;  // anything else, up to 600 bytes
};

Array<u8> sealToken(const Key& key, const Token& token);
bool openToken(const Key& key, Span<const u8> bytes, i64 now, Token& token);

} // namespace nt::network
