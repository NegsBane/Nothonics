#include <Nothonics/Platform/Secure.h>

// Browsers do this themselves, below their WebTransport and RTCPeerConnection.
namespace nt::platform {

bool sha256(Span<const u8>, u8 (&)[32]) { return false; }
bool hmacSha256(Span<const u8>, Span<const u8>, u8 (&)[32]) { return false; }
bool hmacSha1(Span<const u8>, Span<const u8>, u8 (&)[20]) { return false; }

Aes128::Aes128(Aes128&&) noexcept {}
Aes128& Aes128::operator=(Aes128&&) noexcept { return *this; }
void Aes128::clear() {}
bool Aes128::set(Span<const u8>) { return false; }
bool Aes128::seal(const u8 (&)[12], Span<const u8>, Span<u8>, u8*) const { return false; }
bool Aes128::open(const u8 (&)[12], Span<const u8>, Span<u8>, const u8*) const { return false; }
bool Aes128::block(const u8*, u8 (&)[16]) const { return false; }

SigningKey::~SigningKey() = default;
SigningKey::SigningKey(SigningKey&&) noexcept {}
SigningKey& SigningKey::operator=(SigningKey&&) noexcept { return *this; }
bool SigningKey::create() { return false; }
bool SigningKey::sign(const u8 (&)[32], u8 (&)[64]) const { return false; }
bool verifySignature(const u8 (&)[64], const u8 (&)[32], const u8 (&)[64]) { return false; }

} // namespace nt::platform
