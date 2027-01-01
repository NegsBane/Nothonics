#include "FaceBuild.h"

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Engine.h>

// Brows and lashes, and where things sit on the skin of a head
namespace nt::packs::models::face {

namespace {
// --- Brows --------------------------------------------------------------------------------------------------------------------
// Cards of hair on the skin as it was modeled: what moves the skin moves them. The picture (People_Hair) has one brow, whose
// thick end is at the top; styles bend and stretch it, or lay two of them over each other
void addBrows(const Making& making, const Shaper& shaper, Array<Grown>& grown) {
    const custom::Traits& traits = making.traits;
    const StringView style = traits.choice("face.browStyle");
    if (style == "none" || shaper.plain().snout > 0.0f) return;
    Face plain = faceOf(traits);
    Skin skin(making);
    const f32 heavy = traits.share("face.browThick");
    f32 thick = heavy > 0.0f ? 1.0f + 0.95f * heavy : 1.0f + 0.55f * heavy, longer = 0.34f * traits.share("face.browLength"), arch = 0.0f, tilt = 0.0f, round = 0.0f, fall = 0.0f, end = 1.0f;
    if (style == "straight") arch = -1.0f, thick *= 1.05f, tilt = 0.10f;
    if (style == "arched") arch = 1.15f, end = 0.85f;
    if (style == "rounded") round = 1.0f;
    if (style == "angled") arch = 0.55f, tilt = 0.75f, fall = 0.9f, end = 0.75f;
    if (style == "bushy") thick *= 1.65f, longer += 0.06f, end = 1.25f;
    if (style == "thin") thick *= 0.52f, arch = 0.35f;
    const bool split = style == "split";
    const u32 layers = style == "bushy" ? 3u : 2u;
    constexpr u32 kAlong = 15, kAcross = 4;
    Clay card(making);
    const f32 a4 = plain.brow[4].x;
    skin.near({-a4 - 0.035f, plain.brow[4].y - 0.045f, plain.noseBridge.z - 0.03f}, {a4 + 0.035f, plain.brow[2].y + 0.03f, 0.02f});
    const auto line = [&](f32 t) { // the middle of the brow, t from 0 at the nose to 1
        const f32 at = clamp(t, 0.0f, 1.0f) * 4.0f;
        const u32 i = min(static_cast<u32>(at), 3u);
        Vec3 p = lerp(plain.brow[i], plain.brow[i + 1], at - static_cast<f32>(i));
        if (t > 1.0f) p = p + (plain.brow[4] - plain.brow[3]) * ((t - 1.0f) * 4.0f);
        // Straight brows are the line between their ends; others leave it upwards
        const f32 even = lerp(plain.brow[0].y, plain.brow[4].y + 0.004f, t), peak = t < 0.66f ? t / 0.66f : (1.0f - t) / 0.34f, soft = sin(saturate(t) * kPi);
        if (arch < 0.0f) p.y = lerp(p.y, even, -arch);
        else p.y += arch * 0.0036f * smoothstep(0.0f, 1.0f, peak);
        p.y += round * 0.0030f * soft + tilt * 0.0052f * (t - 0.45f) - fall * 0.0030f * smoothstep(0.7f, 1.0f, t);
        return p;
    };
    const f32 half = max(plain.browHalf[1], 0.0018f) * (traits.female() ? 1.5f : 1.65f);
    const f32 more = max(thick - 1.0f, 0.0f) * half, higher = 0.55f * more; // a thick one grows upwards: below it is the eye
    thick = min(thick, max(0.0098f / half, 1.0f));
    const auto lay = [&](f32 side, f32 from, f32 to, f32 lift, f32 rise, f32 swell, f32 shade) {
        const u32 first = card.mesh.positions.size();
        for (u32 r = 0; r < kAcross; ++r) {
            const f32 across = 1.0f - 2.0f * static_cast<f32>(r) / static_cast<f32>(kAcross - 1);
            for (u32 i = 0; i < kAlong; ++i) {
                const f32 s = static_cast<f32>(i) / static_cast<f32>(kAlong - 1), t = from + (to - from) * s;
                const Vec3 p = line(t), next = line(t + 0.02f), way = normalize(Vec3{next.x - p.x, next.y - p.y, 0.0f});
                const f32 much = half * thick * swell * lerp(1.0f, end, s) * across;
                const Vec3 seen{(p.x - way.y * much) * side, p.y + way.x * much + rise + higher, -0.17f};
                Spot spot{{seen.x, seen.y, p.z}, {0.0f, 0.0f, -1.0f}, {}};
                // From ahead, and a little from the side: there the skin turns away
                const Vec3 from3{seen.x + side * 0.03f * s, seen.y, seen.z};
                skin.hit(from3, Vec3{seen.x, seen.y, p.z} - from3, spot);
                card.point(spot.at + spot.out * (lift * (1.0f - 0.55f * abs(across))), spot.out, {0.876f + 0.123f * static_cast<f32>(r) / static_cast<f32>(kAcross - 1), 0.005f + 0.49f * s}, shade);
            }
        }
        card.sheet(first, kAlong, kAcross, side < 0.0f);
    };
    for (const f32 side : kSides) {
        const f32 to = 1.0f + longer, begin = -0.35f * max(longer, 0.0f);
        for (u32 i = 0; i < layers; ++i) {
            const f32 up = static_cast<f32>(i);
            if (split) lay(side, begin, lerp(begin, to, 0.60f), 0.0007f + 0.0004f * up, 0.0f, 1.0f - 0.2f * up, 0.75f), lay(side, lerp(begin, to, 0.66f), to, 0.0007f + 0.0004f * up, 0.0f, 0.75f, 0.75f);
            else lay(side, begin + 0.03f * up, to - 0.05f * up, 0.0006f + (style == "bushy" ? 0.0009f : 0.0004f) * up, (up == 1.0f ? 0.0002f : -0.0002f) * up, 1.0f - 0.12f * up, 0.75f - 0.05f * up);
        }
    }
    const Tint tint{Name("hair"), traits.on("face.browOwnColor") ? traits.color("face.browColor") : traits.color("hair.color")};
    Grown one;
    one.mesh = move(card.mesh);
    one.materials.push(making.library.materialFor("People_Hair@hair", making.luck, {&tint, 1}));
    one.part = Part{"", 1, "Brows", false, true};
    grown.push(move(one));
}

// --- Lashes -------------------------------------------------------------------------------------------------------------------
// They stand on the edge of the lid, wherever that is now: their shape is final. Each is a thin leaf that bends upwards; towards the
// outer corner they are longer and closer together. (The dark line that they grow from is painted: OwnFaces.py)
void addLashes(const Making& making, const Shaper& shaper, Array<Grown>& grown) {
    const custom::Traits& traits = making.traits;
    const StringView style = traits.choice("hair.lashes");
    if (style == "none") return;
    const bool female = traits.female();
    f32 length = female ? 0.0060f : 0.0036f, lower = female ? 0.36f : 0.0f, wing = female ? 0.35f : 0.0f, curl = 0.75f, thick = female ? 0.00060f : 0.00042f;
    u32 count = female ? 17u : 12u;
    if (style == "short") length *= 0.62f, lower *= 0.5f, wing = 0.0f;
    if (style == "long") length *= 1.45f, curl = 0.95f, lower = max(lower, 0.3f);
    if (style == "full") length *= 1.15f, count += 8, thick *= 1.25f, lower = max(lower, 0.45f);
    if (style == "winged") length *= 1.10f, wing = 1.0f;
    if (style == "wispy") length *= 1.25f, count -= 6, thick *= 0.75f, lower = 0.28f;
    if (making.look.detail < 0.9f) count = count / 2, thick *= 1.7f;
    Clay card(making);
    constexpr u32 kSteps = 4;
    for (const f32 side : kSides) {
        const auto row = [&](bool upper, u32 number, f32 from, f32 to, f32 much) {
            for (u32 i = 0; i < number; ++i) {
                // (They lean together in pairs, as lashes do)
                const f32 t = (static_cast<f32>(i) + 0.5f) / static_cast<f32>(number), u = lerp(from, to, t), pair = i % 2 ? -1.0f : 1.0f, outer = smoothstep(-0.9f, 0.75f, u);
                Vec3 out, other;
                const Vec3 root = shaper.lidEdge(u, upper, side, out), along = normalize(shaper.lidEdge(u + 0.04f, upper, side, other) - shaper.lidEdge(u - 0.04f, upper, side, other));
                const f32 grow = much * lerp(0.42f, 1.0f, outer) * (1.0f + 0.9f * wing * smoothstep(0.45f, 1.0f, u)) * (u > 0.9f ? 0.9f : 1.0f) * shaper.eyeScale(), wide = thick * lerp(0.7f, 1.25f, outer) * (upper ? 1.0f : 0.7f) * shaper.eyeScale();
                const Vec3 up{0.0f, upper ? 1.0f : -1.0f, 0.0f};
                const f32 lean = 0.75f * (0.35f + 0.65f * wing) * max(u, 0.0f) + 0.16f * min(u, 0.0f) * 2.0f + 0.05f * pair;
                Vec3 p = root + out * 0.0002f - up * 0.0002f;
                const u32 first = card.mesh.positions.size();
                for (u32 s = 0; s < kSteps; ++s) {
                    const f32 h = static_cast<f32>(s) / static_cast<f32>(kSteps - 1), w = wide * (1.0f - h) * (1.0f - 0.25f * h) + 0.00004f;
                    const Vec3 way = normalize(out * (1.0f - 0.65f * h * curl) + up * (0.25f + 1.25f * h * curl) + along * lean);
                    const Vec3 flat = normalize(cross(along, way) * (upper ? 1.0f : -1.0f) * side);
                    card.point(p - along * w, flat, {0.0f, h}, 1.0f), card.point(p + along * w, flat, {1.0f, h}, 1.0f);
                    p = p + way * (grow / static_cast<f32>(kSteps - 1));
                }
                card.sheet(first, 2, kSteps, (side < 0.0f) != !upper);
            }
        };
        row(true, count, -0.72f, 1.0f, length);
        if (lower > 0.0f) row(false, count * 2 / 3, -0.30f, 0.94f, length * lower);
    }
    Grown one;
    one.mesh = move(card.mesh);
    render::MaterialDesc desc;
    const Vec3 color = colorFromHex(traits.color("hair.lashColor")).rgb() * 0.8f;
    desc.baseColor = {color.x, color.y, color.z, 1.0f}, desc.roughness = 0.8f, desc.metallic = 0.0f, desc.doubleSided = true, desc.drawn = render::Drawn::Skin;
    render::MaterialId material{};
    if (!making.engine.headless()) material = making.engine.scene().addMaterial(desc), making.own.materials.push(material);
    one.materials.push(material);
    one.part = Part{"", 1, "Lashes", false, true}, one.faced = true;
    grown.push(move(one));
}

} // namespace

void grow(const Making& making, Array<Grown>& grown) {
    if (!hasFace(making)) return;
    const Shaper shaper(making.traits, making.made);
    addBrows(making, shaper, grown);
    addLashes(making, shaper, grown);
    addEars(making, shaper, grown);
    addMouth(making, shaper, grown);
    addCrest(making, shaper, grown);
}

#include "Chart.inl"

// --- Places on the skin -------------------------------------------------------------------------------------------------------

bool onSkin(const Making& making, Vec3 from, Vec3 towards, Spot& spot) {
    Skin skin(making);
    skin.near(Vec3{-1.0f, 1.0f, -1.0f}, Vec3{1.0f, 2.5f, 1.0f});
    return skin.hit(from, towards - from, spot);
}

bool onSkin(const Making& making, Place place, f32 side, Spot& spot) {
    const Face f = faceOf(making.traits);
    const Vec3 middle{0.0f, f.ear.y + 0.012f, 0.0f};
    Vec3 at;
    switch (place) {
        case Place::Horn: at = {0.040f, f.hairline.y + 0.006f, f.hairline.z * 0.62f}; break;
        case Place::HornSide: at = {0.062f, f.temple.y + 0.022f, f.temple.z * 0.45f}; break;
        case Place::HornFore: at = {0.026f, f.hairline.y - 0.012f, f.hairline.z}; break;
        case Place::Crown: at = {0.0f, f.crown.y, f.crown.z}; break;
        case Place::Forehead: at = {0.0f, lerp(f.brow[2].y, f.hairline.y, 0.55f), f.hairline.z}; break;
        case Place::Temple: at = f.temple; break;
        case Place::BrowEnd: at = f.brow[4] + Vec3{0.0f, 0.002f, 0.0f}; break;
        case Place::NoseBridge: at = f.noseRoot; break;
        case Place::NoseWing: at = f.wing + Vec3{0.0f, 0.001f, 0.0f}; break;
        case Place::NoseTip: at = f.noseTip; break;
        case Place::Septum: at = {0.0f, f.noseBase.y + 0.0035f, lerp(f.noseBase.z, f.noseTip.z, 0.35f)}; break;
        case Place::LipUpper: at = {0.0f, lerp(f.lips[0].y, f.lipTop[0].y, 1.35f), f.lipTop[0].z}; break;
        case Place::LipLower: at = {0.0f, lerp(f.lips[0].y, f.lipLow[0].y, 0.75f), f.lipLow[0].z}; break;
        case Place::LipCorner: at = f.lips[6] - Vec3{0.004f, 0.005f, 0.0f}; break;
        case Place::Chin: at = f.chin; break;
        case Place::JawCorner: at = f.jaw; break;
        case Place::Cheekbone: at = f.cheekbone; break;
        case Place::Cheek: at = f.cheek; break;
        case Place::EarLobe: at = f.ear - Vec3{0.0f, 0.024f, 0.0f}; break;
        case Place::EarRim: at = f.ear + Vec3{0.0f, 0.012f, 0.0f}; break;
        case Place::EarTip: at = f.ear + Vec3{0.0f, 0.026f, 0.0f}; break;
        case Place::Nape: at = f.nape; break;
    }
    at.x = abs(at.x) * (side < 0.0f ? -1.0f : 1.0f);
    const Vec3 out = normalize(at - middle);
    return onSkin(making, at + out * 0.08f, at, spot);
}

} // namespace nt::packs::models::face
