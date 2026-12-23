#include <Nothonics/Network/BitStream.h>
#include <Nothonics/Network/Crypto.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::network;

namespace {

Array<u8> hex(StringView text) {
    Array<u8> out;
    for (usize i = 0; i + 1 < text.size(); i += 2) {
        const auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
        out.push(static_cast<u8>(digit(text[i]) << 4 | digit(text[i + 1])));
    }
    return out;
}
String hexOf(Span<const u8> data) {
    String out;
    for (const u8 b : data) out.appendFormat("%02x", b);
    return out;
}
Key keyOf(StringView text) {
    Key k;
    if (!Key::parse(text, k)) NT_PANIC("this is no key");
    return k;
}

} // namespace

// All numbers in here are from the documents that define the methods.
NT_TEST(Crypto, KeysAgree) { // RFC 7748
    Key shared;
    NT_EXPECT(agree(keyOf("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4"), keyOf("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c"), shared));
    NT_EXPECT(shared.text() == "c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552");
    NT_EXPECT(agree(keyOf("4b66e9d4d1b4673c5ad22691957d6af5c11b6421e0ea01d42ca4169e7918ba0d"), keyOf("e5210f12786811d3f4b7959d0538ae2c31dbe7106fc03c3efc4cd549c715a493"), shared));
    NT_EXPECT(shared.text() == "95cbde9476e8907d7aade45cb4b873f88b595a68799fa152e6f8f7647aac7957");
    const KeyPair a = KeyPair::of(keyOf("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a")), b = KeyPair::of(keyOf("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb"));
    NT_EXPECT(a.open.text() == "8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a" && b.open.text() == "de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f");
    Key other;
    NT_EXPECT(agree(a.secret, b.open, shared) && agree(b.secret, a.open, other) && shared == other && shared.text() == "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742");
    NT_EXPECT(!(b.open == a.open));
    Key turn = keyOf("0900000000000000000000000000000000000000000000000000000000000000"), last = turn;
    for (u32 i = 0; i < 1000; ++i) { // each result is the next secret
        Key next;
        agree(turn, last, next);
        last = turn;
        turn = next;
        if (i == 0) NT_EXPECT(turn.text() == "422c8e7a6227d7bca1350b3e2bb7279f7897b87bb6854b783c60e80311ae3079");
    }
    NT_EXPECT(turn.text() == "684cf59ba83309552800ef566f2f4d3c1c3887c49360e3875f2eb94d99532c51");
    NT_EXPECT(!agree(a.secret, Key{}, shared)); // a point that gives everybody the same
    for (u32 i = 0; i < 20; ++i) {
        const KeyPair x = KeyPair::random(), y = KeyPair::random();
        NT_EXPECT(agree(x.secret, y.open, shared) && agree(y.secret, x.open, other) && shared == other && !(x.open == y.open));
    }
    Key k;
    NT_EXPECT(!Key::parse("12", k) && !Key::parse("zz076d0a7318a57d3c16c17251b26645df4c2f92ebc0992ac177fba51db92c2a", k));
}

NT_TEST(Crypto, Hashes) { // RFC 7693, and the test vectors of BLAKE2
    NT_EXPECT(KeyedHash().add("abc").finish().text() == "508c5e8c327c14e2e1a72ba34eeb452f37458b209ed63a294d999b4c86675982");
    NT_EXPECT(KeyedHash().finish().text() == "69217a3079908094e11121d042354a7c1f55b6482ca1a51e1b250dfd1ed0eef9");
    u8 key[32], data[255];
    for (u32 i = 0; i < 32; ++i) key[i] = static_cast<u8>(i);
    for (u32 i = 0; i < 255; ++i) data[i] = static_cast<u8>(i);
    NT_EXPECT(KeyedHash(key).finish().text() == "48a8997da407876b3d79c0d92325ad3b89cbb754d86ab71aee047ad345fd2c49");
    NT_EXPECT(KeyedHash(key).add(data).finish().text() == "3fb735061abc519dfe979e54c1ee5bfad0a9d858b3315bad34bde999efd724dd");
    for (u32 cut = 0; cut < 200; cut += 13) NT_EXPECT(KeyedHash().add(Span<const u8>(data, cut)).add(Span<const u8>(data + cut, 200 - cut)).finish() == KeyedHash().add(Span<const u8>(data, 200)).finish());
}

NT_TEST(Crypto, Seals) { // RFC 8439
    u8 block[64];
    const u8 nonce[12] = {0, 0, 0, 9, 0, 0, 0, 0x4A, 0, 0, 0, 0};
    chachaBlock(keyOf("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"), 1, nonce, block);
    NT_EXPECT(hexOf(block) == "10f1e7e4d13b5915500fdd1fa32071c4c7d1f4c733c068030422aa9ac3d46c4ed2826446079faa0914c2d705d98b02a2b5129cd1de164eb9cbd083e8a2503c4e");
    const StringView text = "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.";
    Array<u8> data;
    for (const char c : text) data.push(static_cast<u8>(c));
    const Key key = keyOf("808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9f");
    const u8 other[12] = {7, 0, 0, 0, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47};
    u8 tag[16];
    const Array<u8> also = hex("50515253c0c1c2c3c4c5c6c7");
    sealWith(key, other, also.span(), data.span(), tag);
    NT_EXPECT(hexOf(tag) == "1ae10b594f09e26a7e902ecbd0600691");
    NT_EXPECT(hexOf({data.data(), 32}) == "d31a8d34648e60db7b86afbc53ef7ec2a4aded51296e08fea9e2b5a736ee62d6");

    // All sizes, and nothing that was changed
    for (u32 size = 0; size < 1300; size += size < 300 ? 1 : 77) {
        Array<u8> plain, sealed;
        for (u32 i = 0; i < size; ++i) plain.push(static_cast<u8>(i * 31));
        sealed = plain;
        seal(key, size, also.span(), sealed.span(), tag);
        Array<u8> back = sealed;
        bool same = open(key, size, also.span(), back.span(), tag);
        for (u32 i = 0; i < size; ++i) same = same && back[i] == plain[i];
        NT_EXPECT(same);
        back = sealed;
        NT_EXPECT(!open(key, size + 1, also.span(), back.span(), tag));
        back = sealed;
        NT_EXPECT(!open(key, size, {}, back.span(), tag));
        tag[size % 16] ^= 1;
        NT_EXPECT(!open(key, size, also.span(), back.span(), tag));
        tag[size % 16] ^= 1;
        if (size == 0) continue;
        back[size / 2] ^= 0x80;
        NT_EXPECT(!open(key, size, also.span(), back.span(), tag));
    }
    const Array<u8> box = sealBox(key, data.span()), again = sealBox(key, data.span());
    Array<u8> back;
    NT_EXPECT(openBox(key, box.span(), back) && back.size() == data.size() && back[5] == data[5] && hexOf(box.span()) != hexOf(again.span()));
    u32 opened = 0;
    test::fuzz(box.span(), [&](Span<const u8> damaged) {
        if (openBox(key, damaged, back)) opened += hexOf(damaged) != hexOf(box.span());
    });
    NT_EXPECT(opened == 0 && !openBox(Key::random(), box.span(), back) && !openBox(key, {}, back));
}

namespace {

enum class Weapon : u8 { Bow, Sword, Axe };
struct Shot {
    u32 id = 0;
    u64 large = 0;
    i32 health = 0;
    Weapon weapon = Weapon::Bow;
    f32 angle = 0.0f, exact = 0.0f;
    Vec3 from{};
    Quat turn{};
    bool hit = false;
    u32 target = 0;
    String name;
    Array<u8> more;
};
template <typename Stream>
void describe(Stream& s, Shot& shot) {
    s.count(shot.id);
    s.bits(shot.large, 45);
    s.whole(shot.health, -100, 100);
    s.choice(shot.weapon, Weapon::Axe);
    s.number(shot.angle, 0.0f, 360.0f, 0.1f);
    s.exact(shot.exact);
    s.position(shot.from, 1000.0f, 0.01f);
    s.rotation(shot.turn);
    if (s.flag(shot.hit)) s.bits(shot.target, 16);
    s.text(shot.name, 20);
    s.bytes(shot.more, 100);
}

} // namespace

NT_TEST(BitStream, ComesBack) {
    Pcg32 random(3);
    BitWriter w;
    for (u32 i = 0; i < 2000; ++i) {
        Shot a, b;
        a.id = random.nextU32() >> (random.nextU32() % 32);
        a.large = static_cast<u64>(random.nextU32()) << 13 | (random.nextU32() & 0x1FFF);
        a.health = static_cast<i32>(random.nextU32() % 201) - 100;
        a.weapon = static_cast<Weapon>(random.nextU32() % 3);
        a.angle = static_cast<f32>(random.nextU32() % 36001) * 0.01f;
        a.exact = static_cast<f32>(random.nextU32()) * 1e-3f;
        const auto part = [&] { return static_cast<f32>(random.nextU32() % 20001) * 0.0001f - 1.0f; };
        a.from = Vec3{part(), part(), part()} * 1000.0f;
        a.turn = normalize(Quat{part(), part(), part(), part() + 0.001f});
        a.hit = random.nextU32() & 1;
        a.target = random.nextU32() & 0xFFFF;
        for (u32 k = random.nextU32() % 21; k > 0; --k) a.name += static_cast<char>('a' + k);
        for (u32 k = random.nextU32() % 101; k > 0; --k) a.more.push(static_cast<u8>(k));
        w.clear();
        describe(w, a);
        const u32 bits = w.bitCount();
        const Span<const u8> data = w.finish();
        NT_EXPECT((bits + 7) / 8 == data.size());
        BitReader r(data);
        describe(r, b);
        const f32 turn = abs(dot(a.turn, b.turn));
        NT_EXPECT(r.ok() && r.bitsLeft() < 8 && a.id == b.id && a.large == b.large && a.health == b.health && a.weapon == b.weapon && abs(a.angle - b.angle) <= 0.051f && a.exact == b.exact);
        NT_EXPECT(length(a.from - b.from) < 0.01f && turn > 0.999999f && a.hit == b.hit && (!a.hit || a.target == b.target) && a.name == b.name && a.more.size() == b.more.size());
    }
    // How large, and what is outside of the limits
    BitWriter small;
    i32 value = 300;
    small.whole(value, 0, 12);
    NT_EXPECT(small.bitCount() == 4);
    f32 angle = 360.0f, none = __builtin_nanf("");
    small.number(angle, 0.0f, 360.0f, 0.1f);
    NT_EXPECT(small.bitCount() == 16);
    small.number(none, -1.0f, 1.0f, 0.01f);
    const BitWriter::Mark mark = small.mark();
    small.put(0xFFFFFFFF, 32);
    small.rewind(mark);
    BitReader r(small.finish());
    i64 back = 0;
    r.whole(back, 0, 12);
    r.number(angle = 0.0f, 0.0f, 360.0f, 0.1f);
    r.number(none, -1.0f, 1.0f, 0.01f);
    NT_EXPECT(back == 12 && angle == 360.0f && none == -1.0f && r.ok() && r.bitsLeft() < 8);
}

NT_TEST(BitStream, Fuzz) {
    Shot shot;
    shot.name = "somebody";
    shot.more.resize(30);
    shot.hit = true;
    BitWriter w;
    describe(w, shot);
    u32 outside = 0;
    test::fuzz(w.finish(), [&](Span<const u8> data) {
        BitReader r(data);
        Shot s;
        describe(r, s);
        outside += !(s.health >= -100 && s.health <= 100 && static_cast<u32>(s.weapon) <= 2 && s.angle >= 0.0f && s.angle <= 360.0f && abs(s.from.x) <= 1000.0f && s.name.size() <= 20 && s.more.size() <= 100 &&
                     abs(length(Vec4{s.turn.x, s.turn.y, s.turn.z, s.turn.w}) - 1.0f) < 0.001f);
    });
    NT_EXPECT_EQ(outside, 0u);
}
