#include <Nothonics/Core/Guid.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Simd.h>
#include <Nothonics/Network/Crypto.h>

namespace nt::network {
namespace {

u32 load32(const u8* p) { return static_cast<u32>(p[0]) | static_cast<u32>(p[1]) << 8 | static_cast<u32>(p[2]) << 16 | static_cast<u32>(p[3]) << 24; }
void store32(u8* p, u32 v) {
    for (u32 i = 0; i < 4; ++i) p[i] = static_cast<u8>(v >> (i * 8));
}
u32 left(u32 v, u32 by) { return v << by | v >> (32 - by); }
u32 right(u32 v, u32 by) { return v >> by | v << (32 - by); }

bool same(const u8* a, const u8* b, u32 size) { // looks at all of it
    u32 different = 0;
    for (u32 i = 0; i < size; ++i) different |= a[i] ^ b[i];
    return different == 0;
}

} // namespace

// --- Keys ---------------------------------------------------------------------------------------------------------------------

Key Key::random() {
    Key key;
    secureRandomBytes(key.bytes, sizeof(key.bytes));
    return key;
}

bool Key::parse(StringView text, Key& out) {
    if (text.size() != 64) return false;
    Key key;
    for (u32 i = 0; i < 64; ++i) {
        const char c = text[i];
        const i32 digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0) return false;
        key.bytes[i / 2] = static_cast<u8>(key.bytes[i / 2] << 4 | digit);
    }
    out = key;
    return true;
}

String Key::text() const {
    String out;
    for (const u8 b : bytes) out.appendFormat("%02x", b);
    return out;
}

bool Key::isZero() const { return *this == Key{}; }
bool operator==(const Key& a, const Key& b) { return same(a.bytes, b.bytes, 32); }

// --- X25519 (RFC 7748) --------------------------------------------------------------------------------------------------------
// After TweetNaCl, which is in the public domain

namespace {

// A number modulo 2^255 - 19, in 16 parts of 16 bits that can be larger, or negative, for a while
struct Field {
    i64 v[16] = {};
};

void carry(Field& f) {
    for (u32 round = 0; round < 1; ++round) {
        for (u32 i = 0; i < 16; ++i) {
            const i64 over = f.v[i] >> 16;
            f.v[i] -= over * 65536;
            if (i < 15) f.v[i + 1] += over;
            else f.v[0] += over * 38; // 2^256 is 38
        }
    }
}
void swapIf(Field& a, Field& b, i64 which) { // 1: yes
    const i64 mask = -which;
    for (u32 i = 0; i < 16; ++i) {
        const i64 t = mask & (a.v[i] ^ b.v[i]);
        a.v[i] ^= t;
        b.v[i] ^= t;
    }
}
Field operator+(const Field& a, const Field& b) {
    Field r;
    for (u32 i = 0; i < 16; ++i) r.v[i] = a.v[i] + b.v[i];
    return r;
}
Field operator-(const Field& a, const Field& b) {
    Field r;
    for (u32 i = 0; i < 16; ++i) r.v[i] = a.v[i] - b.v[i];
    return r;
}
Field operator*(const Field& a, const Field& b) {
    i64 t[31] = {};
    for (u32 i = 0; i < 16; ++i) {
        for (u32 k = 0; k < 16; ++k) t[i + k] += a.v[i] * b.v[k];
    }
    for (u32 i = 0; i < 15; ++i) t[i] += 38 * t[i + 16];
    Field r;
    for (u32 i = 0; i < 16; ++i) r.v[i] = t[i];
    carry(r);
    carry(r);
    return r;
}
Field inverse(const Field& a) { // a^(p - 2)
    Field r = a;
    for (i32 i = 253; i >= 0; --i) {
        r = r * r;
        if (i != 2 && i != 4) r = r * a;
    }
    return r;
}
Field unpack(const Key& k) {
    Field f;
    for (u32 i = 0; i < 16; ++i) f.v[i] = k.bytes[i * 2] | static_cast<i64>(k.bytes[i * 2 + 1]) << 8;
    f.v[15] &= 0x7FFF;
    return f;
}
Key pack(Field f) {
    carry(f);
    carry(f);
    carry(f);
    for (u32 round = 0; round < 2; ++round) { // less p, if it is not less than that
        Field m;
        m.v[0] = f.v[0] - 0xFFED;
        for (u32 i = 1; i < 15; ++i) {
            m.v[i] = f.v[i] - 0xFFFF - (m.v[i - 1] >> 16 & 1);
            m.v[i - 1] &= 0xFFFF;
        }
        m.v[15] = f.v[15] - 0x7FFF - (m.v[14] >> 16 & 1);
        const i64 less = m.v[15] >> 16 & 1;
        m.v[14] &= 0xFFFF;
        swapIf(f, m, 1 - less);
    }
    Key k;
    for (u32 i = 0; i < 16; ++i) {
        k.bytes[i * 2] = static_cast<u8>(f.v[i]);
        k.bytes[i * 2 + 1] = static_cast<u8>(f.v[i] >> 8);
    }
    return k;
}

Key multiply(const Key& secret, const Key& point) {
    Key n = secret;
    n.bytes[0] &= 248;
    n.bytes[31] = static_cast<u8>((n.bytes[31] & 127) | 64);
    const Field x = unpack(point);
    Field a, b = x, c, d;
    a.v[0] = d.v[0] = 1;
    Field k121665;
    k121665.v[0] = 0xDB41, k121665.v[1] = 1;
    for (i32 i = 254; i >= 0; --i) {
        const i64 bit = n.bytes[i >> 3] >> (i & 7) & 1;
        swapIf(a, b, bit);
        swapIf(c, d, bit);
        const Field sum = a + c, difference = a - c, otherSum = b + d, otherDifference = b - d;
        const Field ss = sum * sum, dd = difference * difference, ds = otherDifference * sum, sd = otherSum * difference;
        const Field plus = ds + sd, minus = ds - sd, e = ss - dd;
        a = ss * dd;
        c = e * (ss + e * k121665);
        b = plus * plus;
        d = minus * minus * x;
        swapIf(a, b, bit);
        swapIf(c, d, bit);
    }
    return pack(a * inverse(c));
}

} // namespace

KeyPair KeyPair::of(const Key& secret) {
    Key base;
    base.bytes[0] = 9;
    return {secret, multiply(secret, base)};
}
KeyPair KeyPair::random() { return of(Key::random()); }

bool agree(const Key& secret, const Key& open, Key& shared) {
    shared = multiply(secret, open);
    return !shared.isZero(); // from one of the few points where every secret gives the same
}

// --- BLAKE2s (RFC 7693) -------------------------------------------------------------------------------------------------------

namespace {
constexpr u32 kStart[8] = {0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A, 0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19};
constexpr u8 kOrder[10][16] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, {14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3},
    {11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4}, {7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8},
    {9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13}, {2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9},
    {12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11}, {13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10},
    {6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5}, {10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0},
};
} // namespace

KeyedHash::KeyedHash(Span<const u8> key) {
    NT_ASSERT(key.size() <= 32, "keys have at most 32 bytes");
    for (u32 i = 0; i < 8; ++i) m_state[i] = kStart[i];
    m_state[0] ^= 0x01010000u ^ static_cast<u32>(key.size()) << 8 ^ 32;
    if (key.empty()) return;
    zeroMemory(m_buffer, 64);
    copyMemory(m_buffer, key.data(), key.size());
    m_used = 64;
}

void KeyedHash::block(bool last) {
    u32 m[16], v[16];
    for (u32 i = 0; i < 16; ++i) m[i] = load32(m_buffer + i * 4);
    for (u32 i = 0; i < 8; ++i) v[i] = m_state[i], v[i + 8] = kStart[i];
    v[12] ^= static_cast<u32>(m_total);
    v[13] ^= static_cast<u32>(m_total >> 32);
    if (last) v[14] = ~v[14];
    const auto mix = [&](u32 a, u32 b, u32 c, u32 d, u32 x, u32 y) {
        v[a] += v[b] + x;
        v[d] = right(v[d] ^ v[a], 16);
        v[c] += v[d];
        v[b] = right(v[b] ^ v[c], 12);
        v[a] += v[b] + y;
        v[d] = right(v[d] ^ v[a], 8);
        v[c] += v[d];
        v[b] = right(v[b] ^ v[c], 7);
    };
    for (const auto& s : kOrder) {
        for (u32 i = 0; i < 4; ++i) mix(i, 4 + i, 8 + i, 12 + i, m[s[i * 2]], m[s[i * 2 + 1]]);
        for (u32 i = 0; i < 4; ++i) mix(i, 4 + (i + 1) % 4, 8 + (i + 2) % 4, 12 + (i + 3) % 4, m[s[8 + i * 2]], m[s[9 + i * 2]]);
    }
    for (u32 i = 0; i < 8; ++i) m_state[i] ^= v[i] ^ v[i + 8];
}

KeyedHash& KeyedHash::add(Span<const u8> data) {
    for (usize at = 0; at < data.size();) {
        if (m_used == 64) { // (only when more follows: the last block is different)
            m_total += 64;
            block(false);
            m_used = 0;
        }
        const u32 count = static_cast<u32>(min(data.size() - at, usize{64 - m_used}));
        copyMemory(m_buffer + m_used, data.data() + at, count);
        m_used += count;
        at += count;
    }
    return *this;
}

KeyedHash& KeyedHash::add(u64 value) {
    u8 bytes[8];
    store32(bytes, static_cast<u32>(value));
    store32(bytes + 4, static_cast<u32>(value >> 32));
    return add(Span<const u8>(bytes));
}

Key KeyedHash::finish() {
    m_total += m_used;
    zeroMemory(m_buffer + m_used, 64 - m_used);
    block(true);
    Key out;
    for (u32 i = 0; i < 8; ++i) store32(out.bytes + i * 4, m_state[i]);
    return out;
}

// --- ChaCha20 and Poly1305 (RFC 8439) -----------------------------------------------------------------------------------------

namespace {

void chachaRounds(u32 (&v)[16]) {
    const auto quarter = [&](u32 a, u32 b, u32 c, u32 d) {
        v[a] += v[b], v[d] = left(v[d] ^ v[a], 16);
        v[c] += v[d], v[b] = left(v[b] ^ v[c], 12);
        v[a] += v[b], v[d] = left(v[d] ^ v[a], 8);
        v[c] += v[d], v[b] = left(v[b] ^ v[c], 7);
    };
    for (u32 round = 0; round < 10; ++round) {
        quarter(0, 4, 8, 12), quarter(1, 5, 9, 13), quarter(2, 6, 10, 14), quarter(3, 7, 11, 15);
        quarter(0, 5, 10, 15), quarter(1, 6, 11, 12), quarter(2, 7, 8, 13), quarter(3, 4, 9, 14);
    }
}

void chachaState(u32 (&s)[16], const Key& key, u32 counter, const u8* nonce) {
    s[0] = 0x61707865, s[1] = 0x3320646E, s[2] = 0x79622D32, s[3] = 0x6B206574;
    for (u32 i = 0; i < 8; ++i) s[4 + i] = load32(key.bytes + i * 4);
    s[12] = counter;
    for (u32 i = 0; i < 3; ++i) s[13 + i] = load32(nonce + i * 4);
}

using simd::i32x4;

// Four blocks beside each other
template <int N>
NT_FORCEINLINE i32x4 leftFour(i32x4 a) {
    return shiftLeft<N>(a) | shiftRightLogical<32 - N>(a);
}
NT_FORCEINLINE void quarterFour(i32x4& a, i32x4& b, i32x4& c, i32x4& d) {
    a = a + b, d = leftFour<16>(d ^ a);
    c = c + d, b = leftFour<12>(b ^ c);
    a = a + b, d = leftFour<8>(d ^ a);
    c = c + d, b = leftFour<7>(b ^ c);
}

void chachaXor(const Key& key, u32 counter, const u8* nonce, u8* data, usize size) {
    while (size >= 256) {
        u32 s[16];
        chachaState(s, key, counter, nonce);
        i32x4 first[16], v[16];
        for (u32 i = 0; i < 16; ++i) v[i] = first[i] = i32x4::splat(static_cast<i32>(s[i]));
        v[12] = first[12] = first[12] + i32x4::set(0, 1, 2, 3);
        for (u32 round = 0; round < 10; ++round) {
            quarterFour(v[0], v[4], v[8], v[12]), quarterFour(v[1], v[5], v[9], v[13]);
            quarterFour(v[2], v[6], v[10], v[14]), quarterFour(v[3], v[7], v[11], v[15]);
            quarterFour(v[0], v[5], v[10], v[15]), quarterFour(v[1], v[6], v[11], v[12]);
            quarterFour(v[2], v[7], v[8], v[13]), quarterFour(v[3], v[4], v[9], v[14]);
        }
        alignas(16) i32 words[16][4];
        for (u32 i = 0; i < 16; ++i) (v[i] + first[i]).store(words[i]);
        for (u32 k = 0; k < 4; ++k) {
            for (u32 i = 0; i < 16; ++i) {
                u8* const p = data + k * 64 + i * 4;
                store32(p, load32(p) ^ static_cast<u32>(words[i][k]));
            }
        }
        counter += 4, data += 256, size -= 256;
    }
    while (size > 0) {
        u32 s[16], v[16];
        chachaState(s, key, counter++, nonce);
        for (u32 i = 0; i < 16; ++i) v[i] = s[i];
        chachaRounds(v);
        u8 block[64];
        for (u32 i = 0; i < 16; ++i) store32(block + i * 4, v[i] + s[i]);
        const u32 count = static_cast<u32>(min(size, usize{64}));
        for (u32 i = 0; i < count; ++i) data[i] ^= block[i];
        data += count, size -= count;
    }
}

class Poly1305 { // in 5 parts of 26 bits
public:
    explicit Poly1305(const u8* key) {
        m_r[0] = load32(key) & 0x3FFFFFF;
        m_r[1] = load32(key + 3) >> 2 & 0x3FFFF03;
        m_r[2] = load32(key + 6) >> 4 & 0x3FFC0FF;
        m_r[3] = load32(key + 9) >> 6 & 0x3F03FFF;
        m_r[4] = load32(key + 12) >> 8 & 0x00FFFFF;
        for (u32 i = 0; i < 4; ++i) m_pad[i] = load32(key + 16 + i * 4);
    }
    // The rest of a block is zeros, as this use of it wants.
    void add(Span<const u8> data) {
        usize at = 0;
        for (; at + 16 <= data.size(); at += 16) block(data.data() + at);
        if (at == data.size()) return;
        u8 last[16] = {};
        copyMemory(last, data.data() + at, data.size() - at);
        block(last);
    }
    void finish(u8* out) {
        u32* const h = m_h;
        u32 c = h[1] >> 26;
        h[1] &= 0x3FFFFFF;
        for (u32 i = 2; i < 5; ++i) h[i] += c, c = h[i] >> 26, h[i] &= 0x3FFFFFF;
        h[0] += c * 5, c = h[0] >> 26, h[0] &= 0x3FFFFFF;
        h[1] += c;
        u32 g[5]; // less p
        c = 5;
        for (u32 i = 0; i < 5; ++i) g[i] = h[i] + c, c = g[i] >> 26, g[i] &= i < 4 ? 0x3FFFFFF : ~0u;
        g[4] -= 1u << 26;
        const u32 use = (g[4] >> 31) - 1; // all ones: h was not less than p
        for (u32 i = 0; i < 5; ++i) h[i] = (h[i] & ~use) | (g[i] & use);
        const u32 words[4] = {h[0] | h[1] << 26, h[1] >> 6 | h[2] << 20, h[2] >> 12 | h[3] << 14, h[3] >> 18 | h[4] << 8};
        u64 sum = 0;
        for (u32 i = 0; i < 4; ++i) {
            sum += static_cast<u64>(words[i]) + m_pad[i];
            store32(out + i * 4, static_cast<u32>(sum));
            sum >>= 32;
        }
    }

private:
    void block(const u8* p) {
        u32* const h = m_h;
        h[0] += load32(p) & 0x3FFFFFF;
        h[1] += load32(p + 3) >> 2 & 0x3FFFFFF;
        h[2] += load32(p + 6) >> 4 & 0x3FFFFFF;
        h[3] += load32(p + 9) >> 6;
        h[4] += load32(p + 12) >> 8 | 1u << 24;
        const u32* const r = m_r;
        const u64 h0 = h[0], h1 = h[1], h2 = h[2], h3 = h[3], h4 = h[4];
        const u32 s1 = r[1] * 5, s2 = r[2] * 5, s3 = r[3] * 5, s4 = r[4] * 5;
        u64 d[5] = {
            h0 * r[0] + h1 * s4 + h2 * s3 + h3 * s2 + h4 * s1,
            h0 * r[1] + h1 * r[0] + h2 * s4 + h3 * s3 + h4 * s2,
            h0 * r[2] + h1 * r[1] + h2 * r[0] + h3 * s4 + h4 * s3,
            h0 * r[3] + h1 * r[2] + h2 * r[1] + h3 * r[0] + h4 * s4,
            h0 * r[4] + h1 * r[3] + h2 * r[2] + h3 * r[1] + h4 * r[0],
        };
        u64 c = 0;
        for (u32 i = 0; i < 5; ++i) {
            d[i] += c;
            c = d[i] >> 26;
            h[i] = static_cast<u32>(d[i]) & 0x3FFFFFF;
        }
        h[0] += static_cast<u32>(c * 5);
        h[1] += h[0] >> 26;
        h[0] &= 0x3FFFFFF;
    }
    u32 m_r[5], m_h[5] = {}, m_pad[4];
};

void sealOf(const Key& key, const u8* nonce, Span<const u8> also, Span<const u8> data, u8* out) {
    u8 once[64] = {};
    chachaXor(key, 0, nonce, once, 64);
    Poly1305 poly(once);
    poly.add(also);
    poly.add(data);
    u8 sizes[16];
    store32(sizes, static_cast<u32>(also.size()));
    store32(sizes + 4, static_cast<u32>(static_cast<u64>(also.size()) >> 32));
    store32(sizes + 8, static_cast<u32>(data.size()));
    store32(sizes + 12, static_cast<u32>(static_cast<u64>(data.size()) >> 32));
    poly.add(Span<const u8>(sizes));
    poly.finish(out);
}

struct Nonce {
    u8 bytes[12] = {};
    explicit Nonce(u64 value) {
        store32(bytes + 4, static_cast<u32>(value));
        store32(bytes + 8, static_cast<u32>(value >> 32));
    }
};

// XChaCha20: another key from the first 16 bytes of a nonce that is long enough to be random
Key keyFor(const Key& key, const u8* nonce) {
    u32 v[16];
    chachaState(v, key, load32(nonce), nonce + 4);
    chachaRounds(v);
    Key out;
    for (u32 i = 0; i < 4; ++i) store32(out.bytes + i * 4, v[i]), store32(out.bytes + 16 + i * 4, v[12 + i]);
    return out;
}

} // namespace

void chachaBlock(const Key& key, u32 counter, const u8 (&nonce)[12], u8 (&out)[64]) {
    zeroMemory(out, 64);
    chachaXor(key, counter, nonce, out, 64);
}

void sealWith(const Key& key, const u8 (&nonce)[12], Span<const u8> also, Span<u8> data, u8* seal) {
    chachaXor(key, 1, nonce, data.data(), data.size());
    sealOf(key, nonce, also, data, seal);
}

void seal(const Key& key, u64 nonce, Span<const u8> also, Span<u8> data, u8* seal) { sealWith(key, Nonce(nonce).bytes, also, data, seal); }

bool open(const Key& key, u64 nonce, Span<const u8> also, Span<u8> data, const u8* seal) {
    const Nonce n(nonce);
    u8 expected[kSealSize];
    sealOf(key, n.bytes, also, data, expected);
    if (!same(expected, seal, kSealSize)) return false;
    chachaXor(key, 1, n.bytes, data.data(), data.size());
    return true;
}

Array<u8> sealBox(const Key& key, Span<const u8> data) {
    Array<u8> box;
    box.resize(24 + static_cast<u32>(data.size()) + kSealSize);
    secureRandomBytes(box.data(), 24);
    copyMemory(box.data() + 24, data.data(), data.size());
    u8 nonce[12] = {};
    copyMemory(nonce + 4, box.data() + 16, 8);
    sealWith(keyFor(key, box.data()), nonce, {}, {box.data() + 24, data.size()}, box.data() + 24 + data.size());
    return box;
}

bool openBox(const Key& key, Span<const u8> box, Array<u8>& data) {
    if (box.size() < 24 + kSealSize) return false;
    const usize size = box.size() - 24 - kSealSize;
    data.resize(static_cast<u32>(size));
    copyMemory(data.data(), box.data() + 24, size);
    u64 nonce = 0;
    for (u32 i = 0; i < 8; ++i) nonce |= static_cast<u64>(box[16 + i]) << (i * 8);
    if (open(keyFor(key, box.data()), nonce, {}, data.span(), box.data() + 24 + size)) return true;
    data.clear();
    return false;
}

} // namespace nt::network
