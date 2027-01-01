#include "SkinPaint.h"

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::models::skin {

// --- Chance -------------------------------------------------------------------------------------------------------------------

namespace {

inline u32 stir(u32 x) {
    x ^= x >> 15, x *= 0x2C1B3C6Du, x ^= x >> 12, x *= 0x297A2D39u, x ^= x >> 15;
    return x;
}
inline f32 corner(i32 x, i32 y, i32 z, u32 seed) { return static_cast<f32>(stir(static_cast<u32>(x) * 73856093u ^ static_cast<u32>(y) * 19349663u ^ static_cast<u32>(z) * 83492791u ^ seed) & 0xFFFFu) * (2.0f / 65535.0f) - 1.0f; }

} // namespace

f32 chance3(Vec3 p, u32 seed) {
    const f32 x0 = floor(p.x), y0 = floor(p.y), z0 = floor(p.z);
    const i32 x = static_cast<i32>(x0), y = static_cast<i32>(y0), z = static_cast<i32>(z0);
    f32 fx = p.x - x0, fy = p.y - y0, fz = p.z - z0;
    fx = fx * fx * (3.0f - 2.0f * fx), fy = fy * fy * (3.0f - 2.0f * fy), fz = fz * fz * (3.0f - 2.0f * fz);
    const f32 a = lerp(lerp(corner(x, y, z, seed), corner(x + 1, y, z, seed), fx), lerp(corner(x, y + 1, z, seed), corner(x + 1, y + 1, z, seed), fx), fy);
    const f32 b = lerp(lerp(corner(x, y, z + 1, seed), corner(x + 1, y, z + 1, seed), fx), lerp(corner(x, y + 1, z + 1, seed), corner(x + 1, y + 1, z + 1, seed), fx), fy);
    return lerp(a, b, fz);
}
f32 rough3(Vec3 p, u32 seed, u32 octaves) {
    f32 sum = 0.0f, much = 0.5f;
    for (u32 i = 0; i < octaves; ++i) sum += much * chance3(p, seed + i * 7919u), p = p * 2.07f + Vec3{3.1f, 7.7f, 1.3f}, much *= 0.5f;
    return sum * 1.35f;
}

// --- Places -------------------------------------------------------------------------------------------------------------------

namespace {

constexpr u32 kHead = bit(Region::Head), kTrunk = bit(Region::Trunk), kArms = bit(Region::ArmL) | bit(Region::ArmR), kHands = bit(Region::HandL) | bit(Region::HandR), kLegs = bit(Region::LegL) | bit(Region::LegR), kFeet = bit(Region::FootL) | bit(Region::FootR);

constexpr Vec3 onArm(f32 t) { return {0.185f + 0.7834f * t, 1.425f - 0.6215f * t, 0.010f}; }
constexpr Vec3 onLeg(f32 t) { return {0.095f + 0.1194f * t, 0.920f - 0.9928f * t, 0.0f}; }
constexpr Vec3 kFront{0, 0, -1}, kBack{0, 0, 1}, kSide{1, 0, 0};

constexpr Place kPlaces[] = {
    {"forehead", kHead, {0, 1.733f, 0.0f}, kFront, 0.092f, 0.075f, 0.045f, 0.016f, 0},
    {"brow", kHead, {0, 1.707f, 0.0f}, {0.35f, 0, -1}, 0.092f, 0.050f, 0.020f, 0.010f, 0},
    {"eye", kHead, {0, 1.690f, 0.0f}, {0.37f, 0, -1}, 0.090f, 0.060f, 0.020f, 0.016f, 0},
    {"nose", kHead, {0, 1.668f, -0.02f}, kFront, 0.090f, 0.034f, 0.012f, 0.020f, 0},
    {"cheek", kHead, {0, 1.652f, 0.0f}, {0.62f, 0, -1}, 0.085f, 0.048f, 0.026f, 0.020f, 0},
    {"upperLip", kHead, {0, 1.638f, 0.0f}, kFront, 0.100f, 0.036f, 0.022f, 0.006f, 0},
    {"chin", kHead, {0, 1.597f, 0.0f}, kFront, 0.092f, 0.042f, 0.020f, 0.012f, 0},
    {"jaw", kHead, {0, 1.612f, 0.0f}, {1, 0, -0.50f}, 0.070f, 0.055f, 0.030f, 0.018f, 0},
    {"wholeFace", kHead, {0, 1.672f, 0.0f}, kFront, 0.095f, 0.190f, 0.030f, 0.030f, 0},
    {"scalp", kHead, {0, 1.72f, 0.010f}, {0, 1, 0}, 0.082f, 0.140f, 0.050f, 0.060f, 0},
    {"temple", kHead, {0, 1.715f, 0.0f}, {1, 0, -0.42f}, 0.080f, 0.055f, 0.026f, 0.020f, 0},
    {"neckFront", kHead | kTrunk, {0, 1.530f, 0.010f}, kFront, 0.057f, 0.075f, 0.045f, 0.028f, 0},
    {"neckBack", kHead | kTrunk, {0, 1.535f, 0.010f}, kBack, 0.057f, 0.075f, 0.045f, 0.028f, 0},
    {"neck", kHead | kTrunk, {0, 1.540f, 0.010f}, kSide, 0.057f, 0.070f, 0.040f, 0.028f, 0},
    {"chest", kTrunk, {0, 1.345f, 0.010f}, kFront, 0.125f, 0.250f, 0.110f, 0.070f, 0},
    {"chestSide", kTrunk, {0.082f, 1.350f, 0.010f}, kFront, 0.125f, 0.130f, 0.050f, 0.050f, 0},
    {"belly", kTrunk, {0, 1.105f, 0.0f}, kFront, 0.115f, 0.180f, 0.100f, 0.075f, 0},
    {"side", kTrunk, {0.010f, 1.165f, 0.0f}, {1, 0, -0.10f}, 0.140f, 0.150f, 0.070f, 0.090f, 0},
    {"shoulderBlade", kTrunk, {0.085f, 1.340f, 0.0f}, kBack, 0.120f, 0.140f, 0.050f, 0.060f, 0},
    {"back", kTrunk, {0, 1.250f, 0.0f}, kBack, 0.130f, 0.380f, 0.100f, 0.120f, 0},
    {"lowerBack", kTrunk, {0, 1.055f, 0.0f}, kBack, 0.120f, 0.220f, 0.100f, 0.050f, 0},
    {"hip", kTrunk, {0.015f, 1.035f, 0.0f}, {1, 0, -0.35f}, 0.150f, 0.120f, 0.060f, 0.050f, 0},
    {"shoulder", kArms | kTrunk, onArm(0.045f), {0.85f, 0.45f, -0.25f}, 0.058f, 0.110f, 0.050f, 0.045f, 1},
    {"upperArm", kArms, onArm(0.165f), {0.6215f, 0.7834f, -0.55f}, 0.049f, 0.100f, 0.154f, 0.085f, 1},
    {"forearm", kArms, onArm(0.405f), {0.6215f, 0.7834f, -0.55f}, 0.037f, 0.080f, 0.116f, 0.085f, 1},
    {"hand", kHands, onArm(0.600f), {0.6215f, 0.7834f, 0}, 0.020f, 0.070f, 0.030f, 0.035f, 1},
    {"thigh", kLegs, onLeg(0.270f), {0.75f, 0, -1}, 0.080f, 0.170f, 0.250f, 0.120f, 2},
    {"knee", kLegs, onLeg(0.425f), {0.12f, 0, -1}, 0.058f, 0.090f, 0.060f, 0.045f, 2},
    {"shin", kLegs, onLeg(0.600f), {0.15f, 0, -1}, 0.050f, 0.100f, 0.157f, 0.110f, 2},
    {"calf", kLegs, onLeg(0.560f), {0.25f, 0, 1}, 0.056f, 0.110f, 0.176f, 0.090f, 2},
    {"foot", kFeet, {0.197f, 0.03f, -0.075f}, {0.1f, 1, -0.45f}, 0.040f, 0.075f, 0.025f, 0.055f, 0},
};
constexpr u32 kPlaceCount = sizeof(kPlaces) / sizeof(kPlaces[0]);

} // namespace

u32 findPlace(StringView id) {
    bool left = false, sided = false;
    StringView base = id;
    if (id.endsWith("L") || id.endsWith("R")) left = id.endsWith("L"), sided = true, base = id.removeSuffix(1);
    if (sided && base == "chest") base = "chestSide";
    for (u32 i = 0; i < kPlaceCount; ++i) {
        if (base == kPlaces[i].id) return i * 2 + (left ? 1u : 0u);
    }
    return kNoDesign;
}
u32 mirroredPlace(u32 place) { return place ^ 1u; }
const Place& placeOf(u32 place) { return kPlaces[min(place / 2, kPlaceCount - 1)]; }

Spread spreadOf(u32 place, u8 follows) {
    const Place& p = placeOf(place);
    const bool left = place % 2 != 0;
    Spread s;
    s.axis = mirrored(p.axis, left);
    s.out = normalize(mirrored(p.out, left));
    // Upright on the skin: away from hand and foot, or up; on the crown towards the face
    Vec3 up = p.limb == 1 ? mirrored(kArm.along, left) * -1.0f : p.limb == 2 ? mirrored(kLeg.along, left) * -1.0f : Vec3{0, 1, 0};
    if (p.limb == 1 && follows == 0) up = normalize(up + Vec3{0, 0.9f, 0}); // of somebody whose arms are not quite down
    if (abs(s.out.y) > 0.8f) up = Vec3{0, 0, p.regions & kFeet ? 1.0f : -1.0f};
    s.up = normalize(up - s.out * dot(up, s.out));
    s.right = cross(s.up, s.out);
    s.middle = s.axis + s.out * p.radius;
    if (follows == 2) {
        const Vec3 was = s.up;
        s.up = s.right, s.right = was * -1.0f;
    }
    return s;
}

// --- Marks and scars ------------------------------------------------------------------------------------------------------------

namespace {

struct MarkKind {
    const char* id;
    f32 wide;  // meters, at size 1
    bool drawn; // it has a shape of its own (Designs); otherwise it is a spot
    bool scar;
};
constexpr MarkKind kMarkKinds[] = {{"mole", 0.011f, false, false}, {"beautyMark", 0.007f, false, false}, {"birthmark", 0.045f, false, false}, {"birthmarkLarge", 0.110f, false, false}, {"portWine", 0.150f, false, false}, {"bruise", 0.090f, false, false},
                                   {"scarThin", 0.080f, true, true}, {"scarLong", 0.190f, true, true}, {"scarJagged", 0.130f, true, true}, {"scarCross", 0.090f, true, true}, {"scarClaw", 0.150f, true, true}, {"scarBurn", 0.130f, false, true},
                                   {"scarStitched", 0.120f, true, true}, {"scarBite", 0.100f, true, true}, {"scarBullet", 0.032f, false, true}, {"scarBrand", 0.090f, true, true}, {"wound", 0.100f, true, true}};

Vec3 linearOf(u32 color) { return colorFromHex(color).rgb(); }
Vec3 times(Vec3 a, Vec3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
Vec3 blend(Vec3 a, Vec3 b, f32 t) { return a + (b - a) * t; }
constexpr f32 step(f32 edge, f32 v) { return v < edge ? 0.0f : 1.0f; }
f32 ridge(f32 v, f32 thin) { // a line where chance changes its sign
    return saturate(1.0f - abs(v) * thin);
}

// Skin after it has healed: lighter than dark skin, darker and redder than light one
Vec3 healed(Vec3 tone, f32 fresh) {
    const f32 light = luminance(tone);
    const Vec3 pale = blend(tone, Vec3{0.72f, 0.48f, 0.42f}, 0.35f), red = times(tone, {1.02f, 0.62f, 0.58f});
    return blend(light < 0.18f ? pale * 1.25f : blend(pale, red, 0.35f), red, fresh);
}

struct Ink {
    const Plan& plan;
    const Designs& designs;
    const Layout& part;
    Canvas& canvas;

    void stamp(const Stamp& s, u32 number) const;
};

f32 halfOf(const Stamp& s) { // meters: of how large a design is
    const Place& place = placeOf(s.place);
    const MarkKind* const kind = s.manner == Stamp::Manner::Mark ? &kMarkKinds[s.mark] : nullptr;
    // What is meant for the trunk is too large for a face
    f32 unit = place.unit;
    if (kind) unit = kind->wide > 0.05f && place.unit < 0.12f ? kind->wide * max(place.unit / 0.12f, 0.45f) : kind->wide;
    if (s.manner == Stamp::Manner::Face) unit = 0.20f;
    return max(unit * s.size * 0.5f, 0.0004f);
}
f32 pointsPerMeter(Sheet sheet, u32 size) { return (sheet == Sheet::Head ? 1.9f : 0.68f) * static_cast<f32>(size); }
u32 detailOf(f32 half, f32 perMeter) { // how large a design has to be drawn
    u32 detail = 64;
    while (detail < 512 && static_cast<f32>(detail) < half * 2.0f * perMeter * 1.15f) detail *= 2;
    return detail;
}

void Ink::stamp(const Stamp& s, u32 number) const {
    const Place& place = placeOf(s.place);
    const MarkKind* const kind = s.manner == Stamp::Manner::Mark ? &kMarkKinds[s.mark] : nullptr;
    if (!kind && s.design == kNoDesign && s.picture == kNoDesign) return;
    const bool around = !kind && s.design != kNoDesign && designs.around(s.design) && place.radius < 0.2f && !(place.regions & kFeet) && place.out.y < 0.9f;
    Spread at = spreadOf(s.place, around && s.follows == 0 ? 1 : s.follows);
    const bool wound = around || s.follows != 0 || place.limb == 0;
    const f32 half = halfOf(s), perMeter = pointsPerMeter(part.sheet, canvas.size());
    const Mask* const mask = s.design != kNoDesign ? &designs.mask(s.design, detailOf(half, perMeter)) : nullptr;
    const asset::Image* const picture = s.picture < plan.pictures.size() ? &plan.pictures[s.picture] : nullptr;

    const bool scar = kind && kind->scar, face = s.manner == Stamp::Manner::Face;
    const f32 sine = sin(s.turn), cosine = cos(s.turn), step = 1.0f / (half * perMeter);
    const f32 radius = place.radius;
    // A design that goes around is as wide as fits a whole number of times
    const f32 repeats = around ? max(floor(kTwoPi * radius / (half * 2.0f) + 0.5f), 1.0f) : 1.0f;
    const Vec3 color = linearOf(s.color), color2 = linearOf(s.color2), tissue = healed(plan.tone, s.mark == 16 ? 1.0f : 0.55f);
    const u32 seed = stir(plan.seed * 31u + number * 7177u + 5u);
    const f32 offX = s.x * (kind || s.size < 0.6f ? 1.25f : 1.0f) * place.across, offY = s.y * place.along;
    f32 beyond = offX;
    if (!wound && place.limb != 0) {
        // Laid flat on a limb: to move it aside is to go around the limb with it
        const f32 angle = offX / radius, c = cos(angle), n = sin(angle);
        const Vec3 out = at.out * c + at.right * n;
        at.right = at.right * c - at.out * n, at.out = out, at.middle = at.axis + at.out * radius, beyond = 0.0f;
    }
    const Vec3 limb = s.follows == 2 ? at.right : at.up; // the limb goes along this, whatever the design does
    const Vec3 beside = s.follows == 2 ? at.up : at.right;
    const f32 reach = around ? half + abs(offY) + radius * 2.4f : half * 1.5f * max(s.wide, 1.0f / s.wide) + abs(offX) + abs(offY) + 0.03f;
    const f32 ink = 1.0f - 0.42f * s.faded, blur = max(step, s.faded * 0.045f);
    const Vec3 aged = blend(color, Vec3{0.10f, 0.17f, 0.17f}, s.manner == Stamp::Manner::Ink ? s.faded * 0.45f : 0.0f), aged2 = blend(color2, Vec3{0.10f, 0.17f, 0.17f}, s.manner == Stamp::Manner::Ink ? s.faded * 0.45f : 0.0f);
    // Left and right are not mixed up: a design on one arm ends there
    const bool left = s.place % 2 != 0, sided = place.limb != 0 || (place.regions & kFeet);
    u32 regions = place.regions;
    if (sided) regions &= left ? bit(Region::Trunk) | bit(Region::ArmL) | bit(Region::HandL) | bit(Region::LegL) | bit(Region::FootL) : bit(Region::Trunk) | bit(Region::ArmR) | bit(Region::HandR) | bit(Region::LegR) | bit(Region::FootR);
    if (s.size > 1.3f && !around) { // large ones run over to what is beside
        if (place.limb == 1) regions |= left ? bit(Region::ArmL) | bit(Region::HandL) : bit(Region::ArmR) | bit(Region::HandR);
        if (regions == kTrunk) regions |= kArms | kLegs;
    }

    eachPoint(part, canvas.claims(), Within{at.middle, reach, regions}, [&](const Point& p) {
        const Vec3 q = p.p - at.axis;
        const f32 height = dot(q, limb), across = dot(q, beside), front = dot(q, at.out);
        f32 u = across, v = height, seen = 1.0f;
        if (wound) {
            const f32 r = sqrt(across * across + front * front);
            if (r < radius * 0.25f || (!face && r > radius * 2.4f)) return;
            const f32 angle = atan2(across, front);
            u = angle * radius;
            if (around) u = angle / kPi * repeats * half;
            else if (abs(angle) > 2.9f) return;
            // On a flat chest the way along the skin is longer than the angle says
            if (!around && place.limb == 0 && !(place.regions & kHead)) u = lerp(u, across, 0.6f * (1.0f - smoothstep(1.0f, 1.6f, abs(angle))));
        } else {
            seen = smoothstep(0.02f, 0.25f, dot(p.n, at.out));
            if (seen <= 0.0f || front < radius * -0.3f) return;
        }
        if (s.follows == 2) { // back to right and up of the design
            const f32 was = u;
            u = v, v = -was;
            u -= offY, v -= offX;
        } else u -= beyond, v -= offY;
        // On a body that is broader than the one that everything is modeled for it would become as broad
        if (!around) u *= s.wide, v /= s.wide;
        if (!around && (abs(u) > half * 1.5f || abs(v) > half * 1.5f)) return;
        Vec2 d{(u * cosine + v * sine) / half, (u * sine - v * cosine) / half};
        if (s.flip) d.x = -d.x;

        if (kind && !kind->drawn) {
            const f32 wobble = chance3(Vec3{d.x * 2.1f, d.y * 2.1f, 0.0f}, seed), fine = chance3(Vec3{d.x * 7.0f, d.y * 7.0f, 3.0f}, seed + 9u), r = length(d) * (1.0f + wobble * (s.mark < 2 ? 0.16f : 0.55f) + fine * (s.mark < 2 ? 0.0f : 0.16f));
            const f32 soft = max(step * 1.5f, 0.05f);
            if (s.mark <= 1) { // moles
                const f32 a = 1.0f - smoothstep(0.86f - soft, 0.86f + soft, r);
                canvas.lay(p.at, color * (0.85f + 0.2f * wobble), a * s.opacity);
                if (s.mark == 0) canvas.rise(p.at, saturate(1.0f - r * r) * s.raised * half * 1.1f);
            } else if (s.mark == 2 || s.mark == 3) {
                const f32 a = 1.0f - smoothstep(0.78f - soft, 0.80f + soft, r);
                canvas.lay(p.at, blend(plan.tone * 0.8f, color, 0.72f) * (1.0f + 0.12f * fine), a * s.opacity * (0.8f + 0.15f * wobble));
            } else if (s.mark == 4) {
                const f32 a = 1.0f - smoothstep(0.66f, 0.84f, r + 0.18f * rough3(Vec3{d.x * 5.0f, d.y * 5.0f, 1.0f}, seed, 3));
                canvas.lay(p.at, blend(times(plan.tone, {0.92f, 0.40f, 0.46f}), color, 0.25f), a * s.opacity * 0.85f);
            } else if (s.mark == 5) { // purple in the middle, green and yellow around
                const f32 a = 1.0f - smoothstep(0.35f, 1.0f, r);
                const Vec3 core = times(plan.tone, {0.42f, 0.26f, 0.46f}), rim = times(plan.tone, {0.82f, 0.74f, 0.40f});
                canvas.lay(p.at, blend(blend(rim, core, smoothstep(0.75f, 0.35f, r + 0.2f * fine)), color, 0.12f), saturate(a * 1.2f) * s.opacity * (0.75f + 0.25f * fine));
            } else if (s.mark == 11) { // a burn: shiny, drawn together
                const f32 a = 1.0f - smoothstep(0.72f, 0.86f, r), net = ridge(rough3(Vec3{d.x * 4.2f, d.y * 4.2f, 5.0f}, seed, 3), 5.0f);
                canvas.lay(p.at, blend(blend(tissue, color, 0.15f), times(plan.tone, {1.05f, 0.52f, 0.46f}), 0.35f + 0.35f * wobble) * (1.0f + 0.22f * net), a * s.opacity * 0.85f);
                canvas.rough(p.at, -0.45f, a * 0.8f), canvas.rise(p.at, a * (net * 0.8f - 0.2f + 0.5f * fine) * s.raised * 0.0016f);
            } else { // round: a dent with a rim
                const f32 a = 1.0f - smoothstep(0.84f, 0.96f, r), rim = saturate(1.0f - abs(r - 0.66f) * 5.0f);
                canvas.lay(p.at, blend(blend(tissue, color, 0.2f) * (0.72f + 0.42f * smoothstep(0.0f, 0.62f, r)), tissue * 1.2f, rim * 0.5f), a * s.opacity * 0.9f);
                canvas.rise(p.at, (rim * 0.6f - (1.0f - smoothstep(0.0f, 0.62f, r))) * s.raised * 0.0022f);
            }
            return;
        }
        if (picture) {
            if (abs(d.x) > 1.0f || abs(d.y) > 1.0f) return;
            const f32 wide = static_cast<f32>(picture->width), high = static_cast<f32>(picture->height), most = max(wide, high);
            const f32 x = d.x * 0.5f * most + wide * 0.5f - 0.5f, y = d.y * 0.5f * most + high * 0.5f - 0.5f;
            Vec3 sum{};
            f32 a = 0.0f;
            for (u32 k = 0; k < 4; ++k) {
                const i32 px = static_cast<i32>(floor(x)) + static_cast<i32>(k & 1), py = static_cast<i32>(floor(y)) + static_cast<i32>(k >> 1);
                if (px < 0 || py < 0 || px >= static_cast<i32>(picture->width) || py >= static_cast<i32>(picture->height)) continue;
                const f32 w = (k & 1 ? x - floor(x) : 1.0f - x + floor(x)) * (k >> 1 ? y - floor(y) : 1.0f - y + floor(y));
                const u8* const c = picture->at(static_cast<u32>(px), static_cast<u32>(py));
                const f32 alpha = static_cast<f32>(c[3]) / 255.0f * w;
                sum += colorFromSrgb8(c[0], c[1], c[2]).rgb() * alpha, a += alpha;
            }
            if (a <= 0.0f) return;
            a *= seen * ink * s.opacity;
            canvas.lay(p.at, blend(sum * (1.0f / max(a / (seen * ink * s.opacity), 1e-4f)), Vec3{0.10f, 0.17f, 0.17f}, s.faded * 0.4f), a);
            if (s.glow > 0.0f) canvas.glow(p.at, a * s.glow, s.motion);
            return;
        }
        Vec2 c = mask->sample(d, blur, around);
        if (scar) {
            const Vec2 wide = mask->soft(d, 0.10f, around);
            if (c.x + c.y + wide.x < 0.01f) return;
            if (s.mark == 16) { // open: wet and dark inside
                const f32 deep = smoothstep(0.55f, 0.95f, mask->soft(d, 0.05f, around).x);
                canvas.lay(p.at, times(plan.tone, {1.0f, 0.42f, 0.38f}), saturate(wide.x * 1.4f) * s.opacity * 0.65f);
                canvas.lay(p.at, blend(Vec3{0.34f, 0.022f, 0.018f}, Vec3{0.075f, 0.004f, 0.005f}, deep), c.x * s.opacity);
                canvas.lay(p.at, blend(Vec3{0.02f, 0.012f, 0.01f}, color, 0.2f), c.y * s.opacity);
                canvas.rough(p.at, -0.8f, c.x), canvas.rise(p.at, (wide.x * 0.5f - c.x * 1.2f) * (0.3f + s.raised) * 0.0018f);
                return;
            }
            const Vec3 line = blend(tissue, color, 0.22f);
            canvas.lay(p.at, times(plan.tone, {1.0f, 0.72f, 0.68f}), saturate(wide.x * 1.3f) * s.opacity * 0.45f);
            canvas.lay(p.at, line, c.x * s.opacity);
            canvas.lay(p.at, s.mark == 12 ? blend(Vec3{0.05f, 0.03f, 0.03f}, line, 0.35f) : times(plan.tone, {0.86f, 0.52f, 0.48f}), c.y * s.opacity * 0.85f); // stitches, or how it was laid
            // Thin ones are cut in, wide ones stand out
            const bool proud = s.mark == 15 || s.mark == 7 || s.mark == 12;
            canvas.rise(p.at, (proud ? c.x * 0.9f + c.y * 0.5f - wide.x * 0.25f : wide.x * 0.45f - c.x * 1.1f - c.y * 0.6f) * s.raised * 0.0016f);
            canvas.rough(p.at, -0.22f, c.x * s.opacity);
            return;
        }
        f32 a = seen * s.opacity * ink;
        if (s.worn > 0.0f) {
            const f32 gone = 0.5f + 0.5f * rough3(p.p * 95.0f, seed, 4) + 0.18f * chance3(p.p * 520.0f, seed + 3u);
            a *= smoothstep(s.worn * 0.95f - 0.10f, s.worn * 0.95f + 0.12f, gone * 1.05f + 0.02f);
        }
        if (c.x + c.y > 0.003f) {
            if (s.carved) {
                const Vec3 line = blend(tissue * 1.08f, color, 0.30f), second = blend(tissue * 0.9f, color2, 0.30f);
                canvas.lay(p.at, line, c.x * a * 0.9f), canvas.lay(p.at, second, c.y * a * 0.9f);
            } else {
                if (c.x > 0.0f) canvas.lay(p.at, aged, c.x * a);
                if (c.y > 0.0f) canvas.lay(p.at, aged2, c.y * a);
            }
            if (s.manner != Stamp::Manner::Ink) canvas.rough(p.at, 0.12f, (c.x + c.y) * a);
            if (s.glow > 0.0f) canvas.glow(p.at, saturate(c.x + c.y) * seen * s.glow * min(s.opacity * 1.2f, 1.0f), s.motion);
        }
        if (s.raised > 0.0f) {
            const Vec2 wide = mask->soft(d, 0.05f, around);
            if (wide.x + wide.y > 0.004f) canvas.rise(p.at, (wide.x + wide.y * 0.7f) * s.raised * seen * 0.0020f);
        }
    });
}

// --- All over the body -----------------------------------------------------------------------------------------------------------

// Places where people get tan, dirty or hurt, from 0 to 1
struct Spots {
    Vec3 p, n;
    Region region;
    f32 x;

    Spots(const Point& point) : p(point.p), n(point.n), region(point.region), x(abs(point.p.x)) {}
    Spots(Vec3 at, Vec3 normal, Region where) : p(at), n(normal), region(where), x(abs(at.x)) {}
    f32 ball(Vec3 middle, Vec3 wide) const {
        const Vec3 d{(x - middle.x) / wide.x, (p.y - middle.y) / wide.y, (p.z - middle.z) / wide.z};
        return 1.0f - smoothstep(0.35f, 1.0f, sqrt(dot(d, d)));
    }
    bool head() const { return region == Region::Head; }
    bool arm() const { return region == Region::ArmL || region == Region::ArmR; }
    bool hand() const { return region == Region::HandL || region == Region::HandR; }
    bool leg() const { return region == Region::LegL || region == Region::LegR; }
    bool foot() const { return region == Region::FootL || region == Region::FootR; }
    bool ear() const { return region == Region::EarL || region == Region::EarR; }
    f32 onArm() const { return dot(Vec3{x, p.y, p.z} - kArm.from, kArm.along); }
    f32 onLeg() const { return dot(Vec3{x, p.y, p.z} - kLeg.from, kLeg.along); }
    f32 cheeks() const { return ball({0.040f, 1.652f, -0.075f}, {0.034f, 0.030f, 0.050f}); }
    f32 nose() const { return ball({0.0f, 1.660f, -0.115f}, {0.022f, 0.024f, 0.030f}); }
    f32 forehead() const { return ball({0.0f, 1.735f, -0.090f}, {0.075f, 0.036f, 0.060f}); }
    f32 chin() const { return ball({0.0f, 1.600f, -0.095f}, {0.034f, 0.026f, 0.040f}); }
    f32 shoulders() const { return region == Region::Trunk || arm() ? smoothstep(1.30f, 1.40f, p.y) * smoothstep(0.05f, 0.13f, x) : 0.0f; }
    // The outer side of an arm or a leg, and the back of a hand
    f32 outer() const {
        const Vec3 out = arm() || hand() ? kArm.out : kLeg.out;
        return smoothstep(-0.35f, 0.5f, n.x * (p.x < 0.0f ? -1.0f : 1.0f) * out.x + n.y * out.y);
    }
};

struct Metric { // how a picture lies on a triangle
    Vec2 a;
    Vec3 origin, perX, perY;
};

class Splatter {
public:
    Splatter(const Layout& part, Canvas& canvas) : m_part(part), m_canvas(canvas), m_points(part.points(canvas.size())), m_me(canvas.claims().of(part)) {
        f32 sum = 0.0f;
        for (u32 t = 0; t < part.regions.size(); ++t) {
            if (part.regions[t] != Region::Other) {
                const Vec3 a = part.places[part.indices[t * 3]], b = part.places[part.indices[t * 3 + 1]], c = part.places[part.indices[t * 3 + 2]];
                sum += 0.5f * length(cross(b - a, c - a));
            }
            m_sums.push(sum);
        }
    }
    f32 area() const { return m_sums.empty() ? 0.0f : m_sums.back(); }

    // The same place for the same chance, whatever else is painted
    bool place(SplitMix64& chance, u32& triangle, Vec2& at, Vec3& p, Vec3& n) const {
        const f32 goal = chance.nextFloat() * area();
        f32 u = chance.nextFloat(), v = chance.nextFloat();
        if (area() <= 0.0f) return false;
        u32 low = 0, high = m_sums.size() - 1;
        while (low < high) {
            const u32 middle = (low + high) / 2;
            if (m_sums[middle] <= goal) low = middle + 1;
            else high = middle;
        }
        triangle = low;
        if (u + v > 1.0f) u = 1.0f - u, v = 1.0f - v;
        const u32* const i = &m_part.indices[low * 3];
        p = m_part.places[i[0]] + (m_part.places[i[1]] - m_part.places[i[0]]) * u + (m_part.places[i[2]] - m_part.places[i[0]]) * v;
        n = normalize(m_part.normals[i[0]] + (m_part.normals[i[1]] - m_part.normals[i[0]]) * u + (m_part.normals[i[2]] - m_part.normals[i[0]]) * v);
        at = m_part.charts[i[0]] + (m_part.charts[i[1]] - m_part.charts[i[0]]) * u + (m_part.charts[i[2]] - m_part.charts[i[0]]) * v;
        return true;
    }
    // A spot of some millimeters: todo(point of the picture, how far from its middle: 0 to 1, the way there in the space of the picture)
    template <typename Do>
    void spot(u32 triangle, Vec2 at, f32 radius, Do&& todo) const {
        const f32 size = static_cast<f32>(m_canvas.size());
        const u32* const i = &m_part.indices[triangle * 3];
        const Vec2 a = m_part.charts[i[0]] * size, b = m_part.charts[i[1]] * size - a, c = m_part.charts[i[2]] * size - a;
        const Vec3 e = m_part.places[i[1]] - m_part.places[i[0]], f = m_part.places[i[2]] - m_part.places[i[0]];
        const f32 area = b.x * c.y - c.x * b.y;
        if (abs(area) < 1e-6f) return;
        const Vec3 perX = (e * c.y - f * b.y) * (1.0f / area), perY = (f * b.x - e * c.x) * (1.0f / area);
        const f32 xx = dot(perX, perX), xy = dot(perX, perY), yy = dot(perY, perY);
        // Smaller than a point it would be lost by luck
        const f32 wide = max(radius, 0.62f * sqrt(max(min(xx, yy), 1e-12f)));
        const Vec2 middle = at * size;
        const f32 det = max(xx * yy - xy * xy, 1e-16f), rx = wide * sqrt(yy / det), ry = wide * sqrt(xx / det);
        if (rx > 90.0f || ry > 90.0f) return;
        const i32 first = static_cast<i32>(m_canvas.claims().from), last = static_cast<i32>(min(m_canvas.claims().to, 1u << 20));
        for (i32 y = max(static_cast<i32>(middle.y - ry - 1.0f), first); y <= static_cast<i32>(middle.y + ry + 1.0f) && y < last; ++y) {
            if (y < static_cast<i32>(m_points.y) || y >= static_cast<i32>(m_points.y + m_points.high)) continue;
            for (i32 x = static_cast<i32>(middle.x - rx - 1.0f); x <= static_cast<i32>(middle.x + rx + 1.0f); ++x) {
                if (x < static_cast<i32>(m_points.x) || x >= static_cast<i32>(m_points.x + m_points.wide)) continue;
                if (m_canvas.claims().who[static_cast<u32>(y) * m_canvas.size() + static_cast<u32>(x)] != m_me) continue;
                const f32 dx = static_cast<f32>(x) + 0.5f - middle.x, dy = static_cast<f32>(y) + 0.5f - middle.y;
                const f32 r = sqrt(max(xx * dx * dx + 2.0f * xy * dx * dy + yy * dy * dy, 0.0f)) / wide;
                if (r < 1.35f) todo(static_cast<u32>(y) * m_canvas.size() + static_cast<u32>(x), r, perX * dx + perY * dy);
            }
        }
    }

private:
    const Layout& m_part;
    Canvas& m_canvas;
    const Layout::Points& m_points;
    u8 m_me;
    Array<f32> m_sums;
};

f32 disc(f32 r, f32 hard) { return 1.0f - smoothstep(hard, 1.0f + (1.0f - hard) * 0.3f, r); }

void paintSpots(const Plan& plan, const Layout& part, Canvas& canvas) {
    const Splatter splatter(part, canvas);
    const Vec3 tone = plan.tone;
    const bool head = part.sheet == Sheet::Head;
    const f32 area = splatter.area();
    u32 triangle = 0;
    Vec2 at;
    Vec3 p, n;
    // Each kind of spot has a row of its own of chances: more of them are the same ones, and some besides
    const auto many = [&](u32 kind, f32 perArea, f32 most, auto&& weight, auto&& todo) {
        SplitMix64 chance(hashCombine(plan.seed * 2654435761ull + kind, head ? 7u : 3u));
        const u32 count = static_cast<u32>(min(perArea * area, most) + 0.5f);
        for (u32 i = 0; i < count; ++i) {
            const bool there = splatter.place(chance, triangle, at, p, n);
            const f32 luck = chance.nextFloat(), a = chance.nextFloat(), b = chance.nextFloat();
            if (!there) return;
            const Spots s(p, n, part.regions[triangle]);
            if (luck < weight(s)) todo(s, a, b);
        }
    };

    const f32 freckles = head ? plan.freckles : plan.frecklesBody;
    if (freckles > 0.0f) {
        const Vec3 brown = times(tone, {0.52f, 0.31f, 0.21f});
        const f32 much = 0.25f + 0.75f * freckles;
        many(1, head ? 44000.0f * freckles * (0.5f + 0.5f * freckles) : 5200.0f * freckles, 9000.0f, [&](const Spots& s) {
            if (s.head()) return s.p.y < 1.57f ? plan.frecklesBody * 0.25f : max(max(s.cheeks(), s.nose()) , 0.35f * freckles * (0.35f + 0.65f * s.forehead()) * smoothstep(0.02f, -0.05f, s.p.z));
            if (s.region == Region::Trunk) return max(s.shoulders(), 0.75f * smoothstep(1.18f, 1.38f, s.p.y));
            if (s.arm()) return (0.35f + 0.65f * s.outer()) * (s.onArm() < 0.12f ? 1.0f : 0.75f);
            return s.hand() ? 0.5f * s.outer() : s.leg() ? 0.22f + 0.2f * s.outer() : s.ear() ? 0.5f : 0.05f;
        }, [&](const Spots&, f32 a, f32 b) {
            const f32 radius = (head ? 0.0009f + 0.0012f * a * a : 0.0015f + 0.0022f * a * a) * (0.85f + 0.3f * freckles);
            splatter.spot(triangle, at, radius, [&](u32 i, f32 r, Vec3) { canvas.lay(i, brown, disc(r, 0.40f) * (0.45f + 0.50f * b) * much); });
        });
    }
    const f32 old = plan.ageSpots;
    if (old > 0.0f) {
        const Vec3 brown = times(tone, {0.60f, 0.43f, 0.32f});
        many(2, (head ? 5200.0f : 3000.0f) * old, 2600.0f, [&](const Spots& s) {
            if (s.head()) return max(0.55f * smoothstep(0.03f, 0.06f, s.x) * smoothstep(0.04f, -0.04f, s.p.z), max(0.6f * s.forehead(), 0.7f * smoothstep(1.745f, 1.79f, s.p.y)));
            return s.hand() ? s.outer() * 2.2f : s.arm() ? s.outer() * smoothstep(0.24f, 0.40f, s.onArm()) : s.region == Region::Trunk ? 0.30f * smoothstep(1.30f, 1.42f, s.p.y) : 0.08f;
        }, [&](const Spots&, f32 a, f32 b) {
            const f32 radius = 0.0017f + 0.0042f * a * a * a;
            splatter.spot(triangle, at, radius, [&](u32 i, f32 r, Vec3 d) { canvas.lay(i, brown, disc(r * (1.0f + 0.35f * chance3((p + d) * 420.0f, plan.seed)), 0.6f) * (0.45f + 0.45f * b) * (0.6f + 0.4f * old)); });
        });
    }
    if (plan.moles > 0.0f) {
        const Vec3 brown = times(tone, {0.34f, 0.20f, 0.15f});
        many(3, head ? 170.0f * plan.moles : 40.0f * plan.moles, 90.0f, [&](const Spots& s) { return s.head() ? s.p.z < 0.0f || s.p.y < 1.57f ? 0.8f : 0.2f : s.foot() ? 0.1f : 0.8f; }, [&](const Spots&, f32 a, f32 b) {
            const f32 radius = (head ? 0.0012f : 0.0019f) + 0.0019f * a * a;
            splatter.spot(triangle, at, radius, [&](u32 i, f32 r, Vec3) { canvas.lay(i, brown * (0.7f + 0.6f * b), disc(r, 0.7f) * 0.92f), canvas.rise(i, saturate(1.0f - r) * 0.0005f * b); });
        });
    }
    if (plan.blemishes > 0.0f || plan.acne > 0.0f) {
        const auto where = [&](const Spots& s) {
            if (s.head()) return s.p.y < 1.57f ? 0.2f : max(max(s.cheeks(), s.chin()), max(0.8f * s.forehead(), 0.6f * s.nose()));
            return s.region == Region::Trunk && s.p.y > 1.22f ? s.n.z > 0.0f ? 0.7f : 0.4f : s.arm() && s.onArm() < 0.14f ? 0.3f : 0.0f;
        };
        many(4, (head ? 420.0f : 26.0f) * plan.blemishes, 60.0f, where, [&](const Spots&, f32 a, f32 b) {
            const f32 radius = 0.0022f + 0.0026f * a;
            splatter.spot(triangle, at, radius, [&](u32 i, f32 r, Vec3) { canvas.lay(i, times(tone, {0.92f, 0.52f, 0.46f}), disc(r, 0.10f) * (0.45f + 0.35f * b)); });
        });
        many(5, (head ? 5200.0f : 420.0f) * plan.acne, 900.0f, where, [&](const Spots&, f32 a, f32 b) {
            const f32 radius = 0.0013f + 0.0017f * a;
            splatter.spot(triangle, at, radius * 2.1f, [&](u32 i, f32 r, Vec3) { canvas.lay(i, times(tone, {0.98f, 0.55f, 0.50f}), disc(r, 0.05f) * 0.62f); });
            splatter.spot(triangle, at, radius, [&](u32 i, f32 r, Vec3) {
                canvas.lay(i, times(tone, {0.95f, 0.36f, 0.32f}), disc(r, 0.55f) * (0.55f + 0.35f * b));
                if (b > 0.55f) canvas.lay(i, blend(tone, Vec3{0.80f, 0.70f, 0.50f}, 0.6f), disc(r * 2.6f, 0.4f) * 0.85f);
                canvas.rise(i, saturate(1.0f - r) * 0.0007f), canvas.rough(i, -0.2f, disc(r, 0.5f));
            });
        });
    }
}

// Drops, splashes and cuts: larger things that begin at a spot
void paintHurts(const Plan& plan, const Layout& part, Canvas& canvas) {
    const Splatter splatter(part, canvas);
    const Vec3 tone = plan.tone;
    const bool head = part.sheet == Sheet::Head;
    const f32 area = splatter.area();
    u32 triangle = 0;
    Vec2 at;
    Vec3 p, n;
    const auto some = [&](u32 kind, f32 count, auto&& weight, auto&& todo) {
        SplitMix64 chance(hashCombine(plan.seed * 2654435761ull + kind, head ? 11u : 5u));
        // The first so many whose place is right; the last one comes slowly
        f32 left = count;
        for (u32 tries = 0; tries < 400 && left > 0.0f; ++tries) {
            const bool there = splatter.place(chance, triangle, at, p, n);
            const f32 luck = chance.nextFloat(), a = chance.nextFloat(), b = chance.nextFloat(), c = chance.nextFloat();
            if (!there) return;
            const Spots s(p, n, part.regions[triangle]);
            if (luck >= weight(s)) continue;
            todo(s, a, b, c, min(left, 1.0f));
            left -= 1.0f;
        }
    };
    const f32 whole = head ? 1.0f : saturate(area / 1.5f); // of a body of which only the hands are seen, few

    if (plan.bruises > 0.0f) {
        some(20, (head ? 4.0f : 24.0f * whole) * plan.bruises, [](const Spots& s) { return s.head() ? max(s.cheeks(), 0.6f * s.ball({0.036f, 1.70f, -0.085f}, {0.03f, 0.022f, 0.04f})) + 0.2f * s.chin() : s.foot() ? 0.1f : s.leg() ? 0.7f : 0.6f; }, [&](const Spots&, f32 a, f32 b, f32 c, f32 much) {
            const Vec3 middle = p;
            const f32 radius = head ? 0.015f + 0.015f * a : 0.022f + 0.034f * a;
            const u32 seed = plan.seed + static_cast<u32>(b * 9999.0f);
            const Vec3 core = blend(times(tone, {0.40f, 0.24f, 0.42f}), times(tone, {0.55f, 0.20f, 0.24f}), c), rim = times(tone, {0.80f, 0.72f, 0.38f});
            eachPoint(part, canvas.claims(), Within{middle, radius * 1.2f}, [&](const Point& q) {
                const f32 r = length(q.p - middle) / radius * (1.0f + 0.5f * rough3(q.p * (0.7f / radius), seed, 3));
                const f32 inside = smoothstep(0.80f, 0.30f, r);
                canvas.lay(q.at, blend(rim, core, inside), smoothstep(1.0f, 0.55f, r) * (0.60f + 0.30f * plan.bruises) * much);
            });
        });
    }
    // Cuts, and what runs out of them
    const auto trickle = [&](Vec3 from, f32 length_, f32 wide, u32 seed, f32 much) {
        eachPoint(part, canvas.claims(), Within{from - Vec3{0, length_ * 0.5f, 0}, length_ * 0.6f + 0.02f}, [&](const Point& q) {
            const Vec3 d = q.p - from;
            const f32 down = -d.y / length_;
            if (down < -0.05f || down > 1.05f || dot(q.n, n) < -0.2f) return;
            const f32 swing = wide * 2.2f * chance3(Vec3{q.p.y * 55.0f, 0.5f, 0.5f}, seed), aside = sqrt((d.x - swing) * (d.x - swing) + d.z * d.z * 0.15f);
            const f32 thick = wide * (down > 0.88f ? 1.35f : 0.75f + 0.25f * chance3(Vec3{q.p.y * 130.0f, 2.5f, 0.5f}, seed));
            const f32 a = (1.0f - smoothstep(thick * 0.75f, thick * 1.15f, aside)) * smoothstep(1.03f, 0.97f, down) * smoothstep(-0.05f, 0.0f, down) * much;
            canvas.lay(q.at, Vec3{0.20f, 0.008f, 0.008f}, a * 0.94f), canvas.rough(q.at, -0.75f, a), canvas.rise(q.at, a * 0.0003f);
        });
    };
    if (plan.wounds > 0.0f) {
        some(21, (head ? 4.0f : 20.0f * whole) * plan.wounds, [](const Spots& s) { return s.head() ? max(s.cheeks(), max(s.forehead(), 0.5f * s.chin())) : s.foot() ? 0.05f : 0.6f; }, [&](const Spots&, f32 a, f32 b, f32 c, f32 much) {
            const Vec3 middle = p, up = abs(n.y) > 0.8f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
            const Vec3 right = normalize(cross(up, n)), above = cross(n, right);
            const f32 turn = (b - 0.5f) * 2.6f, half = (head ? 0.010f : 0.018f) + (head ? 0.013f : 0.026f) * a, wide = half * (0.10f + 0.08f * c);
            const Vec3 along = right * cos(turn) + above * sin(turn), aside = cross(n, along);
            const u32 seed = plan.seed * 3u + static_cast<u32>(a * 9999.0f);
            eachPoint(part, canvas.claims(), Within{middle, half * 1.3f}, [&](const Point& q) {
                const Vec3 d = q.p - middle;
                const f32 t = dot(d, along) / half, s = dot(d, aside) + half * 0.10f * chance3(Vec3{t * 3.0f, 0.5f, 7.5f}, seed);
                if (abs(t) > 1.15f) return;
                const f32 gape = wide * sqrt(max(1.0f - t * t, 0.0f)) * much, off = abs(s) - gape, soft = 0.0008f;
                canvas.lay(q.at, times(tone, {0.98f, 0.44f, 0.40f}), (1.0f - smoothstep(0.0f, half * 0.24f + 0.002f, off)) * smoothstep(1.15f, 0.9f, abs(t)) * 0.7f * much);
                const f32 in = 1.0f - smoothstep(-soft, soft, off);
                canvas.lay(q.at, blend(Vec3{0.30f, 0.016f, 0.014f}, Vec3{0.055f, 0.003f, 0.004f}, smoothstep(0.0f, -gape * 0.9f, off)), in);
                canvas.rough(q.at, -0.8f, in), canvas.rise(q.at, -in * 0.0009f + (1.0f - smoothstep(0.0f, 0.004f, abs(off))) * 0.0004f);
            });
            if (plan.wounds > 0.35f) trickle(middle, (0.012f + 0.05f * c) * (head ? 0.6f : 1.0f), head ? 0.0011f : 0.0020f, seed, much);
        });
    }
    if (plan.blood > 0.0f) {
        const f32 wet = plan.blood;
        const u32 seed = plan.seed * 5u + 17u;
        // Sprayed from one side
        eachPoint(part, canvas.claims(), everything, [&](const Point& q) {
            const f32 field = rough3(q.p * 19.0f, seed, 5) + 0.30f * chance3(q.p * 75.0f, seed + 5u) - 0.10f * q.n.z;
            const f32 edge = 0.95f - 0.55f * wet * wet - 0.15f * wet;
            const f32 a = smoothstep(edge, edge + 0.07f, field);
            if (a <= 0.0f) return;
            const f32 thick = smoothstep(edge, edge + 0.45f, field);
            canvas.lay(q.at, blend(Vec3{0.30f, 0.012f, 0.010f}, Vec3{0.10f, 0.004f, 0.005f}, thick), a * 0.92f), canvas.rough(q.at, -0.55f, a);
        });
        some(22, (head ? 26.0f : 130.0f) * wet, [](const Spots&) { return 0.9f; }, [&](const Spots&, f32 a, f32 b, f32, f32 much) {
            splatter.spot(triangle, at, 0.0012f + 0.0042f * a * a * a, [&](u32 i, f32 r, Vec3) { canvas.lay(i, Vec3{0.24f, 0.009f, 0.008f} * (0.6f + 0.6f * b), disc(r, 0.7f) * much * 0.95f), canvas.rough(i, -0.6f, disc(r, 0.7f)); });
        });
        some(23, (head ? 4.0f : 9.0f) * wet, [](const Spots& s) { return s.head() ? s.p.y > 1.64f && s.p.z < -0.03f ? 0.8f : 0.0f : s.foot() ? 0.0f : 0.4f; }, [&](const Spots&, f32 a, f32 b, f32, f32 much) { trickle(p, 0.03f + 0.07f * a * (head ? 0.6f : 1.0f), 0.0013f + 0.0013f * b, seed + static_cast<u32>(a * 999.0f), much); });
    }
    if (plan.sweat > 0.0f) {
        const f32 wet = plan.sweat;
        eachPoint(part, canvas.claims(), everything, [&](const Point& q) {
            const f32 a = wet * smoothstep(-0.5f, 0.4f, rough3(q.p * 16.0f, plan.seed + 77u, 3) + wet - 0.5f);
            canvas.rough(q.at, -0.62f, a);
        });
        some(24, (head ? 150.0f : 330.0f) * wet, [](const Spots& s) { return s.head() ? max(max(s.forehead(), 0.5f * s.cheeks()), max(0.7f * s.ball({0.07f, 1.70f, -0.05f}, {0.03f, 0.05f, 0.05f}), s.p.y < 1.57f ? 0.5f : 0.15f)) : s.region == Region::Trunk ? 0.75f : 0.3f; }, [&](const Spots&, f32 a, f32 b, f32, f32 much) {
            const f32 radius = head ? 0.0009f + 0.0011f * a * a : 0.0015f + 0.0017f * a * a;
            splatter.spot(triangle, at, radius, [&](u32 i, f32 r, Vec3 d) {
                canvas.rise(i, sqrt(saturate(1.0f - r * r)) * radius * 0.55f), canvas.rough(i, -0.95f, disc(r, 0.8f));
                // A dark rim below and a spark above: so it is a drop in a drawing too
                const f32 high = d.y / radius;
                canvas.lay(i, tone * 0.62f, disc(r, 0.8f) * smoothstep(0.1f, -0.7f, high) * 0.45f * much), canvas.lay(i, Vec3{0.95f, 0.97f, 1.0f}, (1.0f - smoothstep(0.22f, 0.45f, length(d - Vec3{0, radius * 0.38f, 0}) / radius)) * 0.85f * much);
            });
            if (b > 0.78f && !head) {
                const Vec3 from = p;
                eachPoint(part, canvas.claims(), Within{from - Vec3{0, 0.02f, 0}, 0.03f}, [&](const Point& q) {
                    const Vec3 d = q.p - from;
                    if (d.y > 0.0f || d.y < -0.045f) return;
                    canvas.rough(q.at, -0.9f, 1.0f - smoothstep(radius * 0.4f, radius * 0.7f, abs(d.x) + abs(d.z) * 0.3f));
                });
            }
        });
    }
}

// What goes over all of it, point by point
void paintAllOver(const Plan& plan, const Layout& part, Canvas& canvas) {
    const Vec3 tone = plan.tone;
    const u32 seed = plan.seed;
    const bool head = part.sheet == Sheet::Head;
    const Vec3 patch = linearOf(plan.discolorationColor), rot = linearOf(plan.corruptionColor), pattern = linearOf(plan.patternColor), light = linearOf(plan.patternGlowColor), marks = linearOf(plan.marksColor);
    const bool simple = plan.discoloration <= 0.0f && plan.sunDamage <= 0.0f && plan.sunburn <= 0.45f && plan.acne <= 0.0f && plan.veins <= 0.0f && plan.stretch <= 0.0f && !plan.pattern && plan.corruption <= 0.0f && !plan.marks;
    if (simple) return;
    // Designs that patterns are made of
    eachPoint(part, canvas.claims(), everything, [&](const Point& q) {
        const Spots s(q);
        const Vec3 even{s.x, q.p.y, q.p.z}; // the same on both sides
        if (plan.sunDamage > 0.0f) {
            const f32 w = s.head() ? s.p.y < 1.56f ? 0.55f : max(max(s.cheeks(), s.forehead()), max(s.nose(), 0.35f)) : s.shoulders() * 0.9f + (s.arm() ? s.outer() * 0.6f : s.hand() ? s.outer() * 0.9f : s.region == Region::Trunk ? 0.5f * smoothstep(1.26f, 1.40f, s.p.y) : 0.12f);
            const f32 blot = smoothstep(-0.05f, 0.38f, rough3(q.p * 62.0f, seed + 21u, 4) + 0.35f * plan.sunDamage - 0.12f);
            canvas.lay(q.at, times(tone, {0.74f, 0.50f, 0.36f}), blot * w * plan.sunDamage * 0.80f);
            canvas.rough(q.at, 0.2f, w * plan.sunDamage * 0.6f);
        }
        if (plan.sunburn > 0.45f) { // it peels
            const f32 w = s.head() ? max(s.nose(), max(0.7f * s.cheeks(), 0.8f * s.forehead())) : s.shoulders();
            const f32 much = smoothstep(0.45f, 1.0f, plan.sunburn) * w, field = rough3(q.p * 90.0f, seed + 27u, 3), edge = 0.55f - 0.42f * much;
            const f32 a = smoothstep(edge, edge + 0.05f, field) * step(0.05f, much);
            canvas.lay(q.at, blend(tone, Vec3{0.80f, 0.62f, 0.55f}, 0.45f), a * 0.7f), canvas.rise(q.at, a * 0.0002f), canvas.rough(q.at, 0.4f, a);
        }
        if (plan.acne > 0.35f && head) canvas.lay(q.at, times(tone, {0.98f, 0.62f, 0.56f}), max(s.cheeks(), 0.7f * s.chin()) * (0.55f + 0.45f * rough3(q.p * 70.0f, seed + 29u, 2)) * (plan.acne - 0.35f) * 0.8f);
        if (plan.discoloration > 0.0f) {
            // Around eyes, mouth, on hands, knees and feet first, about the same on both sides
            const f32 likes = s.head() ? 0.35f * max(s.ball({0.036f, 1.69f, -0.08f}, {0.035f, 0.03f, 0.05f}), s.chin()) : s.hand() || s.foot() ? 0.28f : 0.0f;
            const f32 field = rough3(blend(even, q.p, 0.25f) * 10.5f, seed + 31u, 5) + likes, edge = 0.62f - 1.05f * plan.discoloration;
            const f32 a = smoothstep(edge, edge + 0.035f, field);
            canvas.lay(q.at, patch * (1.0f + 0.05f * chance3(q.p * 200.0f, seed)), a * 0.92f);
        }
        if (plan.veins > 0.0f) {
            f32 w = s.head() ? s.p.y < 1.58f ? 0.6f * smoothstep(0.02f, 0.045f, s.x) : 0.9f * s.ball({0.072f, 1.725f, -0.045f}, {0.03f, 0.045f, 0.05f}) : s.hand() ? s.outer() : s.arm() ? smoothstep(0.16f, 0.30f, s.onArm()) * 0.9f + 0.25f : s.foot() ? 0.9f : s.leg() ? 0.35f + 0.3f * smoothstep(0.45f, 0.65f, s.onLeg()) : 0.14f;
            w = saturate(w * (0.3f + 1.1f * plan.veins));
            if (w > 0.02f) {
                // Long along the limb
                const Vec3 a = s.arm() || s.hand() ? kArm.along : s.leg() ? kLeg.along : Vec3{0, 1, 0};
                const Vec3 b = even - a * (dot(even, a) * 0.66f);
                const f32 one = rough3(b * 26.0f, seed + 41u, 2), two = rough3(b * 55.0f + Vec3{4, 0, 9}, seed + 43u, 2);
                const f32 line = max(ridge(one, 13.0f), 0.62f * ridge(two, 11.0f) * smoothstep(0.35f, 0.0f, abs(one)));
                const f32 v = smoothstep(0.15f, 0.8f, line) * w;
                canvas.lay(q.at, blend(times(tone, {0.62f, 0.78f, 0.90f}), Vec3{0.16f, 0.20f, 0.30f}, 0.22f), v * 0.85f), canvas.rise(q.at, v * 0.0010f);
            }
        }
        if (plan.stretch > 0.0f && !s.head()) {
            const f32 hips = s.region == Region::Trunk ? smoothstep(1.16f, 1.05f, s.p.y) * smoothstep(0.05f, 0.10f, s.x) + 0.8f * s.ball({0.17f, 1.36f, -0.05f}, {0.05f, 0.07f, 0.08f}) : 0.0f;
            const f32 w = s.leg() ? smoothstep(0.30f, 0.18f, s.onLeg()) : s.arm() ? smoothstep(0.17f, 0.09f, s.onArm()) * 0.9f : s.region == Region::Trunk ? hips : 0.0f;
            if (w > 0.02f) {
                // Short lines beside each other, each a little bent
                const Vec3 a = s.arm() ? kArm.along : s.leg() ? kLeg.along : Vec3{0.0f, 0.85f, 0.35f};
                const Vec3 b = q.p - a * (dot(q.p, a) * 0.80f);
                const f32 one = chance3(b * 95.0f, seed + 51u), hold = chance3(q.p * 24.0f, seed + 53u);
                const f32 v = smoothstep(0.45f, 0.95f, ridge(one, 5.0f)) * smoothstep(0.35f - 0.8f * plan.stretch, 0.55f - 0.8f * plan.stretch, hold) * w;
                const Vec3 silver = blend(tone, luminance(tone) > 0.25f ? times(tone, {1.0f, 0.70f, 0.70f}) : tone * 1.7f, 0.8f);
                canvas.lay(q.at, silver, v * 0.80f), canvas.rise(q.at, -v * 0.0005f), canvas.rough(q.at, -0.25f, v);
            }
        }

        // Unnatural skin
        const f32 angle = q.tile.x * 10.0f, down = q.tile.y * 10.0f; // around the limb and down it, as Layout says
        const auto lay = [&](f32 a, f32 hot) {
            if (a <= 0.004f) return;
            const f32 g = plan.patternGlow * hot;
            canvas.lay(q.at, blend(pattern, light, saturate(g * 1.4f)), saturate(a) * (0.25f + 0.75f * plan.patternMuch));
            if (g > 0.0f) canvas.glow(q.at, saturate(a) * g * (0.4f + 0.6f * plan.patternMuch), 0);
        };
        switch (plan.pattern) {
            case 1: { // veined
                const f32 one = rough3(even * 13.0f, seed + 61u, 4), two = rough3(even * 31.0f, seed + 63u, 3);
                lay(max(smoothstep(0.35f, 0.75f, ridge(one, 8.0f)), 0.75f * smoothstep(0.35f, 0.8f, ridge(two, 7.0f)) * smoothstep(0.42f, 0.10f, abs(one))), 1.0f);
                break;
            }
            case 2: { // marbled
                const f32 bend = rough3(q.p * 7.0f, seed + 65u, 4), band = sin((q.p.y * 34.0f + q.p.x * 11.0f + bend * 9.0f));
                lay(smoothstep(0.15f, 0.75f, band) * 0.65f + smoothstep(0.80f, 0.98f, 1.0f - abs(sin(q.p.y * 17.0f + q.p.z * 15.0f + bend * 11.0f))) * 0.6f, 0.7f);
                break;
            }
            case 3: { // flames, from hands and feet and up the back and the face
                const f32 from = s.arm() ? (kWrist - s.onArm()) / 0.42f : s.leg() ? (kAnkle - s.onLeg()) / 0.62f : s.hand() || s.foot() ? -0.2f : s.head() ? (s.p.y - 1.57f) / 0.21f : (s.p.y - 0.80f) / 0.62f;
                const f32 tongue = 0.55f + 0.45f * sin(angle * (s.region == Region::Trunk ? 9.0f : 5.0f) + 1.6f * chance3(q.p * 14.0f, seed + 67u)) + 0.45f * rough3(Vec3{even.x * 30.0f, even.y * 9.0f, even.z * 30.0f}, seed + 69u, 3);
                const f32 edge = from - 0.75f * tongue, foot = s.head() ? smoothstep(-0.16f, 0.02f, from - 0.10f * tongue) : 1.0f;
                lay((1.0f - smoothstep(-0.03f, 0.05f, edge)) * foot, smoothstep(-0.55f, 0.0f, edge));
                break;
            }
            case 4: { // cracks
                f32 first = 9.0f, second = 9.0f;
                const Vec3 at = q.p * 21.0f + Vec3{chance3(q.p * 40.0f, seed + 71u), chance3(q.p * 40.0f, seed + 72u), 0} * 0.25f, cell{floor(at.x), floor(at.y), floor(at.z)};
                for (i32 k = 0; k < 27; ++k) {
                    const Vec3 c = cell + Vec3{static_cast<f32>(k % 3 - 1), static_cast<f32>(k / 3 % 3 - 1), static_cast<f32>(k / 9 - 1)};
                    const i32 x = static_cast<i32>(c.x), y = static_cast<i32>(c.y), z = static_cast<i32>(c.z);
                    const Vec3 to = c + Vec3{0.5f + 0.45f * corner(x, y, z, seed + 73u), 0.5f + 0.45f * corner(x, y, z, seed + 74u), 0.5f + 0.45f * corner(x, y, z, seed + 75u)} - at;
                    const f32 d = dot(to, to);
                    if (d < first) second = first, first = d;
                    else if (d < second) second = d;
                }
                const f32 gap = sqrt(second) - sqrt(first), hold = smoothstep(-0.35f, 0.15f, rough3(q.p * 7.0f, seed + 77u, 2));
                const f32 a = (1.0f - smoothstep(0.03f, 0.09f, gap)) * hold;
                lay(a, 1.0f), canvas.rise(q.at, -(1.0f - smoothstep(0.02f, 0.14f, gap)) * hold * 0.0008f);
                break;
            }
            case 5: { // stars: points of light, some of them large
                const Vec3 at = q.p * 34.0f, cell{floor(at.x + 0.5f), floor(at.y + 0.5f), floor(at.z + 0.5f)};
                const i32 x = static_cast<i32>(cell.x), y = static_cast<i32>(cell.y), z = static_cast<i32>(cell.z);
                const f32 luck = corner(x, y, z, seed + 81u) * 0.5f + 0.5f;
                const f32 r = length(at - cell - Vec3{corner(x, y, z, seed + 82u), corner(x, y, z, seed + 83u), corner(x, y, z, seed + 84u)} * 0.2f);
                const f32 wide = 0.05f + 0.13f * luck * luck;
                lay(0.55f * smoothstep(-0.25f, 0.45f, rough3(q.p * 9.0f, seed + 85u, 4)), 0.0f); // a night
                const f32 shines = saturate(1.0f - smoothstep(wide, wide + 0.06f, r) + 0.5f * luck * smoothstep(0.35f, 0.0f, r) * smoothstep(0.035f, 0.0f, min(abs(at.x - cell.x), abs(at.y - cell.y))));
                canvas.lay(q.at, blend(blend(light, pattern, 1.0f - saturate(plan.patternGlow * 2.0f)), Vec3{1, 1, 1}, 0.72f), shines * (0.35f + 0.65f * plan.patternMuch));
                if (plan.patternGlow > 0.0f) canvas.glow(q.at, shines * plan.patternGlow, 0);
                break;
            }
            case 7: { // stripes of a tiger
                const f32 bend = 0.7f * rough3(even * 16.0f, seed + 87u, 3), band = sin(down * 7.0f + bend * 2.6f), from = s.region == Region::Trunk ? smoothstep(0.5f, 1.3f, abs(angle)) : s.head() ? smoothstep(0.35f, 0.9f, abs(angle)) : smoothstep(2.9f, 1.7f, abs(angle));
                lay(smoothstep(0.55f - 0.25f * from, 0.75f - 0.25f * from, band + 0.35f * bend) * smoothstep(0.05f, 0.35f, from), 1.0f);
                break;
            }
            case 8: { // spots of a leopard
                f32 first = 9.0f;
                f32 luck = 0.0f;
                const Vec3 at = q.p * 26.0f, cell{floor(at.x), floor(at.y), floor(at.z)};
                for (i32 k = 0; k < 27; ++k) {
                    const Vec3 c = cell + Vec3{static_cast<f32>(k % 3 - 1), static_cast<f32>(k / 3 % 3 - 1), static_cast<f32>(k / 9 - 1)};
                    const i32 x = static_cast<i32>(c.x), y = static_cast<i32>(c.y), z = static_cast<i32>(c.z);
                    const Vec3 to = c + Vec3{0.5f + 0.35f * corner(x, y, z, seed + 91u), 0.5f + 0.35f * corner(x, y, z, seed + 92u), 0.5f + 0.35f * corner(x, y, z, seed + 93u)} - at;
                    if (const f32 d = dot(to, to); d < first) first = d, luck = corner(x, y, z, seed + 94u);
                }
                const f32 r = sqrt(first) + 0.09f * chance3(q.p * 90.0f, seed + 95u), wide = 0.34f + 0.10f * luck;
                const f32 ring = smoothstep(wide + 0.03f, wide - 0.02f, r) * (1.0f - 0.75f * smoothstep(wide * 0.55f, wide * 0.40f, r));
                lay(ring * smoothstep(-0.55f, -0.35f, luck), 1.0f);
                break;
            }
            default: break;
        }
        if (plan.corruption > 0.0f) {
            // From the ends of the limbs, and in veins ahead of itself; at last over the trunk to the face
            const f32 way = s.hand() ? 0.02f : s.arm() ? 0.06f + (kWrist - s.onArm()) * 1.0f : s.foot() ? 0.03f : s.leg() ? 0.06f + (kAnkle - s.onLeg()) * 0.72f : s.head() ? 0.62f + max(s.p.y - 1.50f, 0.0f) * 1.3f : 0.56f + 0.35f * smoothstep(0.17f, 0.0f, s.x);
            const f32 reach = plan.corruption * 1.22f, field = rough3(even * 24.0f, seed + 101u, 4) * 0.10f;
            const f32 a = smoothstep(0.05f, -0.03f, way + field - reach);
            const f32 creeps = smoothstep(0.40f, 0.8f, ridge(rough3(even * 28.0f, seed + 103u, 3), 7.0f)) * smoothstep(0.20f, 0.02f, way + field - reach);
            canvas.lay(q.at, rot * (1.0f + 0.25f * field * 10.0f), max(a, creeps * 0.85f) * 0.94f);
            canvas.rough(q.at, -0.12f, a);
        }

        if (plan.marks && plan.marks != 4) {
            f32 a = 0.0f;
            const f32 thin = head ? 0.0011f : 0.0019f; // half the width of a line
            const auto line = [&](f32 meters) { return 1.0f - smoothstep(thin * 0.7f, thin * 1.5f, abs(meters)); };
            const bool limb = s.arm() || s.leg() || s.hand() || s.foot();
            const f32 radius = s.arm() ? 0.043f : s.hand() ? 0.03f : s.leg() ? 0.062f : s.head() ? 0.075f : 0.125f;
            const f32 side = abs(angle);
            if (plan.marks == 1) { // lines that flow down the limbs and over the chest
                const f32 swing = 0.22f * sin(down * 2.2f) + 0.10f * sin(down * 5.1f + 1.0f);
                if (limb) a = max(line((angle - 0.55f - swing) * radius), max(line((angle + 0.55f + swing) * radius), line((angle - 1.35f - swing * 1.4f) * radius)));
                else if (s.head()) a = s.p.y < 1.57f ? line((side - 0.75f - swing) * radius) : max(line((side - 1.02f - 0.35f * sin((s.p.y - 1.60f) * 32.0f)) * radius) * smoothstep(1.76f, 1.74f, s.p.y), max(line((side - 0.62f - (s.p.y - 1.61f) * 3.6f) * radius) * smoothstep(1.660f, 1.655f, s.p.y), line(s.x) * smoothstep(1.715f, 1.72f, s.p.y)));
                else a = max(line((side - 0.42f - swing * 1.3f) * radius), max(line((side - 1.15f - swing) * radius), max(line((side - 2.45f - swing) * radius), line((side - 0.10f) * radius) * step(1.12f, s.p.y))));
            } else if (plan.marks == 2) { // steps of right angles
                const f32 cell = head ? 0.018f : 0.034f, u = angle * radius / cell, v = down * radius / cell;
                const i32 i = static_cast<i32>(floor(u)), j = static_cast<i32>(floor(v));
                const f32 fu = u - floor(u) - 0.5f, fv = v - floor(v) - 0.5f;
                const auto open = [&](i32 x, i32 y, u32 which) { return corner(x < 0 ? -x - 1 : x, y, static_cast<i32>(which), seed + 111u) > 0.05f; };
                const bool r = open(i, j, 1), d = open(i, j, 2), l = open(i - 1, j, 1), t = open(i, j - 1, 2);
                if (r && fu > 0.0f) a = max(a, line(fv * cell));
                if (l && fu < 0.0f) a = max(a, line(fv * cell));
                if (d && fv > 0.0f) a = max(a, line(fu * cell));
                if (t && fv < 0.0f) a = max(a, line(fu * cell));
                const u32 ways = (r ? 1u : 0u) + (d ? 1u : 0u) + (l ? 1u : 0u) + (t ? 1u : 0u);
                if (ways == 1) a = max(a, 1.0f - smoothstep(thin * 2.0f, thin * 2.8f, sqrt(fu * fu + fv * fv) * cell));
            } else if (plan.marks == 3) { // whorls
                const f32 cell = head ? 0.052f : 0.095f, u = angle * radius / cell + 0.5f, v = down * radius / cell;
                const f32 row = floor(v), shift = static_cast<i32>(row) % 2 != 0 ? 0.5f : 0.0f, fu = u + shift - floor(u + shift) - 0.5f, fv = v - row - 0.5f;
                const f32 r = sqrt(fu * fu + fv * fv), turn = atan2(fv, fu) / kTwoPi, way = static_cast<i32>(floor(u + shift) + row) % 2 != 0 ? 1.0f : -1.0f;
                const f32 arm = r / 0.13f - turn * way, off = abs(arm - floor(arm + 0.5f)) * 0.13f * cell;
                a = r < 0.42f ? line(off) : 0.0f;
            } else if (plan.marks == 5) { // along the bones
                if (s.region == Region::Trunk) {
                    const f32 rib = (s.p.y - 1.10f + 0.22f * s.x * (s.n.z < 0.0f ? 1.0f : -0.6f)) / 0.040f;
                    if (s.p.y > 1.08f && s.p.y < 1.345f && side > 0.16f && side < 3.0f) a = line((rib - floor(rib) - 0.5f) * 0.040f * 0.7f) * smoothstep(0.16f, 0.30f, side) * smoothstep(3.0f, 2.85f, side);
                    a = max(a, line(s.x * 0.8f) * (s.n.z < 0.0f ? step(1.16f, s.p.y) * step(s.p.y, 1.42f) : step(1.0f, s.p.y)));
                    a = max(a, line((s.p.y - 1.435f - 0.12f * s.x) * 0.9f) * step(0.02f, s.x) * (s.n.z < 0.1f ? 1.0f : 0.0f));
                } else if (s.head()) a = s.p.y < 1.58f ? line(s.x * 0.9f) * (s.n.z > 0.0f ? 1.0f : 0.4f) : max(line(s.x) * smoothstep(1.70f, 1.71f, s.p.y), max(line((s.p.y - 1.655f - (s.x - 0.03f) * 0.42f)) * step(0.028f, s.x), line((s.p.y - 1.596f - max(s.x - 0.015f, 0.0f) * 0.55f)) * step(s.p.z, 0.01f)));
                else if (s.hand()) a = s.outer() > 0.4f ? line(abs(abs(abs(q.p.z - 0.003f) - 0.020f) - 0.009f)) : 0.0f;
                else a = line(angle * radius) + (s.leg() ? line((s.onLeg() - 0.425f) * 0.8f) : line((s.onArm() - 0.285f) * 0.8f)) * step(abs(angle), 1.2f);
            } else if (plan.marks == 6) { // stars, joined by thin lines
                const f32 cell = head ? 0.034f : 0.062f, u = angle * radius / cell, v = down * radius / cell;
                const i32 i = static_cast<i32>(floor(u)), j = static_cast<i32>(floor(v));
                const auto star = [&](i32 x, i32 y) { return Vec2{static_cast<f32>(x) + 0.5f + 0.36f * corner(x, y, 5, seed + 121u), static_cast<f32>(y) + 0.5f + 0.36f * corner(x, y, 6, seed + 121u)}; };
                const Vec2 me{u, v};
                for (i32 y = j - 1; y <= j + 1; ++y) {
                    for (i32 x = i - 1; x <= i + 1; ++x) {
                        const Vec2 one = star(x, y);
                        const f32 big = corner(x, y, 7, seed + 121u) * 0.5f + 0.5f, r = length(me - one) * cell;
                        a = max(a, 1.0f - smoothstep(thin * (1.0f + 1.6f * big), thin * (1.8f + 1.8f * big), r));
                        for (u32 k = 0; k < 2; ++k) {
                            if (corner(x, y, static_cast<i32>(8 + k), seed + 121u) < 0.0f) continue;
                            const Vec2 to = k ? star(x, y + 1) : star(x + 1, y), way = to - one;
                            const f32 t = saturate(dot(me - one, way) / max(dot(way, way), 1e-5f));
                            a = max(a, 0.6f * (1.0f - smoothstep(thin * 0.45f, thin * 0.95f, length(me - one - way * t) * cell)));
                        }
                    }
                }
            }
            if (a > 0.0f) canvas.lay(q.at, blend(marks, Vec3{1, 1, 1}, 0.12f), saturate(a) * (0.35f + 0.6f * plan.marksMuch)), canvas.glow(q.at, saturate(a) * (0.15f + 0.85f * plan.marksMuch), plan.marksMotion);
        }
    });
}

// Last of all: what sticks to the skin
void paintSoil(const Plan& plan, const Layout& part, Canvas& canvas) {
    if (plan.dirt <= 0.0f && plan.mud <= 0.0f && plan.soot <= 0.0f) return;
    const u32 seed = plan.seed;
    eachPoint(part, canvas.claims(), everything, [&](const Point& q) {
        const Spots s(q);
        if (plan.dirt > 0.0f) {
            const f32 w = s.hand() || s.foot() ? 0.42f : s.leg() ? 0.12f + 0.3f * s.ball({0.146f, 0.50f, -0.04f}, {0.08f, 0.09f, 0.07f}) + 0.2f * smoothstep(0.55f, 0.75f, s.onLeg()) : s.arm() ? 0.10f + 0.2f * smoothstep(0.25f, 0.45f, s.onArm()) : s.head() ? 0.08f + 0.20f * max(s.cheeks(), s.chin()) : 0.0f;
            const f32 field = rough3(q.p * 21.0f, seed + 131u, 5) + 0.35f * chance3(q.p * 190.0f, seed + 133u) + w, edge = 0.95f - 1.15f * plan.dirt;
            const f32 a = smoothstep(edge - 0.25f, edge + 0.60f, field);
            canvas.lay(q.at, Vec3{0.082f, 0.056f, 0.036f} * (1.0f + 0.35f * chance3(q.p * 60.0f, seed + 135u)), a * 0.80f), canvas.rough(q.at, 0.35f, a);
        }
        if (plan.soot > 0.0f) {
            const f32 w = s.hand() ? 0.40f : s.head() ? 0.15f + 0.25f * max(s.nose(), s.forehead()) : s.arm() ? 0.18f : 0.0f;
            // Wiped: longer one way than the other
            const f32 field = rough3(Vec3{q.p.x * 13.0f, q.p.y * 27.0f, q.p.z * 13.0f}, seed + 141u, 4) + w, edge = 0.95f - 1.25f * plan.soot;
            const f32 a = smoothstep(edge - 0.18f, edge + 0.55f, field);
            canvas.lay(q.at, Vec3{0.014f, 0.013f, 0.013f}, a * 0.90f), canvas.rough(q.at, 0.45f, a);
        }
        if (plan.mud > 0.0f) {
            const f32 low = s.foot() ? 0.85f : s.leg() ? 0.55f * smoothstep(0.30f, 0.75f, s.onLeg()) + 0.05f : s.hand() ? 0.5f : s.arm() ? 0.25f * smoothstep(0.2f, 0.5f, s.onArm()) : s.head() ? 0.02f : 0.05f;
            const f32 field = rough3(q.p * 15.0f, seed + 151u, 4) + 0.22f * chance3(q.p * 75.0f, seed + 153u) + low, edge = 1.12f - 1.30f * plan.mud;
            const f32 a = smoothstep(edge, edge + 0.05f, field), thick = smoothstep(edge, edge + 0.35f, field);
            if (a > 0.0f) canvas.lay(q.at, blend(Vec3{0.150f, 0.098f, 0.058f}, Vec3{0.070f, 0.043f, 0.026f}, thick) * (1.0f + 0.2f * chance3(q.p * 40.0f, seed + 155u)), a * 0.97f), canvas.rise(q.at, (0.25f + 0.75f * thick) * a * 0.0014f), canvas.rough(q.at, thick > 0.6f ? -0.15f : 0.25f, a);
        }
    });
}

// Where hair grows, if it is not said
f32 growsAt(const Strokes& hair, const Spots& s, const Marks& face) {
    using Area = Strokes::Area;
    if (hair.where) return hair.where(s.p, hair.with);
    const Vec3 q = Vec3{s.x, s.p.y, s.p.z} - kHeadJoint;
    if (hair.area == Area::Scalp && hair.lined) {
        // It gets thinner towards the line, over two centimeters, and no edge is quite even
        if (!s.head()) return 0.0f;
        const Vec3 from = s.p - Vec3{0.0f, 1.68f, 0.012f};
        const f32 at = clamp((atan2(from.x, -from.z) / kPi * 180.0f + 180.0f) / 5.0f, 0.0f, 71.999f), edge = lerp(hair.line[static_cast<u32>(at)], hair.line[static_cast<u32>(at) + 1], at - floor(at));
        const f32 high = asin(clamp(from.y / max(length(from), 1e-4f), -1.0f, 1.0f)), up = high - edge + 0.05f * chance3(s.p * 130.0f, 91u);
        return smoothstep(-0.04f, 0.19f, up) * smoothstep(1.575f, 1.605f, s.p.y) * (hair.top > 0.0f ? 1.0f - smoothstep(hair.top - 0.2f, hair.top, up) : 1.0f);
    }
    switch (hair.area) {
        case Area::Scalp: return !s.head() ? 0.0f : smoothstep(-0.004f, 0.012f, q.y - (q.z < -0.02f ? 0.150f : q.z < 0.02f ? lerp(0.095f, 0.150f, (0.02f - q.z) / 0.04f) : lerp(0.095f, 0.010f, saturate((q.z - 0.02f) / 0.07f))));
        case Area::Beard: return !s.head() || q.z > 0.012f ? 0.0f : smoothstep(0.066f, 0.050f, q.y - (face.lips[0].y - 0.0475f) - 0.62f * max(q.x - 0.018f, 0.0f)) * smoothstep(-0.032f, -0.014f, q.y) * smoothstep(0.012f, -0.012f, q.z) * smoothstep(0.004f, 0.010f, sqrt(q.x * q.x * 0.35f + (q.y - face.lips[0].y) * (q.y - face.lips[0].y)));
        case Area::Mustache: return !s.head() || q.z > -0.07f ? 0.0f : smoothstep(0.009f, 0.005f, abs(q.y - face.lipTop[1].y - 0.0055f)) * smoothstep(0.032f, 0.022f, q.x);
        case Area::Sideburns: return !s.head() ? 0.0f : smoothstep(0.016f, 0.010f, abs(q.z + 0.020f)) * smoothstep(0.060f, 0.075f, q.x) * smoothstep(0.045f, 0.060f, q.y) * smoothstep(0.125f, 0.110f, q.y);
        case Area::Chest: return s.region != Region::Trunk || s.n.z > 0.1f ? 0.0f : max(smoothstep(0.13f, 0.03f, s.x) * smoothstep(1.24f, 1.32f, s.p.y) * smoothstep(1.44f, 1.38f, s.p.y), smoothstep(0.03f, 0.008f, s.x) * smoothstep(1.0f, 1.05f, s.p.y) * smoothstep(1.32f, 1.25f, s.p.y) * 0.8f);
        case Area::Belly: return s.region != Region::Trunk || s.n.z > 0.1f ? 0.0f : max(smoothstep(0.022f, 0.006f, s.x), 0.6f * smoothstep(0.10f, 0.03f, s.x) * smoothstep(1.13f, 1.05f, s.p.y)) * smoothstep(1.24f, 1.18f, s.p.y);
        case Area::Back: return s.region != Region::Trunk || s.n.z < 0.0f ? 0.0f : max(smoothstep(1.26f, 1.38f, s.p.y) * smoothstep(1.50f, 1.44f, s.p.y + 0.02f * chance3(s.p * 60.0f, 23u)) * smoothstep(0.17f, 0.12f, s.x), 0.7f * smoothstep(1.12f, 1.04f, s.p.y));
        case Area::Arms: return s.arm() ? (0.25f + 0.75f * s.outer()) * smoothstep(0.10f, 0.26f, s.onArm()) : s.hand() ? 0.35f * s.outer() * smoothstep(0.62f, 0.56f, s.onArm()) : 0.0f;
        case Area::Legs: return s.leg() ? (0.5f + 0.5f * smoothstep(0.30f, 0.50f, s.onLeg())) * smoothstep(0.80f, 0.70f, s.onLeg() + 0.03f * chance3(s.p * 60.0f, 23u)) : 0.0f;
        case Area::Brows: return 0.0f;
    }
    return 0.0f;
}

void paintEachHair(const Plan& plan, const Strokes& hair, const Layout& part, Canvas& canvas, u32 number, Vec3 color) {
    // (A bit of the work is some of the hairs, and not some rows)
    const u32 share = canvas.claims().share, shares = canvas.claims().shares;
    canvas.only(0, 1);
    const Splatter splatter(part, canvas);
    SplitMix64 chance(hashCombine(plan.seed * 77ull + number, 13u));
    const u32 count = min(static_cast<u32>(splatter.area() * 30000.0f * hair.density), 20000u);
    const u32 begins = count * share / shares, ends = count * (share + 1) / shares;
    u32 triangle = 0;
    Vec2 at;
    Vec3 p, n;
    for (u32 i = 0; i < ends; ++i) {
        if (i < begins) {
            for (u32 k = 0; k < 6; ++k) chance.nextFloat();
            continue;
        }
        const bool there = splatter.place(chance, triangle, at, p, n);
        const f32 luck = chance.nextFloat(), a = chance.nextFloat(), b = chance.nextFloat();
        if (!there) return;
        const Spots s(p, n, part.regions[triangle]);
        if (luck > growsAt(hair, s, plan.face)) continue;
        // Down, and a little to where the limb is thinner
        Vec3 way = s.arm() ? mirrored(kArm.along, p.x < 0.0f) + Vec3{0, -0.3f, 0} : Vec3{0, -1, 0};
        way += Vec3{chance3(p * 40.0f, plan.seed + 3u), 0.0f, chance3(p * 40.0f, plan.seed + 5u)} * (0.5f + 0.7f * hair.curl) + Vec3{a - 0.5f, 0, b - 0.5f} * 0.5f;
        way = normalize(way - n * dot(way, n));
        const f32 long_ = hair.length * (0.6f + 0.6f * a), thin = 0.00035f;
        splatter.spot(triangle, at, long_, [&](u32 point, f32, Vec3 d) {
            const f32 t = dot(d, way) / long_;
            if (t < 0.0f || t > 1.0f) return;
            const f32 bent = hair.curl * long_ * 0.22f * sin(t * 3.4f + b * 6.0f);
            const f32 off = length(d - way * (t * long_) - cross(n, way) * bent), wide = thin * (1.0f - 0.7f * t) + 0.00045f;
            canvas.lay(point, color, (1.0f - smoothstep(wide * 0.3f, wide * 1.5f, off)) * (0.25f - 0.15f * t));
        });
    }
}

void paintHairs(const Plan& plan, const Strokes& hair, const Layout& part, Canvas& canvas, u32 number, bool each) {
    const Vec3 color = linearOf(hair.color);
    const bool stubble = hair.length < 0.004f;
    if (each) {
        if (!stubble) paintEachHair(plan, hair, part, canvas, number, color);
        return;
    }
    // The shade of all hairs that are too fine for the picture
    eachPoint(part, canvas.claims(), everything, [&](const Point& q) {
        const Spots s(q);
        const f32 w = growsAt(hair, s, plan.face) * hair.density;
        if (w <= 0.01f) return;
        // (Short ones stand close; longer ones lie in small heaps, more or less of them from place to place)
        const f32 grain = stubble ? 0.70f + 0.45f * chance3(Vec3{q.p.x * 900.0f, q.p.y * 520.0f, q.p.z * 900.0f}, plan.seed + number * 31u) : saturate(0.62f + 0.75f * rough3(Vec3{q.p.x * 170.0f, q.p.y * 95.0f, q.p.z * 170.0f}, plan.seed + number * 31u, 2));
        canvas.lay(q.at, blend(color, plan.tone * 0.5f, 0.25f), saturate(w * grain * (stubble ? 0.78f : 0.50f)));
    });
}

} // namespace

u32 findMark(StringView design) {
    for (u32 i = 0; i < sizeof(kMarkKinds) / sizeof(kMarkKinds[0]); ++i) {
        if (design == kMarkKinds[i].id) return i;
    }
    return kNoDesign;
}
bool isScar(u32 mark) { return mark < sizeof(kMarkKinds) / sizeof(kMarkKinds[0]) && kMarkKinds[mark].scar; }

// --- Canvas -------------------------------------------------------------------------------------------------------------------

Canvas::Canvas(Sheet sheet, u32 size, Span<const Layout* const> parts) : m_sheet(sheet), m_size(size), m_claims(parts, size) {
    m_color.resize(size * size * 4), m_data.resize(size * size * 4);
    for (f32& v : m_color) v = 0.0f;
    for (u32 i = 0; i < m_data.size(); i += 4) m_data[i] = 128, m_data[i + 1] = 0, m_data[i + 2] = 128, m_data[i + 3] = 0;
}

void Canvas::finish(asset::Image& color, asset::Image& data) const {
    static const auto table = [] {
        struct {
            u8 of[4097];
        } t;
        for (u32 i = 0; i <= 4096; ++i) t.of[i] = static_cast<u8>(linearToSrgb(static_cast<f32>(i) / 4096.0f) * 255.0f + 0.5f);
        return t;
    }();
    color.width = color.height = m_size, color.channels = 4, color.type = asset::SampleType::U8;
    color.pixels.resize(m_size * m_size * 4);
    for (u32 i = 0; i < color.pixels.size(); i += 4) {
        for (u32 k = 0; k < 3; ++k) color.pixels[i + k] = table.of[static_cast<u32>(saturate(m_color[i + k]) * 4096.0f)];
        color.pixels[i + 3] = static_cast<u8>(saturate(m_color[i + 3]) * 255.0f + 0.5f);
    }
    if (!m_told) return;
    data.width = data.height = m_size, data.channels = 4, data.type = asset::SampleType::U8;
    data.pixels = m_data;
    // Relief and shine are soft: half as fine is enough. Lines that glow are not
    if (!m_glows && m_size > 256) {
        asset::Image half;
        asset::halveImage(data, false, half);
        data = move(half);
    }
}

// --- All together ---------------------------------------------------------------------------------------------------------------

u64 Plan::key(Sheet sheet) const {
    u64 key = kFnv1aOffset;
    bool any = false;
    const auto also = [&](const auto& value) { key = fnv1a64(reinterpret_cast<const char*>(&value), sizeof(value), key); };
    const auto number = [&](f32 v) { any = any || v > 0.0f, also(v); };
    const bool head = sheet == Sheet::Head;
    also(seed), also(sheet), also(female);
    number(discoloration), number(veins), number(sunDamage), number(sunburn > 0.45f ? sunburn : 0.0f), number(acne), number(blemishes), number(moles), number(ageSpots);
    number(dirt), number(mud), number(sweat), number(bruises), number(wounds), number(blood), number(soot), number(corruption);
    if (head) number(freckles), number(wrinkles), number(circles);
    number(frecklesBody);
    if (!head) number(stretch), number(wrinkles);
    if (pattern) any = true, also(pattern), also(patternColor), also(patternGlowColor), also(patternMuch), also(patternGlow);
    if (marks && marks != 4) any = true, also(marks), also(marksColor), also(marksMotion), also(marksMuch);
    also(discolorationColor), also(corruptionColor);
    if (head) {
        const Makeup& m = makeup;
        const bool made = m.foundation || m.blush || m.shadow || m.liner || m.mascara || m.lips || m.brows || m.gloss > 0.0f || m.lipTone != 0.0f;
        if (made) any = true, also(m);
        if (made || wrinkles > 0.0f || circles > 0.0f || !strokes.empty()) also(face);
    }
    if (makeup.scale > 0 && makeup.scale != 2) any = true, also(makeup.scale), also(makeup.scaleColor), also(makeup.scaleMuch), also(makeup.scaleShine), also(scaleCount);
    for (const Stamp& s : stamps) {
        const u32 regions = placeOf(s.place).regions;
        const bool here = head ? (regions & kHead) != 0 : (regions & ~kHead) != 0;
        if (!here || (s.design == kNoDesign && s.picture == kNoDesign && s.manner != Stamp::Manner::Mark)) continue;
        any = true;
        also(s.manner), also(s.design), also(s.place), also(s.x), also(s.y), also(s.size), also(s.turn), also(s.follows), also(s.flip), also(s.carved), also(s.wide), also(s.color), also(s.color2);
        also(s.opacity), also(s.faded), also(s.worn), also(s.raised), also(s.glow), also(s.motion), also(s.mark);
        if (s.picture < pictureIds.size()) also(pictureIds[s.picture]);
    }
    for (const Strokes& s : strokes) {
        const bool onHead = s.area <= Strokes::Area::Sideburns || s.area == Strokes::Area::Brows;
        if (onHead != head || s.density <= 0.0f) continue;
        any = true, also(s.area), also(s.density), also(s.length), also(s.color), also(s.curl), also(s.id);
        if (s.lined) also(s.line), also(s.top);
    }
    if (!any) return 0;
    also(tone);
    return key ? key : 1;
}

void paint(const Plan& plan, const Designs& designs, const Layout& part, Canvas& canvas) {
    for (u32 i = 0; i < stepsOf(plan); ++i) paint(plan, designs, part, canvas, i);
}

bool isHairs(const Plan& plan, u32 step) { return step >= 4 + plan.stamps.size() && step < 4 + plan.stamps.size() + plan.strokes.size() * 2 && (step - 4 - plan.stamps.size()) % 2 != 0; }
u32 stepsOf(const Plan& plan) { return 8 + plan.stamps.size() * 3 + plan.strokes.size() * 2; }

void paint(const Plan& plan, const Designs& designs, const Layout& part, Canvas& canvas, u32 stage) {
    if (part.sheet != canvas.sheet()) return;
    const bool head = part.sheet == Sheet::Head;
    const Ink ink{plan, designs, part, canvas};
    const u32 stamps = plan.stamps.size(), strokes = plan.strokes.size() * 2;
    if (stage == 0) return paintAllOver(plan, part, canvas);
    if (stage == 1 && plan.pattern == 6) {
        // Rows of runes around limbs and trunk, and single ones between them
        static constexpr struct {
            const char* place;
            const char* design;
            f32 y, size;
        } kRunes[] = {{"upperArmL", "runeRow", -0.5f, 1.05f}, {"upperArmR", "runeRow", -0.5f, 1.05f}, {"forearmL", "runeRow", -0.4f, 1.1f}, {"forearmR", "runeRow", -0.4f, 1.1f}, {"thighL", "runeRow", 0.1f, 1.0f}, {"thighR", "runeRow", 0.1f, 1.0f},
                      {"shinL", "runeRow", 0.0f, 1.1f}, {"shinR", "runeRow", 0.0f, 1.1f}, {"belly", "runeRow", 0.5f, 0.95f}, {"chest", "runeSingle", 0.2f, 0.42f}, {"handL", "runeSingle", 0.0f, 0.6f}, {"handR", "runeSingle", 0.0f, 0.6f}, {"neckFront", "runeRow", -0.3f, 0.8f},
                      {"forehead", "runeSingle", 0.0f, 0.5f}, {"cheekL", "runeSingle", -0.2f, 0.7f}, {"cheekR", "runeSingle", -0.2f, 0.7f}, {"shoulderBladeL", "runeSingle", 0.0f, 0.8f}, {"shoulderBladeR", "runeSingle", 0.0f, 0.8f}};
        for (u32 i = 0; i < sizeof(kRunes) / sizeof(kRunes[0]); ++i) {
            Stamp rune;
            rune.design = designs.find(kRunes[i].design), rune.place = findPlace(kRunes[i].place), rune.y = kRunes[i].y, rune.size = kRunes[i].size, rune.follows = 1;
            const f32 hot = saturate(plan.patternGlow * 1.4f);
            const Vec3 color = linearToSrgb(blend(linearOf(plan.patternColor), linearOf(plan.patternGlowColor), hot));
            rune.color = rune.color2 = static_cast<u32>(color.x * 255.0f + 0.5f) << 16 | static_cast<u32>(color.y * 255.0f + 0.5f) << 8 | static_cast<u32>(color.z * 255.0f + 0.5f);
            rune.opacity = 0.25f + 0.75f * plan.patternMuch, rune.glow = plan.patternGlow;
            ink.stamp(rune, 1000 + i);
        }
    }
    if (stage == 2) return paintSpots(plan, part, canvas);
    if (stage == 3) return paintFaceLines(plan, part, canvas);
    // Marks of the skin itself, then what was put into it, what lies on it, and last what has got onto it
    u32 at = stage - min(stage, 4u);
    if (stage >= 4 && at < stamps) {
        if (plan.stamps[at].manner == Stamp::Manner::Mark) ink.stamp(plan.stamps[at], at);
        return;
    }
    at -= min(at, stamps);
    if (stage >= 4 + stamps && at < strokes) return paintHairs(plan, plan.strokes[at / 2], part, canvas, at / 2, at % 2 != 0);
    at -= min(at, strokes);
    if (stage >= 4 + stamps + strokes && at < stamps) {
        if (plan.stamps[at].manner == Stamp::Manner::Ink) ink.stamp(plan.stamps[at], at);
        return;
    }
    const u32 later = 4 + stamps * 2 + strokes;
    if (stage < later) return;
    if (stage == later) {
        if (head) paintMakeup(plan, part, canvas);
        return;
    }
    at = stage - later - 1;
    if (at < stamps) {
        if (plan.stamps[at].manner == Stamp::Manner::Paint || plan.stamps[at].manner == Stamp::Manner::Face) ink.stamp(plan.stamps[at], at);
        return;
    }
    at -= stamps;
    if (at == 0 && plan.makeup.scale > 0 && plan.makeup.scale != 2) {
        const Vec3 gold = linearOf(plan.makeup.scaleColor);
        const u32 way = plan.makeup.scale;
        eachPoint(part, canvas.claims(), everything, [&](const Point& q) {
            const Spots s(q);
            const f32 angle = q.tile.x * 10.0f, down = q.tile.y * 10.0f, back = abs(abs(angle) - kPi);
            f32 a = 0.0f;
            if (way == 1) { // here and there, along brow, shoulder, spine and shin
                const f32 down_ = q.tile.y * plan.scaleCount / 0.62f, row = floor(down_), luck = corner(static_cast<i32>(floor(q.tile.x * plan.scaleCount - (static_cast<i32>(row) % 2 != 0 ? 0.5f : 0.0f))), static_cast<i32>(row), 3, plan.seed + 7u);
                const f32 w = s.region == Region::Trunk ? smoothstep(0.5f, 0.2f, back) + 0.6f * s.shoulders() : s.head() ? smoothstep(1.66f, 1.72f, s.p.y) * 0.8f : s.outer() * 0.45f;
                a = step(0.86f - 0.7f * w, luck) * step(0.02f, w);
            } else if (way == 3) a = smoothstep(0.55f, 0.62f, sin(down * 5.2f)); // rows
            else if (way == 4) a = smoothstep(0.42f, 0.34f, back + 0.10f * sin(down * 11.0f)) + (s.head() ? smoothstep(0.30f, 0.24f, abs(angle) + 0.10f * sin(down * 14.0f)) * smoothstep(1.67f, 1.69f, s.p.y) : 0.0f); // down the back
            else if (way == 5) a = s.head() ? smoothstep(0.030f, 0.026f, abs(s.p.y - 1.695f)) * smoothstep(0.03f, 0.0f, s.p.z) : 0.0f; // around the eyes
            a = saturate(a) * plan.makeup.scaleMuch;
            canvas.lay(q.at, gold, a), canvas.rough(q.at, -0.75f * plan.makeup.scaleShine, a);
        });
    }
    if (at == 1) paintHurts(plan, part, canvas);
    if (at == 2) paintSoil(plan, part, canvas);
}

// --- Scales ---------------------------------------------------------------------------------------------------------------------

u64 ScalePlan::key(Sheet sheet) const {
    if (cover <= 0.0f && (face <= 0.0f || sheet != Sheet::Head)) return 0;
    u64 key = kFnv1aOffset;
    const auto also = [&](const auto& value) { key = fnv1a64(reinterpret_cast<const char*>(&value), sizeof(value), key); };
    also(seed), also(sheet), also(cover), also(pattern), also(dragon), also(face), also(head);
    if (sheet == Sheet::Body) also(chest), also(back), also(arms), also(legs), also(hands);
    return key ? key : 1;
}

void paintScales(const ScalePlan& plan, const Layout& part, const Claims& claims, asset::Image& image) {
    const u32 seed = plan.seed;
    eachPoint(part, claims, everything, [&](const Point& q) {
        const Spots s(q);
        const Vec3 even{s.x, q.p.y, q.p.z};
        const f32 angle = q.tile.x * 10.0f, down = q.tile.y * 10.0f, side = abs(angle), back = kPi - side;
        const bool trunk = s.region == Region::Trunk;
        const f32 bend = rough3(even * 18.0f, seed + 3u, 3);
        // The belly: from the throat down the front, the inner sides of arms and legs, palms and soles
        f32 belly = 0.0f;
        const f32 front = smoothstep(1.12f, 0.64f, side + 0.07f * bend + 0.5f * smoothstep(1.34f, 1.44f, s.p.y) - 0.35f * smoothstep(1.47f, 1.52f, s.p.y)) * (plan.dragon ? 1.0f : smoothstep(1.47f, 1.40f, s.p.y));
        if (trunk) belly = front;
        else if (s.head()) belly = plan.dragon ? smoothstep(1.660f, 1.632f, s.p.y + 0.35f * max(s.p.z + 0.06f, 0.0f) + 0.004f * bend) * smoothstep(0.0f, -0.05f, s.p.z) : 0.0f; // the lower jaw and the throat
        else if (s.arm()) belly = 0.85f * smoothstep(2.05f, 2.5f, side + 0.1f * bend) * (1.0f - 0.8f * smoothstep(0.30f, 0.50f, s.onArm()));
        else if (s.leg()) belly = 0.85f * smoothstep(2.0f, 2.5f, side + 0.1f * bend);
        else if (s.hand()) belly = 0.20f * (1.0f - s.outer()); // hands are like the arms, and palms a little lighter
        else if (s.foot()) belly = smoothstep(-0.55f, -0.75f, q.n.y) * smoothstep(0.045f, 0.02f, s.p.y);
        if (s.head() && s.p.y < 1.60f) belly = max(belly, front);

        const bool limb = s.arm() || s.leg() || s.hand() || s.foot();
        const f32 spine = limb ? 0.0f : smoothstep(0.55f, 0.15f, back);
        f32 r = 0.0f;
        switch (plan.pattern) {
            case 1: r = smoothstep(0.05f, 0.35f, sin(down * (limb ? 5.0f : 6.0f) + bend * 0.9f)); break; // bands
            case 2: { // spots
                const Vec3 at = even * 24.0f, cell{floor(at.x), floor(at.y), floor(at.z)};
                f32 first = 9.0f, luck = 0.0f;
                for (i32 k = 0; k < 27; ++k) {
                    const Vec3 c = cell + Vec3{static_cast<f32>(k % 3 - 1), static_cast<f32>(k / 3 % 3 - 1), static_cast<f32>(k / 9 - 1)};
                    const i32 x = static_cast<i32>(c.x), y = static_cast<i32>(c.y), z = static_cast<i32>(c.z);
                    const Vec3 to = c + Vec3{0.5f + 0.35f * corner(x, y, z, seed + 5u), 0.5f + 0.35f * corner(x, y, z, seed + 6u), 0.5f + 0.35f * corner(x, y, z, seed + 7u)} - at;
                    if (const f32 d = dot(to, to); d < first) first = d, luck = corner(x, y, z, seed + 8u);
                }
                r = smoothstep(0.46f, 0.34f, sqrt(first) + 0.12f * bend) * step(-0.6f, luck);
                break;
            }
            case 3: r = smoothstep(-0.02f, 0.14f, rough3(q.p * 11.0f, seed + 11u, 4)); break;                                 // mottled
            case 4: r = smoothstep(0.10f, 0.40f, cos(angle * (limb ? 4.0f : 8.0f) + bend * 0.8f)); break;                       // stripes down the body
            case 5: { // saddles: broad patches over the back
                const f32 beat = sin(down * 3.4f + 0.5f * bend);
                r = limb ? smoothstep(0.35f, 0.6f, sin(down * 4.0f + bend)) * smoothstep(2.3f, 1.5f, side) : smoothstep(0.0f, 0.18f, beat * 0.95f + 0.75f - back * 0.95f + 0.2f * bend);
                break;
            }
            case 6: { // diamonds along the spine, and small ones down the limbs
                const f32 long_ = limb ? 0.9f : 0.75f, t = down / long_, v = abs(t - floor(t) - 0.5f) * 2.0f, u = (limb ? side : back) / (limb ? 0.9f : 0.85f);
                const f32 d = u + v - 0.95f;
                r = d < 0.0f ? smoothstep(0.0f, -0.10f, d) * (0.45f + 0.55f * smoothstep(-0.45f, -0.35f, d)) : 0.0f;
                break;
            }
            case 7: r = limb ? smoothstep(0.0f, 1.0f, s.arm() ? s.onArm() / kWrist : s.leg() ? s.onLeg() / kAnkle : 1.0f) : s.head() ? smoothstep(1.60f, 1.80f, s.p.y) : smoothstep(1.35f, 1.0f, s.p.y) * 0.25f + 0.5f * spine; break; // darker to the ends
            default: r = 0.0f; break;
        }
        const f32 tone = 0.5f + 0.18f * bend + 0.10f * chance3(q.p * 7.0f, seed + 13u) - 0.12f * spine;

        // Where scales come first: back, shoulders, the outer sides of the limbs, knuckles and brow; last on belly, face and palms
        f32 first = 0.5f, mine = 1.0f;
        if (trunk) {
            const f32 behind = smoothstep(1.0f, 2.2f, side);
            first = 0.18f + 0.62f * behind + 0.45f * s.shoulders() + 0.25f * spine, mine = lerp(plan.chest, plan.back, behind);
        } else if (s.head()) {
            // (The neck as the trunk below it, and from there on over into the face and the back of the head)
            const f32 neck = smoothstep(1.64f, 1.55f, s.p.y), behind = smoothstep(1.0f, 2.2f, side);
            first = lerp(0.24f + 0.70f * smoothstep(1.735f, 1.775f, s.p.y) + 0.55f * smoothstep(0.045f, 0.08f, s.x) * smoothstep(1.62f, 1.68f, s.p.y) + 0.38f * smoothstep(0.0f, 0.06f, s.p.z) * smoothstep(1.775f, 1.735f, s.p.y), 0.18f + 0.62f * behind + 0.25f * spine, neck);
            mine = lerp(plan.head, lerp(plan.chest, plan.back, behind), neck);
        } else if (s.arm()) first = 0.25f + 0.60f * s.outer() + 0.2f * smoothstep(0.3f, 0.5f, s.onArm()), mine = plan.arms;
        else if (s.leg()) first = 0.25f + 0.60f * s.outer() + (plan.dragon ? 0.2f : -0.35f) * smoothstep(0.45f, 0.75f, s.onLeg()), mine = plan.legs; // (hooves have none of their own)
        else if (s.hand()) first = 0.20f + 0.75f * s.outer(), mine = plan.hands;
        else if (s.foot()) first = plan.dragon ? 0.20f + 0.70f * smoothstep(-0.2f, 0.4f, q.n.y) : 0.05f + 0.50f * smoothstep(-0.2f, 0.4f, q.n.y), mine = plan.hands;
        else if (s.ear()) first = 0.35f, mine = plan.head;
        const f32 want = plan.cover * mine, field = first + 0.14f * bend;
        f32 a = want >= 0.995f ? 1.0f : want <= 0.0f ? 0.0f : smoothstep(-0.13f, 0.13f, field - 1.0f + want * 1.38f);
        // Hooves and paws have no place in the picture, and are scaled all over or not at all: down to them it becomes the same
        if (!plan.dragon && (s.leg() || s.foot())) a = lerp(a, smoothstep(0.25f, 0.65f, want), s.leg() ? smoothstep(0.60f, 0.78f, s.onLeg() + 0.04f * bend) : 1.0f);
        if (s.head() && plan.face > 0.0f && s.p.y > 1.56f) {
            // On the bridge of the nose, brows, cheekbones and temples
            const f32 likes = max(max(0.95f * s.ball({0.0f, 1.695f, -0.105f}, {0.024f, 0.045f, 0.040f}), 0.85f * s.ball({0.040f, 1.712f, -0.085f}, {0.040f, 0.016f, 0.045f})), max(0.90f * s.ball({0.062f, 1.665f, -0.055f}, {0.030f, 0.030f, 0.045f}), max(0.8f * s.ball({0.076f, 1.720f, -0.030f}, {0.030f, 0.045f, 0.05f}), 0.6f * s.forehead())));
            a = max(a, smoothstep(-0.10f, 0.10f, likes + 0.10f * bend * step(0.02f, likes) - 1.02f + plan.face * 0.90f));
        }
        u8* const to = image.pixels.data() + q.at * 4;
        to[0] = static_cast<u8>(saturate(r) * 255.0f), to[1] = static_cast<u8>(saturate(belly) * 255.0f), to[2] = static_cast<u8>(saturate(tone) * 255.0f), to[3] = static_cast<u8>(saturate(a) * 255.0f);
    });
}

// --- A picture, bit by bit -------------------------------------------------------------------------------------------------------

Easel::Easel(const Plan* plan, const ScalePlan* scales, const Designs& designs, Span<const Layout* const> parts, Sheet sheet, u32 size) : m_plan(plan), m_scales(scales), m_designs(designs), m_sheet(sheet), m_size(size) {
    for (const Layout* const part : parts) m_parts.push(part);
}

void Easel::begin() {
    if (!m_scales) return void(m_canvas = makeUnique<Canvas>(m_sheet, m_size, m_parts.span()));
    m_claims = makeUnique<Claims>(m_parts.span(), m_size);
    color.width = color.height = m_size, color.channels = 4;
    color.pixels.resize(m_size * m_size * 4);
    // Where nothing is painted there are scales too: for tails and all else that has no place in the picture
    const u8 covered = static_cast<u8>(255.0f * smoothstep(0.25f, 0.65f, m_scales->cover));
    for (u32 i = 0; i < color.pixels.size(); i += 4) color.pixels[i] = 0, color.pixels[i + 1] = 0, color.pixels[i + 2] = 128, color.pixels[i + 3] = covered;
}

void Easel::finish() {
    if (m_canvas && m_canvas->painted()) m_canvas->finish(color, data);
    m_canvas.reset(), m_claims.reset();
}

bool Easel::step() {
    // First which point belongs to which triangle, for a size that nobody had yet
    if (m_ready < m_parts.size()) return m_parts[m_ready++]->points(m_size), false;
    if (m_ready == m_parts.size()) return begin(), ++m_ready, false;
    // Then the designs, as large as they are needed
    while (m_plan && m_stamp < m_plan->stamps.size()) {
        const Stamp& s = m_plan->stamps[m_stamp];
        const bool here = m_sheet == Sheet::Head ? (placeOf(s.place).regions & kHead) != 0 : (placeOf(s.place).regions & ~kHead) != 0;
        if (here && s.design != kNoDesign && (s.manner != Stamp::Manner::Mark || kMarkKinds[s.mark].drawn) && !m_designs.draw(s.design, detailOf(halfOf(s), pointsPerMeter(m_sheet, m_size)))) return false;
        ++m_stamp;
    }
    const u32 bits = m_size / 32, stages = m_scales ? 1 : stepsOf(*m_plan);
    if (m_part < m_parts.size()) {
        const Layout::Points& points = m_parts[m_part]->points(m_size);
        // (Rows without a point of this part are no work)
        const u32 first = points.owner.empty() ? bits : points.y * bits / m_size, last = (points.y + points.high) * bits / m_size;
        if (m_scales) {
            m_claims->only(m_bit, bits);
            if (m_bit >= first && m_bit <= last) paintScales(*m_scales, *m_parts[m_part], *m_claims, color);
        } else {
            m_canvas->only(m_bit, bits);
            const bool hairs = isHairs(*m_plan, m_stage); // (that is not divided by rows)
            if (hairs || (m_bit >= first && m_bit <= last)) paint(*m_plan, m_designs, *m_parts[m_part], *m_canvas, m_stage);
        }
        if (++m_bit >= bits) m_bit = 0, ++m_stage;
        if (m_stage >= stages) m_stage = 0, ++m_part;
        return false;
    }
    return finish(), true;
}

void Easel::whole() {
    begin();
    const auto part = [&](u32 from, u32 to) {
        for (u32 i = from; i < to; ++i) {
            if (m_scales) paintScales(*m_scales, *m_parts[i], *m_claims, color);
            for (u32 k = 0; !m_scales && k < stepsOf(*m_plan) && !m_stopped.load(MemoryOrder::Relaxed); ++k) paint(*m_plan, m_designs, *m_parts[i], *m_canvas, k);
        }
    };
    if (jobs::isInitialized()) jobs::parallelFor(m_parts.size(), 1, part, jobs::Priority::Low, "paint skin");
    else part(0, m_parts.size());
    finish();
}

} // namespace nt::packs::models::skin
