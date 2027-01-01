#include "BeastKit.h"
#include "FaceBuild.h"

// Horns and antlers. Each is a curve that starts on the head and turns on its way, with rings, ridges and a tip of another color.
// Directions are those of the right side: x away from the middle, y up, z back.
namespace nt::packs::models::beast {

namespace {

struct Style {
    const char* id;
    f32 aside, above;    // where it grows, degrees: from the middle of the head to the side; from the front over the top to the back
    f32 length, radius;  // meters
    f32 taper;           // 1: a straight cone; less: thick for long
    f32 flat;            // how thick it is across, of its width
    Vec3 along;
    Bends bends;
    f32 rings, deep;     // how many; how deep, of the radius
    f32 screw, coil;     // turns of ridges around it; how far the whole horn winds around its middle, of its radius
};

// clang-format off
constexpr Style kStyles[] = {
    {"swept",    26, 70, 0.225f, 0.0245f, 0.78f, 0.88f, { 0.26f, 0.60f, 0.75f}, {{ 0.80f, 0.0f, 0.0f}, {-0.50f, 0.0f, 0.0f}, {-1.60f, 0.0f,  0.25f}},  9, 0.17f, 0.0f, 0.0f},
    {"ram",      24, 47, 0.310f, 0.0290f, 0.58f, 0.84f, { 0.46f, 0.88f, 0.02f}, {{ 3.00f, 0.2f,-0.9f}, { 1.50f,-0.5f,-1.5f}, {-2.60f, 1.0f, -0.4f}}, 15, 0.21f, 0.0f, 0.0f},
    {"bull",     46, 62, 0.250f, 0.0265f, 0.72f, 1.00f, { 0.98f, 0.10f, 0.05f}, {{ 0.00f, 0.7f, 1.1f}, { 0.00f, 0.9f, 1.7f}, { 0.00f, 0.0f,  1.3f}},  7, 0.10f, 0.0f, 0.0f},
    {"straight", 24, 66, 0.250f, 0.0190f, 0.95f, 1.00f, { 0.22f, 0.93f, 0.25f}, {{ 0.20f, 0.0f, 0.0f}, { 0.10f, 0.0f, 0.0f}, { 0.00f, 0.0f,  0.0f}}, 14, 0.17f, 0.0f, 0.0f},
    {"curled",   42, 66, 0.520f, 0.0310f, 0.62f, 0.80f, { 0.62f, 0.70f, 0.30f}, {{ 3.60f,-0.4f, 0.0f}, { 6.20f,-0.2f, 0.0f}, { 6.80f, 1.4f,  0.0f}}, 24, 0.22f, 0.0f, 0.0f},
    {"spiral",   26, 66, 0.360f, 0.0215f, 0.80f, 0.92f, { 0.42f, 0.84f, 0.34f}, {{ 0.30f, 0.0f,-0.3f}, { 0.10f, 0.0f, 0.0f}, { 0.00f, 0.0f,  0.1f}},  0, 0.16f, 2.6f, 0.85f},
    {"short",    26, 56, 0.070f, 0.0165f, 0.75f, 1.00f, { 0.24f, 0.93f, 0.05f}, {{ 0.70f, 0.0f, 0.0f}, { 0.60f, 0.0f, 0.0f}, { 0.30f, 0.0f,  0.0f}},  4, 0.13f, 0.0f, 0.0f},
    {"lyre",     22, 64, 0.330f, 0.0195f, 0.75f, 0.92f, { 0.55f, 0.80f, 0.20f}, {{ 0.70f, 0.0f,-0.9f}, {-0.20f, 0.0f, 1.9f}, {-1.30f, 0.0f, -0.6f}}, 15, 0.20f, 0.0f, 0.0f},
    {"forward",  40, 56, 0.240f, 0.0230f, 0.75f, 0.95f, { 0.80f, 0.45f, 0.20f}, {{-0.60f, 1.6f, 0.2f}, {-1.60f, 1.6f, 0.6f}, {-1.60f, 0.3f,  0.4f}}, 10, 0.16f, 0.0f, 0.0f},
    {"crown",    14, 60, 0.105f, 0.0125f, 0.80f, 0.90f, { 0.10f, 0.97f, 0.05f}, {{ 0.30f, 0.0f, 0.0f}, {-0.20f, 0.0f, 0.0f}, {-0.50f, 0.0f,  0.0f}},  4, 0.06f, 0.0f, 0.0f},
    {"unicorn",   0, 38, 0.300f, 0.0170f, 0.95f, 1.00f, { 0.00f, 0.72f,-0.68f}, {{ 0.12f, 0.0f, 0.0f}, { 0.12f, 0.0f, 0.0f}, { 0.10f, 0.0f,  0.0f}},  0, 0.17f, 5.0f, 0.10f},
    {"broken",   30, 58, 0.290f, 0.0265f, 0.70f, 0.90f, { 0.62f, 0.76f, 0.05f}, {{ 1.10f, 0.2f, 0.3f}, { 0.80f, 0.4f, 0.9f}, {-0.60f, 0.2f,  1.0f}}, 12, 0.18f, 0.0f, 0.0f},
    {"ridge",     0, 52, 0.075f, 0.0125f, 0.95f, 0.55f, { 0.00f, 0.80f, 0.60f}, {{ 0.80f, 0.0f, 0.0f}, { 0.50f, 0.0f, 0.0f}, { 0.20f, 0.0f,  0.0f}},  0, 0.00f, 0.0f, 0.0f},
    {"frill",    20,112, 0.135f, 0.0100f, 0.90f, 0.70f, { 0.20f, 0.70f, 0.70f}, {{ 0.20f, 0.0f, 0.0f}, {-0.20f, 0.0f, 0.0f}, {-0.30f, 0.0f,  0.0f}},  3, 0.05f, 0.0f, 0.0f},
    {"antlers",  27, 64, 0.480f, 0.0165f, 0.42f, 0.92f, { 0.66f, 0.70f, 0.28f}, {{ 0.90f, 0.2f, 0.1f}, {-1.10f, 0.4f, 1.1f}, {-1.70f, 0.3f,  0.9f}},  0, 0.09f, 0.6f, 0.0f},
    {"antlersYoung", 24, 64, 0.200f, 0.0125f, 0.60f, 1.00f, { 0.34f, 0.92f, 0.15f}, {{ 0.50f, 0.0f,-0.1f}, {-0.30f, 0.0f, 0.4f}, {-0.60f, 0.0f, 0.4f}},  0, 0.05f, 0.4f, 0.0f},
    {"antlersBroad", 38, 66, 0.300f, 0.0185f, 0.55f, 1.00f, { 0.92f, 0.38f, 0.14f}, {{ 0.20f, 0.0f, 0.2f}, { 0.10f, 0.0f, 0.6f}, { 0.00f, 0.0f,  0.7f}},  0, 0.07f, 0.4f, 0.0f},
};
// clang-format on

struct Horn {
    const Style* style;
    f32 aside, above, size = 1.0f;
    f32 stump = 1.0f; // where it is broken off
    bool left = true, right = true;
    Vec3 lean{};      // more to its direction
};
struct Rooted { // one that stands on the head
    Horn horn;
    f32 side;
    Spot spot;        // as the face finally is
    face::Spot plain; // as it was modeled
    Array<Ring> rings;
};
Array<Rooted>& rooted() {
    static Array<Rooted> all;
    return all;
}

const Style& styleOf(StringView id) {
    for (const Style& style : kStyles) {
        if (StringView(style.id) == id) return style;
    }
    return kStyles[0];
}

u32 pairsOf(const custom::Traits& traits) { return traits.is("species.hornCount", "three") ? 3u : traits.is("species.hornCount", "two") ? 2u : 1u; }

void plan(const custom::Traits& traits, Array<Horn>& horns) {
    const StringView id = traits.choice("species.horns");
    if (id.empty() || id == "none") return;
    const Style& style = styleOf(id);
    const u32 pairs = pairsOf(traits);
    if (id == "crown") { // around the head like the points of a crown; more pairs stand closer and in a second row
        const u32 each = 3 + pairs;
        for (u32 i = 0; i < each; ++i) {
            const f32 a = (static_cast<f32>(i) + 0.5f) / static_cast<f32>(each) * kPi, ahead = 0.5f - 0.5f * cos(a); // 0 in front, 1 at the back
            Horn horn{&style, 8.0f + 26.0f * sin(a), lerp(52.0f, 118.0f, ahead)};
            horn.size = lerp(1.0f, 0.72f, ahead) * (i % 2 ? 0.8f : 1.0f), horn.lean = {0.5f * sin(a), 0.0f, lerp(-0.25f, 0.45f, ahead)};
            horns.push(horn);
        }
        return;
    }
    if (id == "ridge") { // over the middle of the head, from the brow to the nape
        for (u32 row = 0; row < pairs; ++row) {
            const u32 count = row ? 6 : 8;
            for (u32 i = 0; i < count; ++i) {
                const f32 t = static_cast<f32>(i) / static_cast<f32>(count - 1);
                Horn horn{&style, static_cast<f32>(row) * 17.0f, lerp(42.0f + 8.0f * static_cast<f32>(row), 158.0f, t)};
                horn.size = (0.55f + 0.75f * sin(kPi * (0.18f + 0.72f * t))) * (row ? 0.7f : 1.0f), horn.left = row > 0, horn.lean = {0.35f * static_cast<f32>(row), 0.6f * (1.0f - t) - 0.9f * t, 0.3f + 0.5f * t};
                horns.push(horn);
            }
        }
        return;
    }
    if (id == "frill") { // a fan behind the crown, with skin between
        const u32 each = 3 + pairs;
        for (u32 i = 0; i < each; ++i) {
            const f32 t = (static_cast<f32>(i) + 0.5f) / static_cast<f32>(each);
            Horn horn{&style, lerp(4.0f, 74.0f, t), lerp(108.0f, 118.0f, t)};
            horn.size = 1.15f - 0.35f * t, horn.lean = {1.7f * t, 0.5f - 1.1f * t, -0.25f};
            horns.push(horn);
        }
        return;
    }
    if (id == "unicorn") {
        for (u32 i = 0; i < pairs; ++i) {
            Horn horn{&style, 0.0f, 38.0f + 19.0f * static_cast<f32>(i)};
            horn.size = i ? 0.62f - 0.14f * static_cast<f32>(i - 1) : 1.0f, horn.left = false, horn.lean = {0, 0.5f * static_cast<f32>(i), 0.5f * static_cast<f32>(i)};
            horns.push(horn);
        }
        return;
    }
    for (u32 i = 0; i < pairs; ++i) {
        // Further ones are smaller, farther back and lower
        Horn horn{&style, style.aside, style.above};
        if (i) horn.aside += 13.0f * static_cast<f32>(i), horn.above += (id == "ram" || id == "forward" ? 27.0f : 22.0f) * static_cast<f32>(i), horn.size = i == 1 ? 0.68f : 0.48f, horn.lean = {0.32f * static_cast<f32>(i), -0.24f * static_cast<f32>(i), 0.12f * static_cast<f32>(i)};
        if (id == "broken") {
            // One is broken off: which, and how short it is, is chance
            Horn whole = horn, stump = horn;
            const bool left = chance(traits.seed(), 301 + i) < 0.5f;
            whole.left = !left, whole.right = left, stump.left = left, stump.right = !left, stump.stump = 0.3f + 0.22f * chance(traits.seed(), 311 + i);
            horns.push(whole), horns.push(stump);
            continue;
        }
        horns.push(horn);
    }
}

// The middle of the skull, behind the eyes: all places are seen from there
Vec3 middleOf(const face::Face& f) { return {0.0f, f.eye.y + 0.022f, f.snout > 0.0f ? f.ear.z - 0.005f : f.eye.z + 0.088f}; }

} // namespace

// A place on the head as it was modeled, by degrees from the middle to the side and from the front over the top to the back
static bool onHead(const face::Skin& skin, const face::Face& f, f32 side, f32 aside, f32 above, face::Spot& spot) {
    const f32 a = aside * kDegreesToRadians, b = above * kDegreesToRadians;
    const Vec3 middle = middleOf(f), way{side * sin(a), cos(a) * sin(b), -cos(a) * cos(b)};
    return skin.hit(middle + way * 0.3f, -way, spot);
}

// Where they stand is needed twice: for the skin around them, and for the horns
static void root(const Making& making) {
    Array<Rooted>& all = rooted();
    all.clear();
    const custom::Traits& traits = making.traits;
    Array<Horn> horns;
    plan(traits, horns);
    if (horns.empty()) return;
    const face::Face plain = face::faceOf(traits);
    face::Skin skin(making);
    skin.near({-1.0f, plain.eye.y, -1.0f}, {1.0f, 3.0f, 1.0f});
    const f32 longer = traits.share("species.hornSize"), wider = traits.share("species.hornWidth"), curve = traits.share("species.hornCurve"), up = traits.share("species.hornHeight"), apart = traits.share("species.hornSpread"),
              angle = traits.share("species.hornAngle");
    for (const Horn& horn : horns) {
        for (const f32 side : few(1.0f, -1.0f)) {
            if (side < 0.0f ? !horn.left : !horn.right) continue;
            const Style& style = *horn.style;
            const bool middle = horn.aside == 0.0f;
            Rooted one{horn, side, {}, {}, {}};
            // Up: closer to the top. From the brow that is a way back, from behind it is a way to the front
            const f32 top = 92.0f;
            f32 above = up > 0.0f ? lerp(horn.above, max(top, horn.above), up * 0.75f) : lerp(horn.above, min(horn.above, horn.above * 0.45f + 12.0f), -up);
            f32 aside = horn.aside * (up > 0.0f ? 1.0f - 0.25f * up : 1.0f - 0.55f * up);
            if (!middle) aside = clamp(apart > 0.0f ? lerp(aside, max(aside * 1.55f, aside + 14.0f), apart) : lerp(aside, aside * 0.42f, -apart), 6.0f, 80.0f);
            const f32 radius = style.radius * (0.55f + 0.45f * horn.size) * (wider > 0.0f ? 1.0f + 0.55f * wider : 1.0f + 0.45f * wider) * (longer > 0.0f ? 1.0f + 0.12f * longer : 1.0f + 0.15f * longer);
            // Not into each other, and not into the face
            if (!middle) aside = max(aside, asin(min(radius * 1.12f / 0.088f, 0.9f)) * kRadiansToDegrees);
            above = max(above, middle ? 36.0f : 26.0f + 0.45f * max(0.0f, 45.0f - aside));
            if (!onHead(skin, plain, side, aside, above, one.plain)) continue;
            // The face takes it along: three points say where to, and which way the skin looks then
            const Vec3 place = one.plain.at, out = one.plain.out, a = normalize(cross(abs(out.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, out)), b = cross(out, a), to = face::moved(making, place);
            const Vec3 turns = cross(face::moved(making, place + a * 0.006f) - to, face::moved(making, place + b * 0.006f) - to);
            one.spot = {to, lengthSquared(turns) > 1e-16f ? normalize(turns) : out, tied(characters::kHead), 0.0f};
            const Vec3 normal{one.spot.normal.x * side, one.spot.normal.y, one.spot.normal.z};
            Vec3 along = normalize(normalize(style.along + horn.lean) + normal * 0.35f);
            along = normalize(along + Vec3{0.0f, angle > 0.0f ? 0.95f * angle : 0.8f * angle, angle * -0.1f});
            const f32 bend = curve > 0.0f ? 1.0f + 0.65f * curve : 1.0f + 0.85f * curve, length = style.length * horn.size * (longer > 0.0f ? 1.0f + 0.85f * longer : 1.0f + 0.6f * longer);
            const u32 count = style.rings > 0.0f ? clamp(static_cast<u32>(style.rings * 5.0f) + 10, 14u, 100u) : style.screw > 0.0f && style.length > 0.25f ? 44u : 14u;
            const Vec3 above_ = abs(along.z) < 0.8f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
            const f32 sunk = radius * 0.75f;
            sweep(Vec3{one.spot.at.x * side, one.spot.at.y, one.spot.at.z} - along * sunk, along, above_, length + sunk, Bends{style.bends.first * bend, style.bends.middle * bend, style.bends.last * bend}, count, one.rings);
            for (Ring& ring : one.rings) {
                const f32 taper = ring.t >= 1.0f ? 0.0f : max(pow(1.0f - ring.t, style.taper), 0.0011f / radius); // the point is a little round
                ring.wide = radius * taper, ring.high = radius * style.flat * taper, ring.tie = tied(characters::kHead);
                if (style.coil > 0.0f) { // the whole horn winds around its middle
                    const f32 winds = ring.t * style.screw * kTwoPi, far = radius * style.coil * bend * smoothstep(0.0f, 0.2f, ring.t) * (1.0f - 0.8f * ring.t);
                    ring.at += ring.side * (cos(winds) * far - far * (1.0f - smoothstep(0.0f, 0.3f, ring.t))) + ring.up * (sin(winds) * far);
                }
            }
            all.push(move(one));
        }
    }
}

void forgetHorns() { rooted() = {}; }
void hornsNear(Array<Horned>& places) {
    for (const Rooted& one : rooted()) {
        const Vec3 foot = one.spot.at;
        places.push(Horned{foot, one.rings[0].wide, true});
        // Farther on a horn may lie along the head, as that of a ram does
        for (u32 i = 2; i < one.rings.size(); i += 2) {
            const Vec3 at{one.rings[i].at.x * one.side, one.rings[i].at.y, one.rings[i].at.z}; // they are made on the right
            if (dot(at - foot, one.spot.normal) < 0.07f && distance(at, places.back().at) > one.rings[i].wide * 0.7f) places.push(Horned{at, max(one.rings[i].wide, 0.004f), false});
        }
    }
}

void swellHead(const Making& making, geometry::Mesh& head) {
    root(making);
    if (!seen().hat.empty()) return; // it would come through what they wear
    if (const StringView hair = making.traits.choice("hair.style"); !hair.empty() && hair != "none") return; // the skin would come up through the hair, which covers the place
    for (u32 i = 0; i < head.positions.size() && i < head.normals.size(); ++i) {
        for (const Rooted& one : rooted()) {
            const f32 r = one.rings[0].wide * 1.05f + 0.001f;
            const Vec3 off = head.positions[i] - one.spot.at;
            const f32 d = length(off - one.spot.normal * dot(off, one.spot.normal));
            if (abs(dot(off, one.spot.normal)) > 0.03f || d > r * 2.1f) continue;
            // Highest at the horn, and gone at twice its width
            const f32 t = saturate((d - r * 0.8f) / (r * 1.3f)), height = r * 0.34f * (1.0f - t) * (1.0f - t);
            head.positions[i] += one.spot.normal * height;
            if (d > 1e-5f && t > 0.0f) head.normals[i] = normalize(head.normals[i] + normalize(off - one.spot.normal * dot(off, one.spot.normal)) * (0.5f * (1.0f - t)));
        }
    }
}

// --- The horns themselves ---------------------------------------------------------------------------------------------------

namespace {

struct Colors {
    Vec3 horn, tip;
    f32 worn, rings;
    u32 seed;
};

// What a horn looks like at a place: rings, ridges, chips, and its color
f32 surface(const Colors& c, const Style& style, const Ring& ring, f32 angle, f32 radius, Vec3& color) {
    const f32 t = ring.t;
    f32 out = 1.0f, dark = 0.0f;
    if (style.rings > 0.0f && c.rings > 0.01f) {
        // Each ring rises slowly and ends in an edge; they become finer and weaker towards the tip, and lie flat behind
        const f32 along = 1.0f - pow(1.0f - t, 1.35f), way = along * style.rings, part = way - floor(way), fades = (1.0f - smoothstep(0.55f, 0.85f, t)) * (0.62f + 0.38f * sin(angle)) * 2.0f * c.rings;
        const f32 swell = part < 0.75f ? pow(part / 0.75f, 0.7f) : 1.0f - smoothstep(0.75f, 1.0f, part);
        out += style.deep * fades * (swell - 0.45f);
        dark += fades * 0.62f * (1.0f - smoothstep(0.0f, 0.32f, min(part, 1.0f - part)));
    }
    if (style.screw > 0.0f && style.deep > 0.0f) {
        const f32 groove = 0.5f + 0.5f * cos(angle * (style.coil > 0.5f ? 1.0f : 2.0f) - t * style.screw * kTwoPi);
        out += style.deep * (0.4f + 1.2f * c.rings) * (groove - 0.5f) * (1.0f - 0.6f * t), dark += (1.0f - groove) * 0.3f * (0.3f + c.rings);
    }
    // Long grooves, as horn has them
    const f32 grain = rough({cos(angle) * 2.2f + static_cast<f32>(c.seed % 97), sin(angle) * 2.2f, t * 3.0f});
    out += 0.025f * grain, dark += 0.07f * grain;
    if (c.worn > 0.0f) {
        const Vec3 at = ring.at * 55.0f + Vec3{cos(angle), sin(angle), 0.0f} * (radius * 60.0f);
        const f32 chip = smoothstep(0.62f - 0.45f * c.worn, 0.9f - 0.3f * c.worn, rough(at)) * c.worn;
        out -= 0.13f * chip, dark -= 0.35f * chip;
        const f32 scratch = smoothstep(0.75f, 0.95f, rough({at.x * 0.5f, at.y * 2.6f, at.z * 0.5f + 9.0f})) * c.worn;
        dark += 0.5f * scratch;
    }
    // (Antlers are only polished a little darker at their ends)
    const bool antler = style.id[0] == 'a';
    const Vec3 base = mix(c.horn, c.tip, antler ? 0.55f * smoothstep(0.7f, 1.0f, t) : smoothstep(0.42f, 0.95f, t));
    // Dark where it grows out of the head
    dark += 0.25f * (1.0f - smoothstep(0.02f, 0.16f, t));
    color = base * clamp(1.0f - dark, 0.25f, 1.35f);
    return max(out, 0.3f);
}

void horn(Shaper& shaper, const Colors& c, const Style& style, Array<Ring>& rings, u32 sides, f32 stump) {
    if (stump >= 1.0f) {
        if (c.worn > 0.65f) stump = 1.0f - 0.16f * (c.worn - 0.4f); // the tip is blunt
        else {
            shaper.tube(rings.span(), sides, [&](u32 r, f32 angle, Vec3& color) { return surface(c, style, rings[r], angle, rings[r].wide, color); });
            return;
        }
    }
    // Broken off: a rough edge, and the lighter inside
    Array<Ring> kept;
    for (const Ring& ring : rings) {
        if (ring.t < stump) kept.push(ring);
    }
    const Ring end = at(rings.span(), stump);
    const u32 last = kept.size();
    kept.push(end);
    Ring in = end;
    in.at -= end.along * (end.wide * 0.35f), in.wide *= 0.62f, in.high *= 0.62f, kept.push(in);
    in.at += end.along * (end.wide * 0.25f), in.wide = in.high = 0.0f, kept.push(in);
    shaper.tube(kept.span(), sides, [&](u32 r, f32 angle, Vec3& color) {
        const f32 out = surface(c, style, kept[min(r, last)], angle, kept[min(r, last)].wide, color);
        if (r > last) color = mix(c.horn, Vec3{0.75f, 0.66f, 0.5f}, 0.55f) * (r == last + 1 ? 0.5f : 0.8f);
        return r == last ? out * (0.86f + 0.16f * rough({angle * 1.7f, stump * 40.0f, 3.0f})) : out;
    });
}

// A tine of an antler, from a place on its beam
void tine(Shaper& shaper, const Colors& c, const Style& style, const Ring& from, Vec3 along, f32 length, f32 radius, f32 curl) {
    Array<Ring> rings;
    sweep(from.at - along * (from.wide * 0.3f), along, from.along, length, Bends{{0, 0, 0}, normalize(cross(along, Vec3{0, 1, 0})) * curl, normalize(cross(along, Vec3{0, 1, 0})) * curl}, 9, rings);
    for (Ring& ring : rings) ring.wide = ring.high = radius * pow(1.0f - ring.t, 0.6f) * (1.0f + 0.35f * (1.0f - smoothstep(0.0f, 0.25f, ring.t))), ring.tie = from.tie;
    shaper.tube(rings.span(), 7, [&](u32 r, f32 angle, Vec3& color) {
        Ring shown = rings[r];
        shown.t = 0.35f + 0.65f * shown.t;
        return surface(c, style, shown, angle, shown.wide, color);
    });
}

void antlers(Shaper& shaper, const Colors& c, const Rooted& one, f32 length) {
    const Style& style = *one.horn.style;
    const StringView id(style.id);
    Array<Ring> rings = one.rings;
    // The burr at the foot
    for (Ring& ring : rings) {
        const f32 burr = exp(-square((ring.t - 0.055f * 0.48f / max(length, 0.1f)) * 28.0f * length / 0.48f)) * 0.55f;
        ring.wide *= 1.0f + burr, ring.high *= 1.0f + burr;
    }
    const auto away = [&](const Ring& from, Vec3 wish) { return normalize(wish + from.along * 0.25f); };
    if (id == "antlersBroad") {
        horn(shaper, c, style, rings, 10, 1.0f);
        // A blade like a hand, bent up around the head, with a finger at the end of each of its ribs
        constexpr u32 kFingers = 7, kEach = 4, kAcross = kFingers * kEach, kRows = 8;
        const Ring foot = at(rings.span(), 0.5f);
        const f32 size = length * 0.88f, thick = foot.wide * 0.55f;
        for (const f32 face : few(1.0f, -1.0f)) {
            Array<Point> points;
            for (u32 r = 0; r <= kRows; ++r) {
                for (u32 k = 0; k <= kAcross; ++k) {
                    const f32 share = static_cast<f32>(k) / static_cast<f32>(kAcross), a = lerp(-0.75f, 1.05f, share), t = static_cast<f32>(r) / static_cast<f32>(kRows), finger = static_cast<f32>(k) / static_cast<f32>(kEach);
                    const f32 point = 1.0f - abs(finger - floor(finger + 0.5f)) * 2.0f; // 1 on a rib
                    const bool rim = k == 0 || k == kAcross;
                    const f32 reach = size * (0.62f + 0.12f * sin(share * kPi)) * (1.0f + 0.42f * smoothstep(0.55f, 1.0f, t) * pow(point, 1.3f) * (0.75f + 0.25f * chance(c.seed, 411 + static_cast<u32>(finger + 0.5f))));
                    const f32 far = t * reach;
                    // In front of the head it turns forward, behind it back; both edges bend up
                    const Vec3 flat = normalize(Vec3{0.92f, 0.34f, 0.0f} * cos(a) + Vec3{0.12f, 0.16f, 1.0f} * -sin(a));
                    const Vec3 at = foot.at + flat * far + Vec3{-0.12f, 1.0f, 0.0f} * (0.62f * far * far / size) * (0.7f + 0.3f * abs(sin(a)));
                    const Vec3 normal = normalize(Vec3{-0.55f, 0.8f, 0.0f});
                    const f32 half = rim || r == kRows ? 0.0f : thick * (1.0f - 0.72f * t) * (0.55f + 0.45f * point);
                    Point p;
                    p.at = at + normal * (half * face), p.tie = foot.tie, p.uv = {share * 0.4f, t * 0.4f};
                    const f32 dark = 0.18f * (1.0f - point) * (1.0f - t) + 0.1f * rough({share * 9.0f, t * 4.0f, 1.0f});
                    p.color = mix(c.horn, c.tip, 0.6f * smoothstep(0.7f, 1.0f, t) * point) * (1.0f - dark);
                    points.push(p);
                }
            }
            if (face < 0.0f) { // turned over
                for (u32 r = 0; r <= kRows; ++r) {
                    for (u32 k = 0; k < (kAcross + 1) / 2; ++k) swap(points[r * (kAcross + 1) + k], points[r * (kAcross + 1) + kAcross - k]);
                }
            }
            shaper.sheet(points.span(), kAcross, false);
        }
        // The brow tine
        tine(shaper, c, style, at(rings.span(), 0.3f), away(at(rings.span(), 0.3f), {0.35f, 0.35f, -0.9f}), length * 0.42f, rings[0].wide * 0.55f, 0.9f);
        return;
    }
    horn(shaper, c, style, rings, 9, 1.0f);
    const f32 thick = one.rings[0].wide;
    if (id == "antlersYoung") {
        tine(shaper, c, style, at(rings.span(), 0.48f), away(at(rings.span(), 0.48f), {0.15f, 0.75f, -0.75f}), length * 0.42f, thick * 0.62f, 0.5f);
        return;
    }
    const f32 even = 0.9f + 0.2f * chance(c.seed, 401);
    tine(shaper, c, style, at(rings.span(), 0.07f), away(at(rings.span(), 0.07f), {0.12f, 0.30f, -1.0f}), length * 0.34f * even, thick * 0.6f, 1.1f);
    tine(shaper, c, style, at(rings.span(), 0.30f), away(at(rings.span(), 0.30f), {0.35f, 0.45f, -0.85f}), length * 0.24f, thick * 0.5f, 0.9f);
    tine(shaper, c, style, at(rings.span(), 0.58f), away(at(rings.span(), 0.58f), {0.15f, 0.85f, -0.55f}), length * 0.32f * even, thick * 0.52f, 0.6f);
    tine(shaper, c, style, at(rings.span(), 0.78f), away(at(rings.span(), 0.78f), {-0.35f, 0.85f, 0.45f}), length * 0.24f, thick * 0.42f, 0.3f);
}

} // namespace

bool hornAt(f32 side, f32 t, Spot& spot, f32& radius) {
    for (const Rooted& one : rooted()) {
        if (one.side != side && one.horn.aside > 0.0f) continue;
        if (t > one.horn.stump) continue;
        const Ring ring = at(one.rings.span(), t);
        spot.at = {ring.at.x * one.side, ring.at.y, ring.at.z}, spot.normal = {ring.along.x * one.side, ring.along.y, ring.along.z}, spot.tie = ring.tie, radius = max(ring.wide, ring.high);
        return true;
    }
    return false;
}

void growHorns(const Making& making, Array<Grown>& grown) {
    if (rooted().empty()) return;
    const custom::Traits& traits = making.traits;
    Grown& out = grown.emplace();
    Shaper shaper(out);
    const render::MaterialId stuff = stuffOf(making, "Horn");
    const Colors colors{colorOf(traits.color("species.hornColor")), colorOf(traits.color("species.hornTip")), traits.number("species.hornWorn"), traits.number("species.hornRings"), traits.seed()};
    const StringView jewelry = traits.choice("species.hornJewelry");
    const Vec3 white{1.0f};
    bool chained = false;
    for (const Rooted& one : rooted()) {
        const Style& style = *one.horn.style;
        const StringView id(style.id);
        shaper.side = one.side;
        shaper.use(stuff);
        Array<Ring> rings = one.rings;
        const f32 length = lengthOf(rings.span());
        const bool antler = id.startsWith("antlers");
        if (antler) antlers(shaper, colors, one, length);
        else horn(shaper, colors, style, rings, style.radius > 0.015f ? 14 : 9, one.horn.stump);

        // Jewelry: on all large ones, on every second of many small ones
        if (jewelry.empty() || jewelry == "none" || (style.length < 0.15f && id != "short" && (&one - rooted().data()) % 3 != 0)) continue;
        const f32 end = one.horn.stump;
        const auto ringAt = [&](f32 t, f32 thick, f32 loose) {
            const Ring r = at(rings.span(), t);
            shaper.torus(r.at, r.along, r.side, r.wide * loose + thick * 0.4f, r.high * loose + thick * 0.4f, thick, white, r.tie, 22, 8);
        };
        const auto band = [&](f32 from, f32 to) { // flat, with an edge on both sides
            Array<Ring> flat;
            constexpr f32 kAt[] = {0.0f, 0.0f, 0.12f, 0.2f, 0.5f, 0.8f, 0.88f, 1.0f, 1.0f}, kOut[] = {0.9f, 1.13f, 1.17f, 1.1f, 1.11f, 1.1f, 1.17f, 1.13f, 0.9f};
            for (u32 i = 0; i < 9; ++i) {
                Ring r = at(rings.span(), lerp(from, to, kAt[i]));
                r.wide *= kOut[i], r.high *= kOut[i], r.color = white * (kOut[i] == 1.1f ? 0.8f : 1.0f), flat.push(r);
            }
            shaper.tube(flat.span(), 16);
        };
        shaper.use(stuffOf(making, "Gold"));
        if (jewelry == "rings") {
            for (const f32 t : few(0.30f, 0.37f, 0.55f)) {
                if (t < end) ringAt(t, max(0.0016f, at(rings.span(), t).wide * 0.13f), 1.06f);
            }
        } else if (jewelry == "bands") {
            for (const f32 t : few(0.16f, 0.45f)) {
                if (t + 0.1f < end) band(t, t + 0.085f);
            }
        } else if (jewelry == "caps") {
            // Over the tip: a thimble with a rim, or over the stump
            const f32 from = end < 1.0f ? end - 0.09f : 0.74f;
            Array<Ring> cap;
            for (u32 i = 0; i <= 10; ++i) {
                const f32 t = static_cast<f32>(i) / 10.0f;
                Ring r = at(rings.span(), lerp(from, end, t));
                const f32 rim = i < 2 ? 1.32f : 1.14f;
                r.wide = i == 10 ? 0.0f : r.wide * rim + 0.0008f, r.high = i == 10 ? 0.0f : r.high * rim + 0.0008f, r.color = white, cap.push(r);
                if (i == 10) cap.back().at += r.along * 0.004f;
                if (i == 1) { // where the rim ends
                    Ring edge = at(rings.span(), lerp(from, end, 0.11f));
                    edge.wide *= 1.14f, edge.high *= 1.14f, cap.push(edge);
                }
            }
            shaper.tube(cap.span(), 14);
            if (antler) ringAt(0.2f, 0.0022f, 1.1f);
        } else if (jewelry == "chains") {
            // From one ring to another on the same horn, hanging in between; and from horn to horn in front of the brow, once
            const f32 low = 0.22f, high = min(0.68f, end - 0.05f);
            ringAt(low, 0.0022f, 1.08f);
            if (high > low + 0.1f) {
                ringAt(high, 0.0018f, 1.08f);
                const Ring a = at(rings.span(), low), b = at(rings.span(), high);
                Array<Vec3> hang;
                const f32 slack = distance(a.at, b.at) * 0.45f;
                for (u32 i = 0; i <= 10; ++i) {
                    const f32 t = static_cast<f32>(i) / 10.0f;
                    hang.push(lerp(a.at + a.side * a.wide * 0.9f, b.at + b.side * b.wide * 0.9f, t) + Vec3{0.35f, -1.0f, 0.0f} * (slack * 4.0f * t * (1.0f - t) * 0.6f));
                }
                shaper.chain(hang.span(), 0.0034f, white, a.tie, b.tie);
            }
            if (!chained && one.horn.aside > 0.0f && one.side > 0.0f) {
                for (const Rooted& other : rooted()) {
                    if (other.side > 0.0f || other.horn.aside != one.horn.aside || other.horn.above != one.horn.above) continue;
                    const Ring b = at(other.rings.span(), low), a = at(rings.span(), low);
                    const Vec3 from = a.at - a.along * 0.004f + Vec3{0, 0, -a.high * 1.05f}, to{-b.at.x, b.at.y, b.at.z - b.high * 1.05f};
                    Array<Vec3> hang;
                    const Vec3 middle = middleOf(face::shapedFace(making));
                    for (u32 i = 0; i <= 14; ++i) {
                        const f32 t = static_cast<f32>(i) / 14.0f;
                        Vec3 p = lerp(from, to, t) + Vec3{0, -1.0f, -0.3f} * (0.075f * t * (1.0f - t) * 4.0f);
                        Spot skin; // on the brow, not in it
                        const Vec3 way = normalize(p - middle);
                        if (seen().head.look(middle, way, 0.3f, skin, true) && distance(p, middle) < skin.far + 0.007f) p = skin.at + way * 0.007f;
                        hang.push(p);
                    }
                    shaper.chain(hang.span(), 0.0036f, white, a.tie, a.tie);
                    chained = true;
                    break;
                }
            }
        }
    }
    // The skin of a frill, from each spike to the next, on both sides and across the middle
    if (traits.is("species.horns", "frill")) {
        shaper.side = 1.0f;
        shaper.use(skinOf(making, "Frill"));
        Array<const Rooted*> order;
        for (u32 i = rooted().size(); i-- > 0;) {
            if (rooted()[i].side < 0.0f) order.push(&rooted()[i]);
        }
        for (const Rooted& one : rooted()) {
            if (one.side > 0.0f) order.push(&one);
        }
        for (u32 i = 0; i + 1 < order.size(); ++i) {
            constexpr u32 kAcross = 6, kRows = 7;
            Array<Point> points;
            for (u32 r = 0; r <= kRows; ++r) {
                const f32 t = static_cast<f32>(r) / static_cast<f32>(kRows) * 0.86f;
                const Ring a = at(order[i]->rings.span(), t), b = at(order[i + 1]->rings.span(), t);
                for (u32 k = 0; k <= kAcross; ++k) {
                    const f32 s = static_cast<f32>(k) / static_cast<f32>(kAcross), sag = 4.0f * s * (1.0f - s);
                    Point p;
                    p.at = lerp(Vec3{a.at.x * order[i]->side, a.at.y, a.at.z}, Vec3{b.at.x * order[i + 1]->side, b.at.y, b.at.z}, s);
                    // Between the spikes it hangs back to the head at its edge, and bends a little
                    p.at = lerp(p.at, lerp(order[i]->spot.at, order[i + 1]->spot.at, s), sag * 0.3f * t) + Vec3{0, 0, 0.007f * sag};
                    p.color = mix(Vec3{1.0f}, Vec3{0.62f}, t * (0.35f + 0.65f * sag)), p.uv = {s * 0.09f + static_cast<f32>(i) * 0.09f, t * 0.12f}, p.tie = a.tie;
                    points.push(p);
                }
            }
            shaper.sheet(points.span(), kAcross, false, true);
        }
    }
    shaper.use(stuff);
}

} // namespace nt::packs::models::beast
