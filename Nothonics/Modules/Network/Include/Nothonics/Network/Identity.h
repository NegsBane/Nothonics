#pragma once

// How a server shows browsers that it is the one that a page was told about: a key, and a certificate that it has signed
// itself. Browsers accept it without an authority when the page knows its hash.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/Secure.h>

namespace nt::network {

struct Identity {
    platform::SigningKey key;
    Array<u8> certificate; // X.509
    u8 hash[32] = {};      // SHA-256 of the certificate
    f64 until = 0.0;       // seconds since 1970

    // Browsers take those for at most 14 days. A server that runs for longer needs a new one in time. Not in browsers
    bool create(f64 days = 13.0);
    String hashText() const; // 64 digits from 0 to f
};
bool parseHash(StringView text, u8 (&hash)[32]);

} // namespace nt::network
