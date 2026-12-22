#include <Nothonics/Core/Guid.h>

namespace nt {

namespace {
// The bits that say which kind of GUID it is.
Guid marked(u64 high, u64 low, u64 version) {
    return {(high & ~0xF000ull) | (version << 12), (low & 0x3FFFFFFFFFFFFFFFull) | 0x8000000000000000ull};
}
} // namespace

Guid Guid::create() {
    u64 bits[2];
    secureRandomBytes(bits, sizeof(bits));
    return marked(bits[0], bits[1], 4);
}

Guid Guid::fromName(StringView name, Guid space) {
    const u64 high = hash64(name.data(), name.size(), hashCombine(space.high, space.low));
    const u64 low = hash64(name.data(), name.size(), hashCombine(space.low ^ 0x4E6F74686F6E6963ull, space.high));
    return marked(high, low, 8);
}

Guid Guid::fromName(StringView name) { return fromName(name, Guid{}); }

bool Guid::parse(StringView text, Guid& guid) {
    if (text.size() == kTextSize + 2 && text.front() == '{' && text.back() == '}') text = text.substr(1, kTextSize);
    const bool dashes = text.size() == kTextSize;
    if (!dashes && text.size() != 32) return false;
    u64 parts[2] = {};
    u32 digits = 0;
    for (usize i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (dashes && (i == 8 || i == 13 || i == 18 || i == 23)) {
            if (c != '-') return false;
            continue;
        }
        const u32 digit = c >= '0' && c <= '9'   ? static_cast<u32>(c - '0')
                          : c >= 'a' && c <= 'f' ? static_cast<u32>(c - 'a') + 10
                          : c >= 'A' && c <= 'F' ? static_cast<u32>(c - 'A') + 10
                                                 : 16;
        if (digit == 16) return false;
        parts[digits / 16] = (parts[digits / 16] << 4) | digit;
        ++digits;
    }
    guid = {parts[0], parts[1]};
    return true;
}

void Guid::print(char (&text)[kTextSize + 1]) const {
    u32 at = 0;
    for (u32 digit = 0; digit < 32; ++digit) {
        if (digit == 8 || digit == 12 || digit == 16 || digit == 20) text[at++] = '-';
        const u64 part = digit < 16 ? high : low;
        text[at++] = "0123456789abcdef"[(part >> (60 - 4 * (digit % 16))) & 15];
    }
    text[at] = '\0';
}

} // namespace nt
