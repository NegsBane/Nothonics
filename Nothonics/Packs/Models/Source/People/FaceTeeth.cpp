#include "FaceBuild.h"

#include <Nothonics/Math/Scalar.h>

// Teeth one by one, gums, a tongue, and the fangs and tusks that one sees with a closed mouth too. All of it is made where the
// mouth is at rest; the upper row goes where the face goes, the lower one turns with the jaw.
namespace nt::packs::models::face {

namespace {
enum Paint : u32 { Tooth, Gum, Tongue, Metal, Paints };
constexpr const char* kPaints[] = {"Glaze@teeth", "Skin@gums", "Skin@tongue", "Gold"};

f32 chance(u32 luck, u32 of) { return static_cast<f32>(mixLuck(luck, of) % 10007) / 10007.0f; }        // 0 … 1
f32 either(u32 luck, u32 of) { return chance(luck, of) * 2.0f - 1.0f; }

enum class Form : u8 { Usual, Square, Round, Pointed, Needle, Serrated, Cone };
struct Kit {
    Form form = Form::Usual;
    f32 size = 1.0f, gaps = 0.0f, crooked = 0.0f, bite = 0.0f, worn = 0.0f, count = 1.0f;
    StringView arrangement;
    bool dragon = false, beastly = false; // pointed teeth all around
    u32 missing = 0, luck = 0;
    bool gold = false;
};

// Parts that are collected by what they are painted with
struct Mouth {
    const Making& making;
    const Shaper& shaper;
    const Shaper rest; // without the expression: teeth do not smile
    Clay clays[Paints];
    Face m;
    f32 wide;

    Mouth(const Making& all, const Shaper& face) : making(all), shaper(face), rest(face.resting()), clays{Clay(all), Clay(all), Clay(all), Clay(all)}, m(face.plain()), wide(m.lips[6].x) {}

    // The line of the lips at a distance from the middle: x, y, z in the space of the face
    Vec3 lip(f32 a) const {
        const f32 at = clamp(a / wide, 0.0f, 1.0f) * 6.0f;
        const u32 i = min(static_cast<u32>(at), 5u);
        return lerp(m.lips[i], m.lips[i + 1], at - static_cast<f32>(i));
    }
    // Where a thing in the mouth goes that sits at a (0 in the middle, below 0 on the left side)
    Vec3 settle(Vec3 q, bool lower) const {
        const Vec3 at = lip(min(abs(q.x), wide * 0.92f)), from = shaper.fromFace({q.x < 0.0f ? -at.x : at.x, at.y + (lower ? -0.0001f : 0.0001f), at.z});
        const Vec3 to = shaper.fromFace(q) + (rest.move(from, true) - from);
        return lower ? shaper.withJaw(to) : to;
    }

    // Along the jaw, from the middle backwards: the place of the roots and the way along them
    Vec3 arch(f32 s, Vec3& way, f32 inside) const {
        if (m.snout > 0.0f) {
            // As the lips go, a little inside of them
            f32 left = s;
            Vec3 a = m.lips[0], b = a;
            constexpr u32 kSteps = 48;
            for (u32 i = 1; i <= kSteps; ++i) {
                b = lip(wide * 0.985f * static_cast<f32>(i) / kSteps);
                const f32 step = distance(a, b);
                if (step >= left || i == kSteps) break;
                left -= step, a = b;
            }
            way = normalize(b - a);
            const Vec3 in = normalize(Vec3{-way.z, 0.0f, way.x}) * -1.0f; // towards the middle
            const Vec3 at = a + way * min(left, distance(a, b));
            return at + Vec3{-abs(in.x), 0.0f, -abs(in.z)} * inside;
        }
        const f32 broad = 0.0278f * sqrt(wide / 0.0273f), deep = 0.040f, angle = s / ((broad + deep) * 0.5f);
        way = normalize(Vec3{cos(angle) * broad, 0.0f, -sin(angle) * deep});
        return {sin(angle) * (broad - (inside - 0.0070f)), m.lips[0].y, m.lips[0].z - inside - deep * (1.0f - cos(angle))};
    }
    f32 archLength() const {
        if (m.snout <= 0.0f) return 0.050f;
        f32 all = 0.0f;
        for (u32 i = 0; i < 6; ++i) all += distance(m.lips[i], m.lips[i + 1]);
        return all * 0.94f;
    }

    // One tooth. root: where it comes out of the gum; down: where it points; way: along the jaw
    void tooth(Vec3 root, Vec3 down, Vec3 way, f32 width, f32 thick, f32 height, Form form, f32 curl, Vec3 shade, f32 side, bool lower, bool gold) {
        struct Ring {
            f32 at, wide, thick, round; // round: 1 a circle, 0 nearly a box
        };
        static constexpr Ring kUsual[] = {{-0.12f, 0.74f, 0.95f, 0.9f}, {0.22f, 0.94f, 1.0f, 0.55f}, {0.62f, 1.0f, 0.78f, 0.40f}, {0.93f, 0.97f, 0.42f, 0.40f}, {1.0f, 0.84f, 0.24f, 0.5f}};
        static constexpr Ring kSquare[] = {{-0.12f, 0.90f, 0.95f, 0.5f}, {0.22f, 1.0f, 1.0f, 0.20f}, {0.62f, 1.02f, 0.85f, 0.10f}, {0.97f, 1.02f, 0.60f, 0.10f}, {1.0f, 0.97f, 0.50f, 0.15f}};
        static constexpr Ring kRound[] = {{-0.12f, 0.72f, 0.95f, 1.0f}, {0.20f, 0.95f, 1.0f, 0.9f}, {0.55f, 0.99f, 0.85f, 0.9f}, {0.84f, 0.78f, 0.55f, 1.0f}, {1.0f, 0.34f, 0.25f, 1.0f}};
        static constexpr Ring kPointed[] = {{-0.12f, 0.80f, 0.95f, 0.9f}, {0.20f, 0.98f, 1.0f, 0.7f}, {0.52f, 0.82f, 0.80f, 0.8f}, {0.82f, 0.38f, 0.42f, 0.9f}, {1.0f, 0.05f, 0.06f, 1.0f}};
        static constexpr Ring kCone[] = {{-0.12f, 0.92f, 1.25f, 1.0f}, {0.15f, 0.86f, 1.20f, 1.0f}, {0.45f, 0.62f, 0.90f, 1.0f}, {0.78f, 0.28f, 0.42f, 1.0f}, {1.0f, 0.03f, 0.04f, 1.0f}};
        const Ring* const rings = form == Form::Square ? kSquare : form == Form::Round ? kRound : form == Form::Pointed || form == Form::Serrated ? kPointed : form == Form::Cone || form == Form::Needle ? kCone : kUsual;
        constexpr u32 kSides = 8, kRows = 5;
        Clay& clay = clays[gold ? Metal : Tooth];
        const Vec3 out = normalize(cross(way, down)) * (dot(cross(way, down), root - Vec3{0.0f, root.y, 0.0f}) < 0.0f ? -1.0f : 1.0f);
        const u32 first = clay.mesh.positions.size();
        for (u32 r = 0; r < kRows; ++r) {
            const Ring& ring = rings[r];
            // Curled inwards: teeth of beasts hold what they have
            const Vec3 middle = root + down * (height * ring.at) - out * (curl * height * ring.at * ring.at);
            f32 w = ring.wide;
            if (form == Form::Serrated && r > 0 && r < 4) w *= r % 2 ? 1.12f : 0.80f;
            for (u32 i = 0; i < kSides; ++i) {
                const f32 angle = kTwoPi * (static_cast<f32>(i) + 0.5f) / kSides, c = cos(angle), sn = sin(angle), box = 1.0f / max(abs(c), abs(sn)), k = lerp(min(box, 1.28f), 1.0f, ring.round);
                const Vec3 q = middle + way * (c * k * 0.5f * width * w) + out * (sn * k * 0.5f * thick * ring.thick);
                const f32 dark = r == 0 ? 0.72f : r == 1 ? 0.93f : 1.0f;
                clay.point(settle({q.x * side, q.y, q.z}, lower), {}, {static_cast<f32>(i) * 0.004f, ring.at * height}, shade * Vec3{dark, dark * (r == 1 ? 0.97f : 1.0f), dark * (r < 2 ? 0.88f : 1.0f)});
            }
        }
        const bool turned = (side < 0.0f) != (dot(cross(way, out), down) > 0.0f);
        clay.sheet(first, kSides, kRows, turned, true);
        const Vec3 end = root + down * (height * 1.01f) - out * (curl * height);
        const u32 tip = clay.point(settle({end.x * side, end.y, end.z}, lower), {}, {0.0f, height}, shade), last = first + (kRows - 1) * kSides;
        for (u32 i = 0; i < kSides; ++i) {
            if (turned) clay.mesh.indices.pushAll(last + i, tip, last + (i + 1) % kSides);
            else clay.mesh.indices.pushAll(last + i, last + (i + 1) % kSides, tip);
        }
    }
};

Kit kitOf(const Making& making) {
    const custom::Traits& t = making.traits;
    Kit k;
    const StringView form = t.choice("eyes.toothShape");
    k.form = form == "square" ? Form::Square : form == "round" ? Form::Round : form == "pointed" ? Form::Pointed : form == "needle" ? Form::Needle : form == "serrated" ? Form::Serrated : form == "conical" ? Form::Cone : Form::Usual;
    k.size = 1.0f + 0.28f * t.share("eyes.toothSize"), k.gaps = t.number("eyes.toothGaps"), k.crooked = t.number("eyes.toothCrooked"), k.bite = t.share("eyes.toothBite"), k.worn = saturate(t.number("eyes.toothWorn") + 0.35f * t.aged() * t.aged());
    k.arrangement = t.choice("eyes.toothArrangement"), k.count = 1.0f + 0.45f * t.share("eyes.toothCount"), k.gold = t.on("eyes.toothGold"), k.luck = t.seed(), k.dragon = t.isSpecies("cinderscale");
    k.beastly = k.dragon || k.arrangement == "interlocking" || k.arrangement == "allFangs" || k.arrangement == "sparse" || k.arrangement == "jagged" || k.form == Form::Needle;
    const StringView missing = t.choice("eyes.toothMissing");
    k.missing = missing == "one" ? 1 : missing == "front" ? 2 : missing == "two" ? 3 : missing == "several" ? 4 : missing == "most" ? 5 : 0;
    return k;
}

// Whether the one at this place is gone. right: on the right side
bool isGone(const Kit& k, u32 place, bool lower, bool right) {
    const u32 dice = mixLuck(k.luck, 700 + place * 4 + (lower ? 2 : 0) + (right ? 1 : 0)) % 100;
    switch (k.missing) {
        case 1: return place == 3 && !lower && right;
        case 2: return place == 0 && !lower && right;
        case 3: return (place == 1 && !lower && !right) || (place == 2 && lower && right);
        case 4: return dice < 34 || (place == 1 && !lower && right);
        case 5: return dice < 74 && !(place == 2 && !lower && !right);
        default: return false;
    }
}

// The one at a place in a row, on both sides
void place(Mouth& mouth, const Kit& k, f32 s, f32 w, f32 h, Form form, f32 curl, u32 i, bool lower, u32 row, f32 inside, f32 sunk) {
    for (const f32 side : kSides) {
        const bool right = side > 0.0f;
        const u32 mine = 1000 + i * 8 + row * 400 + (lower ? 4 : 0) + (right ? 2 : 0);
        if (row == 0 && isGone(k, i, lower, right)) continue;
        Vec3 way;
        Vec3 root = mouth.arch(s, way, inside + 0.0012f * k.crooked * either(k.luck, mine));
        const f32 up = lower ? -1.0f : 1.0f, line = mouth.m.snout > 0.0f ? root.y : mouth.m.lips[0].y;
        // Upper teeth reach a little over the line between the lips, the lower ones stand behind them
        root.y = line + up * (0.0062f - 0.35f * sunk) + (lower ? 0.0004f : -0.0002f);
        const f32 height = h * (1.0f - 0.45f * k.worn * lerp(0.3f, 1.0f, chance(k.luck, mine + 1)));
        const f32 turn = k.crooked * 0.42f * either(k.luck, mine + 2), lean = k.crooked * 0.30f * either(k.luck, mine + 3), c = cos(turn), sn = sin(turn);
        way = normalize(Vec3{way.x * c - way.z * sn, 0.0f, way.x * sn + way.z * c});
        const Vec3 down = normalize(Vec3{0.0f, -up, 0.0f} + way * lean);
        const f32 bad = k.worn * lerp(0.35f, 1.0f, chance(k.luck, mine + 5));
        const Vec3 shade = lerp(Vec3{1.0f, 1.0f, 1.0f}, Vec3{0.62f, 0.45f, 0.24f}, bad) * (k.worn > 0.6f && mixLuck(k.luck, mine + 6) % 5 == 0 ? 0.35f : 1.0f);
        const bool gold = k.gold && !lower && right && row == 0 && i == (k.beastly ? 1u : 2u);
        mouth.tooth(root, down, way, w, w * (k.beastly ? 0.95f : i < 2 ? 0.72f : 0.95f), height, form, curl, gold ? Vec3{1.0f, 1.0f, 1.0f} : shade, side, lower, gold);
    }
}

// Towards the corners of the mouth they become shorter
f32 shorter(f32 s, f32 length) { return 1.0f - 0.45f * saturate(s / length); }

void addTeeth(Mouth& mouth, const Kit& k) {
    static constexpr f32 kWidth[2][7] = {{0.0086f, 0.0067f, 0.0076f, 0.0070f, 0.0068f, 0.0098f, 0.0094f}, {0.0054f, 0.0060f, 0.0068f, 0.0070f, 0.0071f, 0.0106f, 0.0100f}};
    static constexpr f32 kHeight[2][7] = {{0.0102f, 0.0090f, 0.0104f, 0.0084f, 0.0078f, 0.0072f, 0.0068f}, {0.0086f, 0.0088f, 0.0098f, 0.0084f, 0.0078f, 0.0072f, 0.0068f}};
    const f32 scale = mouth.m.snout > 0.0f ? 1.0f : clamp(sqrt(mouth.wide / 0.0273f), 0.85f, 1.3f);
    for (u32 jaw = 0; jaw < 2; ++jaw) {
        const bool lower = jaw == 1;
        const u32 rows = k.arrangement == "rows" ? 3 : 1;
        for (u32 row = 0; row < rows; ++row) {
            const f32 inside = (mouth.m.snout > 0.0f ? 0.0062f : 0.0070f) + (lower ? 0.0022f : 0.0f) + 0.0052f * static_cast<f32>(row) + (lower ? 0.0052f : -0.0022f) * k.bite, sunk = 0.0018f * static_cast<f32>(row);
            f32 s = 0.0f;
            const f32 length = mouth.archLength();
            for (u32 i = 0; i < 40; ++i) {
                f32 w, h, curl = 0.0f;
                Form form = k.form;
                if (k.beastly) { // one like the other, with larger ones between them
                    const bool sparse = k.arrangement == "sparse", jagged = k.arrangement == "jagged", fangs = k.arrangement == "allFangs", locked = k.arrangement == "interlocking";
                    w = (mouth.m.snout > 0.0f ? 0.0062f : 0.0056f) * (sparse ? 1.45f : fangs ? 1.15f : 1.0f);
                    h = (i % 5 == 2 ? 0.0105f : 0.0072f) * (sparse ? 1.5f : fangs || locked ? 1.45f : 1.0f) * (jagged ? lerp(0.45f, 1.7f, chance(k.luck, 900 + i + jaw * 50)) : 1.0f) * shorter(s, length);
                    if (form == Form::Usual || sparse || fangs || jagged) form = Form::Cone;
                    if (form == Form::Needle) w *= 0.62f, h *= 1.25f;
                    curl = fangs ? 0.22f : 0.12f;
                    w *= k.size, h *= k.size;
                    const f32 step = w * (1.0f + 0.9f * k.gaps) * (sparse ? 2.1f : locked ? 1.55f : 1.06f) / k.count;
                    if (i == 0) s = lower == (locked || k.arrangement != "usual") ? step * 0.5f : step * (locked ? 1.0f : 0.5f);
                    if (s > length) break;
                    place(mouth, k, s, w, h, form, curl, i, lower, row, inside, sunk);
                    s += step;
                    continue;
                }
                if (i >= 7) break;
                w = kWidth[jaw][i] * scale, h = kHeight[jaw][i] * scale;
                if (i == 2 && form == Form::Usual) form = Form::Pointed; // canines
                if (i == 2 && form == Form::Round) h *= 1.08f;
                const f32 step = w * (1.0f + 0.42f * k.gaps) * lerp(1.0f, k.size, 0.45f) * 1.01f;
                if (i == 0) s = 0.0002f;
                place(mouth, k, s + step * 0.5f, w * lerp(1.0f, k.size, 0.55f), h * k.size, form, 0.02f, i, lower, row, inside, sunk);
                s += step;
            }
        }
    }
}

void addGums(Mouth& mouth, const Kit& k) {
    Clay& clay = mouth.clays[Gum];
    constexpr u32 kAlong = 27, kRows = 4;
    const f32 length = mouth.archLength(), thick = k.arrangement == "rows" ? 0.0150f : 0.0060f;
    for (u32 jaw = 0; jaw < 2; ++jaw) {
        const bool lower = jaw == 1;
        const f32 up = lower ? -1.0f : 1.0f, inside = (mouth.m.snout > 0.0f ? 0.0062f : 0.0070f) + (lower ? 0.0022f + 0.0052f * k.bite : -0.0022f * k.bite);
        const u32 first = clay.mesh.positions.size();
        for (u32 r = 0; r < kRows; ++r) {
            // From the vestibule over the edge with the teeth to the side of the tongue
            static constexpr f32 kOut[] = {0.0036f, 0.0034f, -0.0030f, -0.0042f}, kUp[] = {0.0105f, 0.0052f, 0.0050f, 0.0120f};
            for (u32 i = 0; i < kAlong; ++i) {
                const f32 t = 2.0f * static_cast<f32>(i) / (kAlong - 1) - 1.0f;
                Vec3 way;
                const f32 back = r >= 2 ? thick - 0.0060f : 0.0f;
                const Vec3 at = mouth.arch(abs(t) * length, way, inside - kOut[r] + back);
                const f32 line = mouth.m.snout > 0.0f ? at.y : mouth.m.lips[0].y, wave = r == 1 ? 0.0007f * cos(abs(t) * length / 0.0074f * kTwoPi) : 0.0f;
                clay.point(mouth.settle({t < 0.0f ? -at.x : at.x, line + up * (kUp[r] + wave - 0.0008f), at.z}, lower), {}, {t * length, kUp[r]}, r == 0 || r == 3 ? 0.55f : 0.95f);
            }
        }
        clay.sheet(first, kAlong, kRows, !lower);
    }
}

// How far long and forked tongues come out over the lower lip, and how far down they bend there. (A mouth that is wide open does not
// make them longer without end.)
f32 comesOut(bool lengthy, f32 open) { return lengthy ? 0.006f + min(2.2f * open, 0.040f) : min(0.9f * open, 0.030f); }
f32 droop(f32 hang) { return 0.9f * hang * hang / (0.014f + hang); }

void addTongue(Mouth& mouth, const Kit& k) {
    const StringView kind = mouth.making.traits.choice("eyes.tongue");
    const bool forked = kind == "forked", lengthy = kind == "long";
    const Face& m = mouth.m;
    const f32 open = mouth.shaper.open(), front = m.lips[0].z - 0.0155f - 0.0052f * max(-k.bite, 0.0f) + (lengthy || forked ? comesOut(lengthy, open) : 0.0f), back = m.snout > 0.0f ? 0.040f : 0.030f, line = m.lips[0].y;
    const f32 half = (m.snout > 0.0f ? 0.0125f : 0.0185f) * (forked || lengthy ? 0.85f : 1.0f);
    Clay& clay = mouth.clays[Tongue];
    constexpr u32 kRows = 12, kAround = 12;
    const auto piece = [&](f32 from, f32 to, f32 begin, f32 end, f32 aside) {
        const u32 first = clay.mesh.positions.size();
        for (u32 r = 0; r < kRows; ++r) {
            const f32 t = static_cast<f32>(r) / (kRows - 1), u = lerp(from, to, t), round = sqrt(max(1.0f - t * t * t * t, 0.0f)), w = lerp(begin, end, t) * (aside == 0.0f && !forked ? max(round, 0.12f) : 1.0f) * (to >= 1.0f ? sqrt(max(1.0f - t * t * t * t, 0.01f)) : 1.0f);
            const f32 z = lerp(back, front, u), x = aside * t * t, hang = max(z - m.lips[0].z + 0.004f, 0.0f);
            for (u32 i = 0; i < kAround; ++i) {
                const f32 a = kTwoPi * static_cast<f32>(i) / kAround, c = cos(a), s = sin(a);
                const f32 groove = s > 0.0f ? -0.0016f * max(1.0f - abs(c) * 3.0f, 0.0f) * (aside == 0.0f ? 1.0f : 0.0f) : 0.0f;
                const Vec3 q{x + c * w, line - 0.0108f + 0.0035f * sin(u * 2.6f) + s * (s > 0.0f ? 0.0042f : 0.0050f) * lerp(1.0f, 0.45f, t) + groove - droop(hang), z};
                clay.point(mouth.settle(q, true), {}, {q.x, z}, lerp(0.35f, 1.0f, saturate((z - back) / 0.04f)) * (s > -0.2f ? 1.0f : 0.7f));
            }
        }
        clay.sheet(first, kAround, kRows, true, true);
        Vec3 middle;
        const u32 last = first + (kRows - 1) * kAround;
        for (u32 i = 0; i < kAround; ++i) middle = middle + clay.mesh.positions[last + i] * (1.0f / kAround);
        const u32 tip = clay.point(middle, {}, {0.0f, front}, 1.0f);
        for (u32 i = 0; i < kAround; ++i) clay.mesh.indices.pushAll(last + i, tip, last + (i + 1) % kAround);
    };
    if (!forked) return piece(0.0f, 1.0f, half, half * 0.92f, 0.0f);
    piece(0.0f, 0.68f, half, half * 0.72f, 0.0f);
    for (const f32 side : kSides) piece(0.62f, 1.0f, half * 0.40f, half * 0.17f, side * half * 0.95f);
}

// A tooth that is seen between closed lips: it comes out at their line and lies on the other lip. With an open mouth it stands in its row
void addFangs(Mouth& mouth, const Kit& k) {
    const custom::Traits& t = mouth.making.traits;
    const StringView kind = t.choice("eyes.fangs");
    if (kind.empty() || kind == "none") return;
    const bool dragon = mouth.m.snout > 0.0f;
    const f32 size = (1.0f + 0.5f * t.share("eyes.fangSize")) * (dragon ? 1.15f : 1.0f);
    struct Fang {
        f32 at, length, width;
        bool lower;
    };
    Array<Fang> all;
    if (kind == "small") all.push(Fang{0.40f, 0.0078f, 0.0030f, false});
    if (kind == "upper") all.push(Fang{0.42f, 0.0118f, 0.0036f, false});
    if (kind == "lower") all.push(Fang{0.50f, 0.0112f, 0.0035f, true});
    if (kind == "both") all.push(Fang{0.42f, 0.0112f, 0.0035f, false}), all.push(Fang{0.56f, 0.0098f, 0.0032f, true});
    if (kind == "long") all.push(Fang{0.42f, 0.0195f, 0.0042f, false});
    if (kind == "demonic") all.push(Fang{0.40f, 0.0180f, 0.0042f, false}), all.push(Fang{0.60f, 0.0135f, 0.0036f, true}), all.push(Fang{0.20f, 0.0085f, 0.0026f, false});
    if (kind == "double") all.push(Fang{0.34f, 0.0128f, 0.0034f, false}), all.push(Fang{0.54f, 0.0104f, 0.0031f, false});
    const f32 open = mouth.shaper.open(), ajar = smoothstep(0.0015f, 0.006f, open), reach = dragon ? 0.94f : 1.0f;
    for (const Fang& fang : all) {
        for (const f32 side : kSides) {
            const f32 a = mouth.wide * fang.at * (dragon ? 0.9f : 1.0f) * reach, up = fang.lower ? 1.0f : -1.0f, length = fang.length * size * (1.0f - 0.35f * k.worn), radius = fang.width * size;
            const Vec3 lip = mouth.lip(a), next = mouth.lip(a + 0.002f), way = normalize(Vec3{next.x - lip.x, 0.0f, next.z - lip.z}), out{-way.z, 0.0f, way.x};
            // Over the closed lips, or in the row behind them
            const auto at = [&](f32 along, f32 off) {
                const Vec3 over = mouth.shaper.toFace(mouth.shaper.move(mouth.shaper.fromFace({(lip.x + out.x * 0.0f) * side, lip.y - up * 0.0001f, lip.z}), true));
                const Vec3 w{out.x * side, 0.0f, out.z};
                const Vec3 closed = over + Vec3{0.0f, up * (along * length - 0.0010f), 0.0f} + w * (off + lerp(-0.0030f, 0.0042f, smoothstep(0.0f, 0.45f, along)) - 0.0012f * along * along);
                const Vec3 row = mouth.shaper.toFace(mouth.settle({(lip.x - out.x * 0.0062f) * side, lip.y - up * (0.0045f - along * length * 1.25f), lip.z - out.z * 0.0062f}, fang.lower)) + w * (off - 0.0018f * along * along);
                return mouth.shaper.fromFace(lerp(closed, row, ajar));
            };
            constexpr u32 kSteps = 7;
            Vec3 way7[kSteps];
            f32 radii[kSteps];
            Vec3 shades[kSteps];
            for (u32 i = 0; i < kSteps; ++i) {
                const f32 s = static_cast<f32>(i) / (kSteps - 1);
                way7[i] = at(s, 0.0f), radii[i] = radius * (1.0f - 0.90f * pow(s, 1.5f)) * (i == 0 ? 0.9f : 1.0f), shades[i] = Vec3{0.98f, 0.95f, 0.88f} * lerp(0.72f, 1.0f, smoothstep(0.0f, 0.4f, s));
            }
            mouth.clays[Tooth].tube({way7, kSteps}, {radii, kSteps}, 8, {way.x * side, way.y, way.z}, 0.82f, {shades, kSteps});
        }
    }
}

void addTusks(Mouth& mouth, const Kit&) {
    const custom::Traits& t = mouth.making.traits;
    const StringView kind = t.choice("eyes.tusks"), worn = t.choice("eyes.tuskCap");
    if (kind.empty() || kind == "none") return;
    const f32 more = 1.0f + 0.40f * t.share("eyes.tuskSize");
    f32 length = 0.021f, radius = 0.0044f, place = 0.62f, aside = 0.0015f, forth = 0.0075f, bend = 0.0f;
    if (kind == "small") length = 0.0095f, radius = 0.0029f, place = 0.78f, aside = 0.0022f;
    if (kind == "straight") length = 0.0265f, radius = 0.0050f, place = 0.70f, aside = 0.0040f;
    if (kind == "curved") length = 0.0330f, radius = 0.0062f, place = 0.74f, aside = 0.0080f, forth = 0.0095f, bend = 0.0035f;
    if (kind == "wide") length = 0.0260f, place = 0.84f, aside = 0.0125f, forth = 0.0080f, bend = 0.0010f;
    if (kind == "broken") length = 0.0250f, radius = 0.0047f;
    if (kind == "huge") length = 0.0430f, radius = 0.0068f, aside = 0.0090f, forth = 0.0105f, bend = 0.0040f, place = 0.70f;
    length *= more, radius *= 0.5f + 0.5f * more;
    for (const f32 side : kSides) {
        const Vec3 lip = mouth.lip(mouth.wide * place);
        const Vec3 base = mouth.shaper.toFace(mouth.shaper.move(mouth.shaper.fromFace({lip.x * side, lip.y - 0.0012f, lip.z}), true));
        const bool broken = kind == "broken" && side < 0.0f, carved = worn == "carved";
        constexpr u32 kSteps = 14;
        Vec3 way[kSteps], shades[kSteps];
        f32 radii[kSteps];
        for (u32 i = 0; i < kSteps; ++i) {
            const f32 s = static_cast<f32>(i) / (kSteps - 1), u = broken ? s * 0.46f : s, rise = length * u;
            way[i] = mouth.shaper.fromFace(base + Vec3{side * (aside * u * u + 0.0006f), rise - 0.0068f * (1.0f - smoothstep(0.0f, 0.25f, u)), lerp(-0.0050f, forth, smoothstep(0.0f, 0.38f, u)) - bend * u * u * u});
            f32 r = radius * (i == 0 ? 0.85f : 1.0f) * pow(max(1.0f - u, 0.0f), 0.62f) * lerp(0.92f, 1.0f, smoothstep(0.0f, 0.2f, u));
            Vec3 shade = Vec3{0.95f, 0.90f, 0.78f} * lerp(0.62f, 1.0f, smoothstep(0.02f, 0.35f, u));
            if (carved && u > 0.28f && u < 0.85f) { // rings cut into it, and darkened
                const bool cut = i % 2 == 0;
                r *= cut ? 0.80f : 1.03f, shade = cut ? shade * 0.38f : shade;
            }
            if (broken && i + 1 == kSteps) shade = shade * 0.7f;
            radii[i] = max(r, 0.0003f), shades[i] = shade;
        }
        mouth.clays[Tooth].tube({way, kSteps}, {radii, kSteps}, 10, {1.0f, 0.0f, 0.0f}, 0.94f, {shades, kSteps});
        if (worn == "ring" || (worn == "cap" && !broken)) {
            const bool cap = worn == "cap";
            const u32 from = cap ? 7u : 5u, to = cap ? kSteps - 1 : 7u;
            Array<Vec3> path;
            Array<f32> wide;
            const Vec3 white{1.0f, 1.0f, 1.0f};
            for (u32 i = from; i <= to; ++i) path.push(way[i]), wide.push(radii[i] + 0.0009f);
            if (cap) path.back() = path.back() + (path.back() - path[path.size() - 2]) * 0.15f, wide[0] += 0.0008f;
            else wide[0] = wide[0] * 0.97f, wide[1] += 0.0006f;
            mouth.clays[Metal].tube(path.span(), wide.span(), 10, {1.0f, 0.0f, 0.0f}, 0.94f, {&white, 1});
            if (!cap) { // closed below and above by the tusk itself: only its end has to go
                geometry::Mesh& mesh = mouth.clays[Metal].mesh;
                for (u32 i = 0; i < 30; ++i) mesh.indices.pop();
            }
        }
    }
}
} // namespace

bool onTongue(const Making& making, Spot& spot) {
    if (!hasFace(making)) return false;
    const Shaper shaper(making.traits, making.made);
    if (shaper.open() <= 0.0009f) return false;
    const Mouth mouth(making, shaper);
    const Kit k = kitOf(making);
    // The numbers of addTongue(), a little before its tip
    const StringView kind = making.traits.choice("eyes.tongue");
    const bool forked = kind == "forked", lengthy = kind == "long";
    const Face& m = mouth.m;
    const f32 open = shaper.open(), front = m.lips[0].z - 0.0155f - 0.0052f * max(-k.bite, 0.0f) + (lengthy || forked ? comesOut(lengthy, open) : 0.0f), back = m.snout > 0.0f ? 0.040f : 0.030f;
    const auto place = [&](f32 u) {
        const f32 z = lerp(back, front, u), hang = max(z - m.lips[0].z + 0.004f, 0.0f);
        return mouth.settle({0.0f, m.lips[0].y - 0.0108f + 0.0035f * sin(u * 2.6f) + 0.0042f * lerp(1.0f, 0.45f, u) - 0.0016f - droop(hang), z}, true);
    };
    const f32 u = forked ? 0.60f : 0.86f;
    spot.at = place(u);
    const Vec3 along = normalize(place(u + 0.03f) - place(u - 0.03f));
    spot.out = normalize(Vec3{0.0f, 1.0f, 0.0f} - along * along.y), spot.uv = {};
    return true;
}

void addMouth(const Making& making, const Shaper& shaper, Array<Grown>& grown) {
    Mouth mouth(making, shaper);
    const Kit kit = kitOf(making);
    if (shaper.open() > 0.0009f) addTeeth(mouth, kit), addGums(mouth, kit), addTongue(mouth, kit);
    addFangs(mouth, kit), addTusks(mouth, kit);
    Grown one;
    for (u32 i = 0; i < Paints; ++i) {
        Clay& clay = mouth.clays[i];
        if (clay.mesh.positions.empty()) continue;
        clay.light(0);
        clay.part(one.materials.size());
        one.materials.push(skinMaterial(making, "", i == Tooth || i == Metal ? "Teeth" : i == Gum ? "Gums" : "Tongue", kPaints[i]));
        one.mesh.append(clay.mesh);
    }
    if (one.mesh.positions.empty()) return;
    one.part = Part{"", 1, "Teeth", false, true}, one.faced = true;
    grown.push(move(one));
}

} // namespace nt::packs::models::face
