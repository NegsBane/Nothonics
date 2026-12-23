#pragma once

// The cryptography of web standards (TLS, DTLS, QUIC), done by the system. For games, and between programs of the same game,
// Network/Crypto.h is simpler. Browsers do all of this themselves: there, everything here fails.

#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/Types.h>

namespace nt::platform {

bool sha256(Span<const u8> data, u8 (&out)[32]);
bool hmacSha256(Span<const u8> key, Span<const u8> data, u8 (&out)[32]);
bool hmacSha1(Span<const u8> key, Span<const u8> data, u8 (&out)[20]); // old standards still ask for it

// AES with a key of 128 bits
class Aes128 {
public:
    Aes128() = default;
    ~Aes128() { clear(); }
    Aes128(Aes128&& other) noexcept;
    Aes128& operator=(Aes128&& other) noexcept;

    bool set(Span<const u8> key); // 16 bytes
    void clear();
    bool isSet() const { return m_gcm != nullptr; }
    // GCM, in place. `also` stays readable, but cannot be changed without notice. Never use a nonce twice.
    bool seal(const u8 (&nonce)[12], Span<const u8> also, Span<u8> data, u8* tag) const;       // makes 16 bytes of tag
    bool open(const u8 (&nonce)[12], Span<const u8> also, Span<u8> data, const u8* tag) const; // false: it is not what was sealed
    bool block(const u8* in, u8 (&out)[16]) const;                                             // one block, alone

private:
    [[maybe_unused]] void* m_gcm = nullptr;
    [[maybe_unused]] void* m_ecb = nullptr;
};

// ECDSA with the curve P-256
class SigningKey {
public:
    SigningKey() = default;
    ~SigningKey();
    SigningKey(SigningKey&& other) noexcept;
    SigningKey& operator=(SigningKey&& other) noexcept;

    bool create(); // a new one
    bool isSet() const { return m_key != nullptr; }
    const u8 (&open() const)[64] { return m_open; }            // the public half: x, y
    bool sign(const u8 (&hash)[32], u8 (&signature)[64]) const; // r, s

private:
    void* m_key = nullptr;
    u8 m_open[64] = {};
};
bool verifySignature(const u8 (&open)[64], const u8 (&hash)[32], const u8 (&signature)[64]);

} // namespace nt::platform
