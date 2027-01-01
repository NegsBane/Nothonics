#include "FaceBuild.h"

#include <Nothonics/Math/Scalar.h>

// Ears, made by the program so that every slider can shape them. An ear is a sheet around its opening: rings from there to the
// rim, over it and back to the head behind. Its outline is that of a human ear, and pointed ones have a leaf that grows out of it.
namespace nt::packs::models::face {

namespace {
f32 bump(f32 x) {
    const f32 h = 1.0f - x * x;
    return h > 0.0f ? h * h : 0.0f;
}

// What a style is made of. Lengths in meters, angles in radians: 0 is backwards, a quarter turn is up
struct Style {
    f32 tall = 1.0f, wide = 1.0f;    // of the round part
    f32 point = 0.0f, towards = 0.9f, base = 0.017f, leaf = 0.0f; // how far the tip is from the opening, where it points, half its width at the root, how much it swells on the way
    f32 bend = 0.0f;                 // turns the leaf along its length: up, or down below 0
    f32 out = 0.0f;                  // how far it stands off, besides the slider
    f32 cup = 0.0f;                  // how hollow the leaf is
    f32 notch = 0.0f;                // cuts in the rim
    f32 lobe = 1.0f;
};

Style styleOf(const custom::Traits& t) {
    const StringView id = t.choice("face.earStyle");
    Style s;
    const bool elf = t.isSpecies("elf"), gnome = t.isSpecies("gnome"), orc = t.isSpecies("orc"), fenhorn = t.isSpecies("fenhorn"), small = t.isSpecies("dwarf");
    if (elf) s = {.tall = 0.96f, .wide = 0.88f, .point = 0.092f, .towards = 0.86f, .base = 0.0150f, .leaf = 0.05f, .bend = 0.10f, .out = 0.02f, .cup = 0.0040f, .lobe = 0.55f};
    if (gnome) s = {.tall = 1.05f, .wide = 1.0f, .point = 0.066f, .towards = 0.80f, .base = 0.0205f, .leaf = 0.10f, .bend = 0.12f, .out = 0.30f, .cup = 0.0060f, .lobe = 0.7f};
    if (orc) s = {.tall = 0.92f, .wide = 0.95f, .point = 0.054f, .towards = 0.92f, .base = 0.0180f, .leaf = 0.04f, .bend = 0.05f, .out = 0.24f, .cup = 0.0035f, .lobe = 0.8f};
    if (fenhorn) s = {.tall = 0.95f, .wide = 0.92f, .point = 0.064f, .towards = 0.62f, .base = 0.0185f, .leaf = 0.10f, .bend = 0.16f, .out = 0.38f, .cup = 0.0060f, .lobe = 0.6f};
    if (small) s.tall = 1.08f, s.wide = 1.10f, s.lobe = 1.2f;
    if (id == "swept") s.point = 0.100f, s.towards = 0.62f, s.base = 0.0145f, s.bend = 0.0f, s.out = -0.06f;
    if (id == "upright") s.point = 0.088f, s.towards = 1.30f, s.base = 0.0155f, s.bend = 0.06f, s.out = 0.0f;
    if (id == "drooping") s.point = 0.104f, s.towards = 0.32f, s.base = 0.0155f, s.bend = -0.85f, s.out = 0.32f;
    if (id == "leaf") s.point = 0.092f, s.towards = 0.80f, s.base = 0.0150f, s.leaf = 0.55f, s.bend = 0.18f, s.out = 0.12f, s.cup = 0.0075f;
    if (id == "blade") s.point = 0.112f, s.towards = 0.96f, s.base = 0.0115f, s.leaf = -0.10f, s.bend = -0.06f, s.cup = 0.0020f;
    if (id == "short") s.point = 0.050f, s.towards = 0.98f, s.base = 0.0170f, s.leaf = 0.05f, s.out = 0.05f;
    if (id == "curled") s.point = gnome ? 0.076f : 0.090f, s.towards = 0.62f, s.bend = 1.35f, s.leaf = 0.12f, s.base = 0.0175f, s.out = 0.16f;
    if (id == "broad") s.point = gnome ? 0.072f : 0.080f, s.base = 0.0250f, s.leaf = 0.32f, s.towards = 0.78f, s.out = 0.26f, s.cup = 0.0085f;
    if (id == "round") s = Style{.tall = 1.0f, .wide = 1.0f, .out = 0.06f};
    if (id == "pointed") s.point = orc || fenhorn ? 0.076f : 0.046f, s.towards = 0.95f, s.base = 0.0175f, s.out += 0.04f, s.cup = max(s.cup, 0.003f);
    if (id == "notched") s.notch = 1.0f, s.point = orc || fenhorn ? max(s.point, 0.058f) : 0.0f;
    return s;
}

// The outline of a human ear around its opening, at twelve angles from backwards over the top
constexpr f32 kRound[12] = {0.0215f, 0.0262f, 0.0300f, 0.0296f, 0.0225f, 0.0150f, 0.0112f, 0.0122f, 0.0212f, 0.0238f, 0.0230f, 0.0204f};
f32 roundAt(f32 angle) {
    f32 at = angle / kTwoPi * 12.0f;
    at -= floor(at / 12.0f) * 12.0f;
    const u32 i = static_cast<u32>(at) % 12;
    const f32 t = at - floor(at), a = kRound[(i + 11) % 12], b = kRound[i], c = kRound[(i + 1) % 12], d = kRound[(i + 2) % 12];
    return b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
}
f32 length2(Vec2 p) { return sqrt(p.x * p.x + p.y * p.y); }
f32 falls3(f32 deep) { return 1.0f - smoothstep(-0.0005f, 0.0030f, deep); }
f32 turned(f32 a) { return a - kTwoPi * floor((a + kPi) / kTwoPi); }

struct Ear {
    Style s;
    f32 size, width, lobe, attached, flare;

    // How far the rim is from the opening in a direction
    f32 rim(f32 angle) const {
        const f32 up = sin(angle), back = cos(angle);
        f32 r = roundAt(angle);
        const f32 x = r * back * s.wide * width, y0 = r * up;
        // The lobe: larger, or grown to the head
        const f32 low = saturate((-y0 - 0.010f) / 0.016f), y = y0 * s.tall - low * (0.0072f * (lobe - 1.0f) - 0.0030f * attached);
        r = sqrt(x * x + y * y) * (1.0f + low * 0.10f * (lobe - 1.0f));
        if (s.point > 0.0f) {
            const f32 off = turned(angle - s.towards), c = cos(off), side = abs(sin(off));
            if (c > 0.0f) {
                const f32 b = s.base * width, straight = b * s.point / max(s.point * side + b * c, 1e-5f), share = saturate(straight / s.point);
                const f32 leaf = straight * (1.0f + s.leaf * 4.0f * share * (1.0f - share) * side * 1.6f);
                const f32 k = 0.006f, h = saturate(0.5f + 0.5f * (leaf - r) / k); // the larger one, without a corner between them
                r = lerp(r, leaf, h) + k * h * (1.0f - h);
            }
        }
        if (s.notch > 0.0f) {
            const f32 first = turned(angle - (s.point > 0.0f ? s.towards - 0.50f : 0.55f)), second = turned(angle - (s.point > 0.0f ? s.towards - 1.05f : -0.12f));
            r *= 1.0f - s.notch * (0.30f * saturate(1.0f - abs(first) / 0.13f) + 0.20f * saturate(1.0f - abs(second) / 0.10f));
        }
        return r * size;
    }
    // From the plane of the ear, x backwards and y up from its opening, to its place in it when the leaf is bent
    Vec2 bent(Vec2 p) const {
        if (s.bend == 0.0f || s.point <= 0.0f) return p;
        const Vec2 way{cos(s.towards), sin(s.towards)}, across{-way.y, way.x};
        const f32 along = p.x * way.x + p.y * way.y, beside = p.x * across.x + p.y * across.y, from = 0.018f * size, reach = max(s.point * size - from, 0.01f), t = max(along - from, 0.0f) / reach;
        if (t <= 0.0f) return p;
        const f32 angle = s.bend * t * t, turn = s.bend * t * t * t / 3.0f * 2.0f;
        const Vec2 middle{from + (along - from) * cos(turn), (along - from) * sin(turn)};
        const f32 c = cos(angle), sn = sin(angle);
        const Vec2 q{middle.x - beside * sn, middle.y + beside * c};
        return {way.x * q.x + across.x * q.y, way.y * q.x + across.y * q.y};
    }
};

// What somebody's ears are like, with all sliders
Ear earOf(const custom::Traits& t) {
    const f32 aged = t.aged(), old = aged * aged, length = t.share("face.earLength");
    Ear ear{styleOf(t), (1.0f + 0.24f * t.share("face.earSize")) * (1.0f + 0.10f * old), 1.0f + 0.30f * t.share("face.earWidth"), 1.0f, t.number("face.earlobeAttached"), 0.0f};
    ear.lobe = max(ear.s.lobe * (1.0f + 1.35f * t.share("face.earlobes")) + 0.45f * old, 0.05f);
    if (ear.s.point > 0.0f) ear.s.point *= length > 0.0f ? 1.0f + 0.75f * length : 1.0f + 0.36f * length, ear.s.tall *= 1.0f + 0.08f * length;
    else ear.s.tall *= 1.0f + 0.24f * length;
    ear.s.point = ear.s.point > 0.0f ? max(ear.s.point, 0.034f) : 0.0f;
    ear.flare = clamp(0.36f + ear.s.out + 0.46f * t.share("face.earAngle"), 0.05f, 1.25f);
    return ear;
}

// Where one of them stands, and how it lies
struct Seat {
    Ear ear;
    Spot root;
    Vec3 up, out, back, go; // go: what the shape of the face does to all of it
    f32 c, s, size;

    Seat(const Making& making, const Shaper& shaper, const Skin& skin, const Ear& its, f32 side) : ear(its), c(cos(its.flare)), s(sin(its.flare)), size(its.size) {
        const Vec3 at = faceOf(making.traits).ear + Vec3{0.0f, 0.0125f * making.traits.share("face.earHeight"), 0.0f};
        if (!skin.hit({side * 0.2f, at.y, at.z}, {-side, 0.0f, 0.0f}, root)) root = {{at.x * side, at.y, at.z}, {side, 0.0f, 0.0f}, {}};
        // The plane of the ear: backwards along the skin, upwards, and away from the head
        up = normalize(Vec3{0.0f, 1.0f, 0.10f}), out = normalize(Vec3{side, 0.10f * side * root.out.x, clamp(root.out.z, -0.3f, 0.3f)}), back = normalize(Vec3{0.0f, 0.0f, 1.0f} - out * out.z);
        go = shaper.move(root.at, true) - root.at;
    }
    Vec3 place(Vec2 flat, f32 raised, f32 held) const {
        const Vec2 p = ear.bent(flat);
        // It begins a little before the opening and turns away from the head from there on
        const f32 x = p.x + 0.0075f * size, stands = x > 0.0f ? x : x * 0.35f;
        Vec3 q = root.at + back * (x * c - raised * s - 0.0075f * size) + up * p.y + out * (stands * s + raised * c + 0.0012f);
        if (held > 0.0f) { // the edge before the opening goes into the skin of the face
            const Vec3 pressed = q - out * (dot(q - root.at, out) + 0.0016f);
            q = lerp(q, pressed, held);
        }
        return q;
    }
};

void addHumanEars(const Making& making, const Shaper& shaper, const Skin& skin, Array<Grown>& grown) {
    const custom::Traits& t = making.traits;
    const Ear ear = earOf(t);
    constexpr u32 kAround = 40;
    // The first ring lies in the opening, those up to 1 on the front, the rest behind: how far out, and which side
    static constexpr struct {
        f32 r;
        bool behind;
    } kRings[] = {{0.12f, false}, {0.26f, false}, {0.40f, false}, {0.52f, false}, {0.64f, false}, {0.76f, false}, {0.86f, false}, {0.94f, false}, {1.0f, false}, {0.985f, true}, {0.90f, true}, {0.74f, true}, {0.55f, true}, {0.36f, true}};
    constexpr u32 kCount = sizeof(kRings) / sizeof(kRings[0]);
    // More points where the leaf is narrow: half of them go around evenly, half are drawn towards the tip
    f32 angles[kAround];
    for (u32 i = 0; i < kAround; ++i) {
        const f32 u = 2.0f * static_cast<f32>(i) / static_cast<f32>(kAround) - 1.0f; // -1 … 1, 0 at the tip
        angles[i] = ear.s.towards + kPi * (ear.s.point > 0.0f ? u * lerp(0.22f, 1.0f, u * u) : u);
    }
    Clay clay(making);
    for (const f32 side : kSides) {
        const Seat seat(making, shaper, skin, ear, side);
        const Spot& root = seat.root;
        const Vec3 &out = seat.out, &go = seat.go;
        const u32 first = clay.mesh.positions.size();
        const f32 size = ear.size;
        const auto place = [&](Vec2 flat, f32 raised, f32 held) { return seat.place(flat, raised, held); };
        const auto relief = [&](Vec2 p, f32 edge, f32 angle, f32 r) {
            // Heights of the front: a rolled rim, the groove inside it, the fold before the groove, and the bowl with the opening
            const f32 away = length2(p) / size, d = edge / size, front = saturate(-cos(angle) * 1.4f), low = saturate((-p.y / size - 0.017f) / 0.007f), leaf = ear.s.point > 0.0f ? saturate((away - 0.022f) / 0.02f) : 0.0f, up_ = saturate(0.5f + cos(turned(angle - 0.5f)));
            f32 h = 0.0034f * bump((d - 0.0020f) / 0.0040f) * (1.0f - 0.75f * low) * (1.0f - 0.6f * front) * (1.0f - 0.45f * leaf);
            h -= 0.0016f * bump((d - 0.0068f) / 0.0036f) * (1.0f - low) * (1.0f - leaf);
            h += 0.0030f * bump((away - 0.0140f) / 0.0050f) * up_ * (1.0f - low) * (1.0f - front) * (1.0f - 0.55f * leaf);
            h -= 0.0078f * bump(away / 0.0128f) * (1.0f - low);
            h += 0.0046f * bump((away - 0.0088f) / 0.0040f) * bump(turned(angle - 3.02f) / 0.62f); // the flap before the opening
            h += 0.0024f * bump((away - 0.0125f) / 0.0045f) * bump(turned(angle + 1.15f) / 0.42f); // and the one across from it
            if (leaf > 0.0f) h -= ear.s.cup * leaf * bump(clamp(r, 0.0f, 1.0f) * abs(sin(turned(angle - ear.s.towards))) * 2.2f - 0.0f) * saturate(d / 0.006f);
            return h * size;
        };
        for (u32 ring = 0; ring < kCount; ++ring) {
            const f32 r = kRings[ring].r;
            for (u32 i = 0; i < kAround; ++i) {
                const f32 angle = angles[i], far = ear.rim(angle), front = smoothstep(0.35f, 0.85f, -cos(angle)), off = turned(angle - ear.s.towards);
                const Vec2 p{cos(angle) * far * r, sin(angle) * far * r};
                // The nearest edge of a long leaf is at its side, not at its tip
                const f32 edge = far * (1.0f - r) * lerp(1.0f, 0.42f, ear.s.point > 0.0f ? saturate(1.0f - abs(off) / 0.5f) : 0.0f);
                f32 h = relief(p, edge, angle, r), shade = 1.0f;
                const f32 thick = (0.0030f + 0.0022f * saturate((-p.y / size - 0.015f) / 0.01f)) * size;
                f32 held = front * smoothstep(0.62f, 1.0f, r) * (0.55f + 0.45f * ear.attached);
                if (ear.attached > 0.0f) held = max(held, ear.attached * bump(turned(angle + 1.95f) / 0.8f) * smoothstep(0.5f, 1.0f, r)); // its lobe too
                Vec3 q;
                if (kRings[ring].behind) {
                    const f32 in = 1.0f - r;
                    h = min(h, 0.0f) * 0.4f - thick * (in < 0.05f ? 0.35f : 1.0f);
                    q = place(p, h, held);
                    if (r < 0.6f) q = q - out * (dot(q - root.at, out) + 0.004f) * smoothstep(0.60f, 0.36f, r); // back to the head
                    shade = r < 0.6f ? 0.62f : 0.86f;
                } else {
                    q = place(p, h, held);
                    const f32 away = length2(p) / size;
                    shade = clamp(1.0f - 0.62f * bump(away / 0.0110f) - 0.26f * bump((edge / size - 0.0066f) / 0.0040f) * (1.0f - front), 0.30f, 1.0f);
                }
                const f32 thin = smoothstep(0.35f, 0.95f, r) * (1.0f - front); // light shines through it
                clay.point(q + go, out, {side * p.x, p.y}, Vec3{sqrt(shade), shade * (1.0f - 0.16f * thin), shade * (1.0f - 0.20f * thin)});
            }
        }
        // The ground of the opening
        const u32 middle = clay.point(place({0.0f, 0.0f}, -0.0088f * size, 0.0f) + go, out, {0.0f, 0.0f}, Vec3{0.45f, 0.22f, 0.20f});
        for (u32 i = 0; i < kAround; ++i) {
            const u32 a = first + i, b = first + (i + 1) % kAround;
            if (side < 0.0f) clay.mesh.indices.pushAll(middle, b, a);
            else clay.mesh.indices.pushAll(middle, a, b);
        }
        clay.sheet(first, kAround, kCount, side < 0.0f, true);
        clay.light(first);
        // Where it comes out of the face it has the light of the face
        for (u32 i = first; i < clay.mesh.positions.size(); ++i) {
            const f32 deep = dot(clay.mesh.positions[i] - go - root.at, out);
            const f32 joined = falls3(deep) * saturate(-(clay.mesh.positions[i].z - go.z - root.at.z) / 0.006f + 0.3f);
            clay.mesh.normals[i] = normalize(lerp(clay.mesh.normals[i], root.out, saturate(joined)));
        }
    }
    Grown one;
    one.mesh = move(clay.mesh), one.faced = true, one.part = Part{"Ears", 1, "Ears", true, true};
    one.materials.push(skinMaterial(making, "Ears", "Ears", "Skin@skin"));
    skin::lay(making, one.part, one.mesh);
    grown.push(move(one));
}

} // namespace

static bool earsSeen(const Making& making) {
    if (!hasFace(making) || (hatBits(making) & (HidesEars | NoEars))) return false;
    return !(hatBits(making) & HidesHair) || (!making.traits.isSpecies("cinderscale") && styleOf(making.traits).point >= 0.06f); // long ones find their way out of a hood
}

bool onEar(const Making& making, f32 side, f32 t, EarSpot& spot) {
    if (making.traits.isSpecies("cinderscale")) return !(hatBits(making) & HidesEars) && hasFace(making) && onDragonEar(making, side, t, spot);
    if (!earsSeen(making)) return false;
    const Face plain = faceOf(making.traits);
    Skin skin(making);
    skin.near({-0.2f, plain.ear.y - 0.03f, plain.ear.z - 0.02f}, {0.2f, plain.ear.y + 0.03f, plain.ear.z + 0.02f});
    const Seat seat(making, Shaper(making.traits, making.made), skin, earOf(making.traits), side);
    const Ear& ear = seat.ear;
    const auto edge = [&](f32 angle, f32 r) { return seat.place(Vec2{cos(angle), sin(angle)} * (ear.rim(angle) * r), -0.0012f * ear.size, 0.0f); };
    // The lowest place, and the highest one or the tip
    f32 low = -1.57f, high = ear.s.point > 0.0f ? ear.s.towards : 1.2f, least = 1e9f;
    for (f32 a = -2.3f; a < -0.7f; a += 0.05f) {
        if (const f32 y = edge(a, 1.0f).y; y < least) least = y, low = a;
    }
    // Evenly along the edge, whose angles are crowded at a tip
    constexpr u32 kSteps = 40;
    f32 angles[kSteps + 1], way[kSteps + 1] = {};
    for (u32 i = 0; i <= kSteps; ++i) {
        const f32 u = static_cast<f32>(i) / kSteps;
        angles[i] = lerp(low, high, 1.0f - (1.0f - u) * (1.0f - u));
        if (i) way[i] = way[i - 1] + distance(edge(angles[i], 1.0f), edge(angles[i - 1], 1.0f));
    }
    const f32 wanted = saturate(t) * way[kSteps];
    u32 i = 1;
    while (i < kSteps && way[i] < wanted) ++i;
    const f32 angle = lerp(angles[i - 1], angles[i], saturate((wanted - way[i - 1]) / max(way[i] - way[i - 1], 1e-6f)));
    const Vec3 at = edge(angle, 1.0f), before = edge(angle - 0.03f, 1.0f), after = edge(angle + (t > 0.97f ? 0.0f : 0.03f), 1.0f);
    spot.face = normalize(seat.out * seat.c - seat.back * seat.s);
    spot.along = normalize(after - before);
    spot.out = normalize(cross(spot.along, spot.face));
    const Vec3 inside = edge(angle, 0.8f);
    if (dot(spot.out, at - inside) < 0.0f) spot.out = spot.out * -1.0f;
    if (t > 0.97f && ear.s.point > 0.0f) spot.out = normalize(at - edge(angle, 0.85f)), spot.along = normalize(cross(spot.face, spot.out)) * (cross(spot.face, spot.out).y < 0.0f ? -1.0f : 1.0f);
    spot.at = at + seat.go, spot.thick = 0.0034f * ear.size;
    return true;
}

void addEars(const Making& making, const Shaper& shaper, Array<Grown>& grown) {
    if (!earsSeen(making)) return;
    const Face plain = faceOf(making.traits);
    Skin skin(making);
    skin.near({-0.2f, plain.ear.y - 0.03f, plain.ear.z - 0.02f}, {0.2f, plain.ear.y + 0.03f, plain.ear.z + 0.02f});
    if (making.traits.isSpecies("cinderscale")) return;
    addHumanEars(making, shaper, skin, grown);
}

} // namespace nt::packs::models::face
