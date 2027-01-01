#include "FaceBuild.h"

#include <Nothonics/Math/Scalar.h>

// What stands on the head of a cinderscale besides horns: spikes at the cheeks and along the crown, sails, frills, and what it
// has for ears. It is put on the head as that was modeled; the face takes it along.
namespace nt::packs::models::face {

namespace {
struct Growth {
    const Making& making;
    Skin skin;
    Face m;
    Clay horn, hide, web;
    f32 size;

    explicit Growth(const Making& all) : making(all), skin(all), m(faceOf(all.traits)), horn(all), hide(all), web(all), size(1.0f + 0.55f * all.traits.share("species.crestSize")) { skin.near({-1.0f, 1.0f, -1.0f}, {1.0f, 3.0f, 1.0f}); }

    bool find(Vec3 from, Vec3 towards, Spot& spot) const { return skin.hit(from, towards - from, spot); }
    // Out of the skin at a place, leaning in a direction and bent by a third one
    void spike(const Spot& spot, Vec3 lean, Vec3 bend, f32 length, f32 radius, f32 flat = 0.8f) {
        constexpr u32 kSteps = 8;
        Vec3 way[kSteps], shades[kSteps];
        f32 radii[kSteps];
        const Vec3 dir = normalize(lean);
        for (u32 i = 0; i < kSteps; ++i) {
            const f32 t = static_cast<f32>(i) / (kSteps - 1);
            way[i] = spot.at - spot.out * (radius * 0.7f) + dir * (length * t) + bend * (length * t * t);
            radii[i] = radius * (i == 0 ? 1.15f : 1.0f) * pow(1.0f - t, 0.78f) + 0.0002f, shades[i] = Vec3(lerp(0.55f, 1.0f, smoothstep(0.0f, 0.6f, t)));
        }
        const Vec3 across = abs(dir.x) > 0.8f ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
        horn.tube({way, kSteps}, {radii, kSteps}, 7, across, flat, {shades, kSteps});
        // A ring of hide around its foot, so that it does not stick in the skin like a nail
        const Vec3 foot[] = {spot.at - spot.out * (radius * 0.9f), spot.at - spot.out * (radius * 0.9f) + dir * (radius * 1.15f) + bend * 0.0f, spot.at - spot.out * (radius * 0.9f) + dir * (radius * 1.9f)};
        const f32 wide[] = {radius * 1.65f, radius * 1.38f, radius * 0.86f};
        const Vec3 dark[] = {Vec3(0.75f), Vec3(0.9f), Vec3(0.6f)};
        hide.tube({foot, 3}, {wide, 3}, 7, across, flat, {dark, 3});
    }
    // Skin that is stretched between rays: for each ray its foot and its tip
    void sail(Span<const Vec3> feet, Span<const Vec3> tips, Vec3 side, f32 ray, bool pale = false) {
        constexpr u32 kUp = 6;
        const u32 rays = static_cast<u32>(feet.size()), wide = rays * 2 - 1;
        for (const f32 face : kSides) {
            const u32 first = web.mesh.positions.size();
            for (u32 r = 0; r < kUp; ++r) {
                const f32 t = static_cast<f32>(r) / (kUp - 1);
                for (u32 i = 0; i < wide; ++i) {
                    const u32 k = i / 2;
                    const bool between = i % 2 == 1;
                    const Vec3 foot = between ? (feet[k] + feet[k + 1]) * 0.5f : feet[k], tip = between ? lerp(foot, (tips[k] + tips[k + 1]) * 0.5f, 0.76f) : tips[k];
                    const Vec3 at = lerp(foot, tip, t * (between ? 1.0f : 0.985f)) + side * (face * 0.0006f + (between ? 0.0016f * sin(t * kPi) : 0.0f));
                    web.point(at, side * face, {static_cast<f32>(i) * 0.012f, t * distance(foot, tip)}, lerp(0.62f, 1.0f, t) * (between ? 1.0f : 0.85f));
                }
            }
            web.sheet(first, wide, kUp, face < 0.0f);
        }
        for (u32 i = 0; i < rays; ++i) {
            constexpr u32 kSteps = 6;
            Vec3 way[kSteps], shades[kSteps];
            f32 radii[kSteps];
            for (u32 s = 0; s < kSteps; ++s) {
                const f32 t = static_cast<f32>(s) / (kSteps - 1);
                way[s] = lerp(feet[i], tips[i], t * 1.06f), radii[s] = ray * (1.0f - 0.85f * t) + 0.0002f, shades[s] = Vec3(lerp(0.7f, 1.0f, t));
            }
            (pale ? horn : hide).tube({way, kSteps}, {radii, kSteps}, 6, side, 1.0f, {shades, kSteps});
        }
    }
};

void cheeks(Growth& g) {
    // Behind the jaw, one above the other, the longest in the middle; and two small ones below the chin
    for (const f32 side : kSides) {
        for (u32 i = 0; i < 4; ++i) {
            const f32 t = static_cast<f32>(i) / 3.0f, y = lerp(g.m.ear.y + 0.006f, g.m.jaw.y - 0.006f, t), z = lerp(g.m.ear.z + 0.014f, g.m.jaw.z - 0.004f, t);
            Spot spot;
            if (!g.find({side * 0.2f, y, z}, {0.0f, y, z}, spot)) continue;
            const f32 length = (0.050f - 0.030f * ((t - 0.35f) * (t - 0.35f)) * 2.2f) * g.size;
            g.spike(spot, Vec3{side * 0.62f, lerp(0.16f, -0.42f, t), 0.86f}, Vec3{side * -0.18f, 0.14f, 0.0f}, length, 0.0078f * sqrt(g.size), 0.62f);
        }
        Spot spot;
        const Vec3 under{side * 0.010f, g.m.chin.y - 0.05f, g.m.chin.z + 0.012f};
        if (g.find(under, {under.x, g.m.chin.y + 0.02f, under.z}, spot)) g.spike(spot, Vec3{side * 0.16f, -1.0f, 0.55f}, Vec3{0.0f, 0.0f, 0.15f}, 0.019f * g.size, 0.0046f * sqrt(g.size));
    }
}
// Places along the middle of the head, from the forehead to the nape: t from 0 to 1
bool ridge(const Growth& g, f32 t, Spot& spot) {
    const Vec3 middle{0.0f, g.m.ear.y + 0.014f, g.m.ear.z - 0.004f};
    const f32 angle = lerp(0.95f, 2.95f, t); // from ahead over the top to behind
    const Vec3 way{0.0f, sin(angle), -cos(angle)};
    return g.find(middle + way * 0.3f, middle, spot);
}
void crown(Growth& g) {
    for (u32 i = 0; i < 6; ++i) {
        const f32 t = static_cast<f32>(i) / 5.0f;
        Spot spot;
        if (!ridge(g, t, spot)) continue;
        g.spike(spot, spot.out + Vec3{0.0f, 0.10f, 0.75f}, Vec3{0.0f, -0.10f, 0.20f}, (0.029f + 0.018f * sin(t * kPi)) * g.size, 0.0094f * sqrt(g.size), 0.50f);
    }
}
void crownSail(Growth& g) {
    constexpr u32 kRays = 7;
    Vec3 feet[kRays], tips[kRays];
    for (u32 i = 0; i < kRays; ++i) {
        const f32 t = static_cast<f32>(i) / (kRays - 1);
        Spot spot;
        if (!ridge(g, t * 0.96f, spot)) return;
        feet[i] = spot.at - spot.out * 0.004f, tips[i] = spot.at + normalize(spot.out + Vec3{0.0f, 0.18f, 0.35f}) * ((0.022f + 0.040f * sin(0.35f + t * 2.3f)) * g.size);
    }
    g.sail({feet, kRays}, {tips, kRays}, {1.0f, 0.0f, 0.0f}, 0.0030f);
}
void frill(Growth& g) {
    for (const f32 side : kSides) {
        constexpr u32 kRays = 6;
        Vec3 feet[kRays], tips[kRays];
        for (u32 i = 0; i < kRays; ++i) {
            const f32 t = static_cast<f32>(i) / (kRays - 1), y = lerp(g.m.temple.y + 0.030f, g.m.jaw.y - 0.004f, t), z = g.m.ear.z + 0.018f + 0.010f * sin(t * kPi);
            Spot spot;
            if (!g.find({side * 0.25f, y, z}, {0.0f, y, z}, spot)) return;
            const f32 angle = lerp(0.85f, -0.75f, t), length = (0.050f + 0.022f * sin(t * kPi)) * g.size;
            feet[i] = spot.at - spot.out * 0.004f, tips[i] = spot.at + normalize(Vec3{side * 0.80f, sin(angle), 0.62f}) * length;
        }
        const Vec3 out = normalize(cross(tips[2] - feet[2], feet[4] - feet[1]));
        g.sail({feet, kRays}, {tips, kRays}, out * (out.z < 0.0f ? 1.0f : -1.0f), 0.0031f);
    }
}
// Long ones that sweep back from the cheeks, the longest in the middle, and a few small ones at the end of the brow
void swept(Growth& g) {
    for (const f32 side : kSides) {
        for (u32 i = 0; i < 5; ++i) {
            const f32 t = static_cast<f32>(i) / 4.0f, y = lerp(g.m.temple.y + 0.004f, g.m.jaw.y - 0.004f, t), z = lerp(g.m.ear.z + 0.006f, g.m.jaw.z + 0.004f, t);
            Spot spot;
            if (!g.find({side * 0.2f, y, z}, {0.0f, y, z}, spot)) continue;
            const f32 length = (0.088f - 0.150f * (t - 0.38f) * (t - 0.38f)) * g.size;
            g.spike(spot, Vec3{side * 0.50f, lerp(0.42f, -0.34f, t), 1.0f}, Vec3{side * -0.20f, 0.16f, 0.05f}, length, 0.0098f * sqrt(g.size), 0.60f);
        }
        for (u32 i = 0; i < 3; ++i) {
            const f32 t = static_cast<f32>(i) / 2.0f;
            const Vec3 at = lerp(g.m.brow[3], g.m.temple, t) + Vec3{0.0f, 0.006f + 0.008f * t, 0.0f};
            Spot spot;
            if (g.find({side * 0.2f, at.y + 0.03f, at.z}, {0.0f, at.y - 0.02f, at.z}, spot)) g.spike(spot, Vec3{side * 0.55f, 0.55f, 0.9f}, Vec3{side * -0.1f, 0.05f, 0.1f}, (0.018f + 0.010f * t) * g.size, 0.0050f * sqrt(g.size), 0.7f);
        }
    }
}
// Webbed fins at the cheeks with pale spines, folded back
void fins(Growth& g) {
    for (const f32 side : kSides) {
        constexpr u32 kRays = 6;
        Vec3 feet[kRays], tips[kRays];
        for (u32 i = 0; i < kRays; ++i) {
            const f32 t = static_cast<f32>(i) / (kRays - 1), y = lerp(g.m.ear.y + 0.030f, g.m.jaw.y + 0.006f, t), z = g.m.ear.z + 0.004f + 0.012f * sin(t * kPi);
            Spot spot;
            if (!g.find({side * 0.25f, y, z}, {0.0f, y, z}, spot)) return;
            const f32 angle = lerp(0.95f, -0.62f, t), length = (0.082f - 0.034f * t + 0.012f * sin(t * kPi)) * g.size;
            feet[i] = spot.at - spot.out * 0.004f, tips[i] = spot.at + normalize(Vec3{side * 0.58f, sin(angle), 0.95f}) * length;
        }
        const Vec3 out = normalize(cross(tips[2] - feet[2], feet[4] - feet[1]));
        g.sail({feet, kRays}, {tips, kRays}, out * (out.z < 0.0f ? 1.0f : -1.0f), 0.0034f, true);
    }
}
// A crest of long blades from the back of the head, and two small ones at each cheek
void longCrest(Growth& g) {
    for (const f32 side : kSides) {
        for (u32 i = 0; i < 4; ++i) {
            const f32 t = static_cast<f32>(i) / 3.0f, angle = lerp(0.20f, 1.25f, t);
            const Vec3 middle{0.0f, g.m.ear.y + 0.020f, g.m.ear.z + 0.004f}, way = normalize(Vec3{side * sin(angle), cos(angle) * 0.95f + 0.10f, 0.55f});
            Spot spot;
            if (!g.find(middle + way * 0.3f, middle, spot)) continue;
            g.spike(spot, Vec3{side * lerp(0.10f, 0.42f, t), lerp(0.42f, 0.10f, t), 1.0f}, Vec3{side * -0.06f, 0.18f, 0.10f}, lerp(0.125f, 0.070f, t) * g.size, lerp(0.0100f, 0.0078f, t) * sqrt(g.size), 0.42f);
        }
        for (u32 i = 0; i < 2; ++i) {
            const f32 y = lerp(g.m.ear.y - 0.010f, g.m.jaw.y + 0.004f, static_cast<f32>(i)), z = g.m.ear.z + 0.008f;
            Spot spot;
            if (g.find({side * 0.2f, y, z}, {0.0f, y, z}, spot)) g.spike(spot, Vec3{side * 0.45f, -0.10f - 0.15f * static_cast<f32>(i), 1.0f}, Vec3{side * -0.15f, 0.12f, 0.0f}, (0.044f - 0.012f * static_cast<f32>(i)) * g.size, 0.0062f * sqrt(g.size), 0.6f);
        }
    }
}
void ears(Growth& g) {
    const custom::Traits& t = g.making.traits;
    const StringView style = t.choice("face.earStyle");
    const f32 size = 1.0f + 0.30f * t.share("face.earSize"), longer = 1.0f + 0.45f * t.share("face.earLength"), wider = 1.0f + 0.35f * t.share("face.earWidth"), high = 0.012f * t.share("face.earHeight"), out = 0.55f + 0.40f * t.share("face.earAngle");
    for (const f32 side : kSides) {
        Spot spot;
        const Vec3 at{side * 0.2f, g.m.ear.y + 0.004f + high, g.m.ear.z + 0.002f};
        if (!g.find(at, {0.0f, at.y, at.z}, spot)) continue;
        if (style == "fin") {
            constexpr u32 kRays = 5;
            Vec3 feet[kRays], tips[kRays];
            for (u32 i = 0; i < kRays; ++i) {
                const f32 s = static_cast<f32>(i) / (kRays - 1), angle = lerp(1.05f, -0.55f, s);
                feet[i] = spot.at - spot.out * 0.003f + Vec3{0.0f, (0.016f - 0.032f * s) * size * wider, 0.004f * sin(s * kPi)};
                tips[i] = feet[i] + normalize(Vec3{side * out, sin(angle) * wider, cos(angle)}) * ((0.046f - 0.020f * s) * size * longer);
            }
            const Vec3 away = normalize(cross(tips[2] - feet[2], feet[3] - feet[1]));
            g.sail({feet, kRays}, {tips, kRays}, away * (dot(away, spot.out) > 0.0f ? 1.0f : -1.0f), 0.0027f * size);
        } else if (style == "spiked") {
            static constexpr f32 kUp[] = {0.010f, 0.0f, -0.010f}, kLong[] = {0.030f, 0.040f, 0.024f};
            for (u32 i = 0; i < 3; ++i) {
                Spot one;
                const Vec3 from{side * 0.2f, at.y + kUp[i] * size * wider, at.z + 0.003f * static_cast<f32>(i)};
                if (g.find(from, {0.0f, from.y, from.z}, one)) g.spike(one, Vec3{side * out, 0.5f - 0.4f * static_cast<f32>(i), 0.9f}, Vec3{side * -0.1f, 0.1f, 0.0f}, kLong[i] * size * longer, 0.0050f * size);
            }
        } else {
            // An opening with a low rim, slanted backwards
            constexpr u32 kAround = 14, kRows = 4;
            static constexpr f32 kR[] = {1.55f, 1.05f, 0.80f, 0.45f}, kOut[] = {-0.0006f, 0.0022f, 0.0008f, -0.0040f}, kShade[] = {0.9f, 1.0f, 0.5f, 0.08f};
            const Vec3 back = normalize(Vec3{0.0f, 0.25f * 1.0f, 1.0f} - spot.out * dot(Vec3{0.0f, 0.25f, 1.0f}, spot.out)), up = normalize(cross(back, spot.out)) * (cross(back, spot.out).y < 0.0f ? -1.0f : 1.0f);
            const u32 first = g.hide.mesh.positions.size();
            for (u32 r = 0; r < kRows; ++r) {
                for (u32 i = 0; i < kAround; ++i) {
                    const f32 a = kTwoPi * static_cast<f32>(i) / kAround;
                    g.hide.point(spot.at + (back * (cos(a) * 0.0062f * wider) + up * (sin(a) * 0.0085f * longer)) * (kR[r] * size) + spot.out * (kOut[r] * size * (1.0f + 0.5f * (out - 0.55f))), spot.out, {cos(a) * 0.01f, sin(a) * 0.01f}, kShade[r]);
                }
            }
            g.hide.sheet(first, kAround, kRows, side > 0.0f, true);
            const u32 middle = g.hide.point(spot.at - spot.out * (0.0045f * size), spot.out, {}, 0.05f), last = first + (kRows - 1) * kAround;
            for (u32 i = 0; i < kAround; ++i) {
                if (side > 0.0f) g.hide.mesh.indices.pushAll(last + i, middle, last + (i + 1) % kAround);
                else g.hide.mesh.indices.pushAll(last + i, last + (i + 1) % kAround, middle);
            }
        }
    }
}
} // namespace

// The same numbers as in ears()
bool onDragonEar(const Making& making, f32 side, f32 t, EarSpot& ear) {
    const custom::Traits& traits = making.traits;
    const StringView style = traits.choice("face.earStyle");
    const f32 size = 1.0f + 0.30f * traits.share("face.earSize"), longer = 1.0f + 0.45f * traits.share("face.earLength"), wider = 1.0f + 0.35f * traits.share("face.earWidth"), high = 0.012f * traits.share("face.earHeight"), stands = 0.55f + 0.40f * traits.share("face.earAngle");
    const Face m = faceOf(traits);
    Skin skin(making);
    skin.near({-1.0f, 1.0f, -1.0f}, {1.0f, 3.0f, 1.0f});
    Spot spot;
    const Vec3 at{side * 0.2f, m.ear.y + 0.004f + high, m.ear.z + 0.002f};
    if (!skin.hit(at, {-side, 0.0f, 0.0f}, spot)) return false;
    if (style == "fin") { // on the ray that is nearest
        const f32 s = clamp(floor((1.0f - t) * 4.0f + 0.5f), 0.0f, 4.0f) * 0.25f, angle = lerp(1.05f, -0.55f, s);
        const Vec3 foot = spot.at - spot.out * 0.003f + Vec3{0.0f, (0.016f - 0.032f * s) * size * wider, 0.004f * sin(s * kPi)}, way = normalize(Vec3{side * stands, sin(angle) * wider, cos(angle)});
        ear.at = foot + way * ((0.046f - 0.020f * s) * size * longer * 0.90f), ear.out = way, ear.along = normalize(Vec3{0.0f, 1.0f, 0.0f} - way * way.y), ear.face = normalize(cross(ear.along, way)), ear.thick = 0.0032f * size;
    } else if (style == "spiked") { // around one of the spikes
        static constexpr f32 kUp[] = {0.010f, 0.0f, -0.010f}, kLong[] = {0.030f, 0.040f, 0.024f};
        const u32 i = t > 0.75f ? 0 : t > 0.35f ? 1 : 2;
        const Vec3 from{side * 0.2f, at.y + kUp[i] * size * wider, at.z + 0.003f * static_cast<f32>(i)};
        if (!skin.hit(from, {-side, 0.0f, 0.0f}, spot)) return false;
        const Vec3 way = normalize(Vec3{side * stands, 0.5f - 0.4f * static_cast<f32>(i), 0.9f});
        ear.at = spot.at + way * (kLong[i] * size * longer * 0.5f), ear.along = way, ear.out = normalize(Vec3{0.0f, -1.0f, 0.0f} - way * -way.y), ear.face = normalize(cross(way, ear.out)), ear.thick = 0.0060f * size;
    } else {
        const Vec3 back = normalize(Vec3{0.0f, 0.25f, 1.0f} - spot.out * dot(Vec3{0.0f, 0.25f, 1.0f}, spot.out)), up = normalize(cross(back, spot.out)) * (cross(back, spot.out).y < 0.0f ? -1.0f : 1.0f);
        const f32 a = lerp(-0.5f, 0.5f, t) * kPi;
        ear.out = normalize(back * (cos(a) * 0.0062f * wider) + up * (sin(a) * 0.0085f * longer));
        ear.at = spot.at + (back * (cos(a) * 0.0062f * wider) + up * (sin(a) * 0.0085f * longer)) * (1.15f * size) + spot.out * (0.0016f * size), ear.face = spot.out, ear.along = normalize(up * cos(a) - back * sin(a)), ear.thick = 0.0036f * size;
    }
    ear.at = moved(making, ear.at);
    return true;
}

void addCrest(const Making& making, const Shaper&, Array<Grown>& grown) {
    if (!making.traits.isSpecies("cinderscale")) return;
    Growth g(making);
    const u32 hat = hatBits(making);
    StringView crest = making.traits.choice("species.crest");
    if (crest == "usual") { // each head has its own
        u32 version = 1;
        headName(making.traits, version);
        static constexpr const char* kOwn[2][3] = {{"fins", "long", "swept"}, {"swept", "fins", "long"}};
        crest = kOwn[making.traits.female() ? 0 : 1][min(version, 3u) - 1];
    }
    const bool open = !(hat & HidesHair), side = !(hat & HidesEars); // spikes do not go through a helmet or a hood
    if (side) ears(g);
    if ((crest == "cheeks" || crest == "both") && side) cheeks(g);
    if ((crest == "crown" || crest == "both") && open && !(hat & FlatHair)) crown(g);
    if (crest == "swept" && side) swept(g);
    if (crest == "fins" && side) fins(g);
    if (crest == "long" && open && !(hat & FlatHair)) longCrest(g);
    if (crest == "sail" && open && !(hat & FlatHair)) crownSail(g);
    if (crest == "frill" && side && open) frill(g);
    Grown one;
    const struct {
        Clay& clay;
        const char* paint;
    } parts[] = {{g.horn, "Horn@horn"}, {g.hide, "Scales@skin"}, {g.web, "Scales@light"}};
    for (const auto& part : parts) {
        if (part.clay.mesh.positions.empty()) continue;
        part.clay.light(0);
        part.clay.part(one.materials.size());
        one.materials.push(skinMaterial(making, "", "Crest", part.paint));
        one.mesh.append(part.clay.mesh);
    }
    if (one.mesh.positions.empty()) return;
    one.part = Part{"", 1, "Crest", false, true};
    grown.push(move(one));
}

} // namespace nt::packs::models::face
