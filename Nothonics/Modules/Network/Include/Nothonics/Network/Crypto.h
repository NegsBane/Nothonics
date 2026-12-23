#pragma once

// What connections are protected with: X25519 for keys, ChaCha20-Poly1305 for packets, BLAKE2s for hashes. All of it takes
// the same time whatever the secrets are.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>

namespace nt::network {

struct Key {
    u8 bytes[32] = {};

    static Key random();
    // 64 digits from 0 to f, for settings and command lines
    static bool parse(StringView text, Key& out);
    String text() const;
    bool isZero() const;
};
// In constant time
bool operator==(const Key& a, const Key& b);

// Whoever has the public key can encrypt for, and recognize, the one that has the secret one.
struct KeyPair {
    Key secret, open;
    static KeyPair random();
    static KeyPair of(const Key& secret);
};
// The same for both sides: agree(a.secret, b.open) and agree(b.secret, a.open). False: `open` is no good key.
bool agree(const Key& secret, const Key& open, Key& shared);

// BLAKE2s
class KeyedHash {
public:
    explicit KeyedHash(Span<const u8> key = {}); // with a key: a proof that whoever made it has the key
    KeyedHash& add(Span<const u8> data);
    KeyedHash& add(StringView text) { return add(Span<const u8>(reinterpret_cast<const u8*>(text.data()), text.size())); }
    KeyedHash& add(u64 value);
    KeyedHash& add(const Key& key) { return add(Span<const u8>(key.bytes)); }
    Key finish();

private:
    void block(bool last);
    u32 m_state[8];
    u64 m_total = 0;
    u8 m_buffer[64];
    u32 m_used = 0;
};

inline constexpr u32 kSealSize = 16;

// Encrypts `data` in place, and makes a seal for it and `also`, which stays readable. Never use a nonce twice with one key.
void seal(const Key& key, u64 nonce, Span<const u8> also, Span<u8> data, u8* seal);
// False: it is not what was sealed. `data` is unusable then.
bool open(const Key& key, u64 nonce, Span<const u8> also, Span<u8> data, const u8* seal);

// With a random nonce in front, for things that are kept or passed on. 40 bytes longer
Array<u8> sealBox(const Key& key, Span<const u8> data);
bool openBox(const Key& key, Span<const u8> box, Array<u8>& data);

// ChaCha20 with a nonce of 24 bytes for sealBox, and the parts, for tests
void chachaBlock(const Key& key, u32 counter, const u8 (&nonce)[12], u8 (&out)[64]);
void sealWith(const Key& key, const u8 (&nonce)[12], Span<const u8> also, Span<u8> data, u8* seal);

} // namespace nt::network
