#include "Stun.h"

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Platform/Secure.h>

namespace nt::network {

namespace {
enum Attribute : u32 { kUser = 0x0006, kProof = 0x0008, kAddress = 0x0020, kPriority = 0x0024, kUse = 0x0025, kFingerprint = 0x8028, kControlling = 0x802A };
constexpr u32 kMagic = 0x2112A442, kMark = 0x5354554E;
constexpr u8 kMagicBytes[4] = {0x21, 0x12, 0xA4, 0x42};

// The length of the message counts to the end of what is being written, also in the sums.
void setLength(Array<u8>& out, u32 length) { out[2] = static_cast<u8>(length >> 8), out[3] = static_cast<u8>(length); }
void begin(ByteWriter& w, u32 kind, const u8 (&id)[12]) {
    w.u16_(kind);
    w.u16_(0);
    w.u32_(kMagic);
    w.bytes(id);
}
void finish(ByteWriter& w, StringView password, Array<u8>& out) {
    setLength(out, out.size() - 20 + 24);
    u8 proof[20] = {};
    platform::hmacSha1(bytesOf(password), out, proof);
    w.u16_(kProof);
    w.u16_(20);
    w.bytes(proof);
    setLength(out, out.size() - 20 + 8);
    const u32 sum = crc32(out.data(), out.size()) ^ kMark;
    w.u16_(kFingerprint);
    w.u16_(4);
    w.u32_(sum);
}
} // namespace

bool Stun::looksLikeIt(Span<const u8> packet) { return packet.size() >= 20 && packet[0] < 4 && sameBytes(packet.subspan(4, 4), kMagicBytes); }

bool Stun::read(Span<const u8> packet, Stun& out) {
    if (!looksLikeIt(packet)) return false;
    ByteReader in(packet);
    out.kind = in.u16_();
    if (in.u16_() != packet.size() - 20) return false;
    in.u32_();
    copyMemory(out.id, in.bytes(12).data(), 12);
    while (!in.atEnd()) {
        const usize at = in.at();
        const u32 kind = in.u16_(), size = in.u16_();
        const Span<const u8> value = in.bytes(size);
        in.bytes((4 - size % 4) % 4);
        if (!in.ok()) return false;
        if (kind == kFingerprint) {
            const u32 sum = crc32(packet.data(), at) ^ kMark;
            return size == 4 && ByteReader(value).u32_() == sum;
        }
        if (out.hasProof) continue; // nothing after the proof is proven
        if (kind == kUser) out.user = textOf(value);
        if (kind == kUse) out.chosen = true;
        if (kind == kProof) {
            if (size != 20) return false;
            out.hasProof = true;
            copyMemory(out.proof, value.data(), 20);
            out.toProve.clear();
            ByteWriter(out.toProve).bytes(packet.first(at));
            setLength(out.toProve, static_cast<u32>(at) - 20 + 24);
        }
        if (kind == kAddress && (size == 8 || size == 20)) {
            ByteReader a(value);
            out.address = {};
            out.address.six = a.u16_() == 2;
            if (out.address.six != (size == 20)) return false;
            out.address.port = static_cast<u16>(a.u16_() ^ kMagic >> 16);
            const Span<const u8> ip = a.rest();
            for (usize i = 0; i < ip.size(); ++i) out.address.ip[i] = static_cast<u8>(ip[i] ^ (i < 4 ? kMagicBytes[i] : out.id[i - 4]));
        }
    }
    return true;
}

bool Stun::provenBy(StringView password) const {
    u8 expected[20];
    return hasProof && platform::hmacSha1(bytesOf(password), toProve, expected) && sameBytes(expected, proof);
}

void writeStunRequest(const u8 (&id)[12], StringView user, StringView password, u64 tieBreak, Array<u8>& out) {
    ByteWriter w(out);
    begin(w, Stun::Request, id);
    w.u16_(kUser);
    w.u16_(static_cast<u32>(user.size()));
    w.text(user);
    for (usize i = user.size(); i % 4; ++i) w.u8_(0);
    w.u16_(kPriority), w.u16_(4), w.u32_(1845501695); // as one that was found by asking
    w.u16_(kControlling), w.u16_(8), w.number(tieBreak, 8);
    w.u16_(kUse), w.u16_(0);
    finish(w, password, out);
}

void writeStunSuccess(const u8 (&id)[12], const platform::NetAddress& address, StringView password, Array<u8>& out) {
    ByteWriter w(out);
    begin(w, Stun::Success, id);
    const u32 size = address.six ? 16 : 4;
    w.u16_(kAddress);
    w.u16_(size + 4);
    w.u16_(address.six ? 2 : 1);
    w.u16_(address.port ^ kMagic >> 16);
    for (u32 i = 0; i < size; ++i) w.u8_(static_cast<u8>(address.ip[i] ^ (i < 4 ? kMagicBytes[i] : id[i - 4])));
    finish(w, password, out);
}

} // namespace nt::network
