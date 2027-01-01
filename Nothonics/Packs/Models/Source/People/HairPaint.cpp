#include "HairLook.h"
#include "Skin.h"

// Hair that is too short to be made of locks is painted into the skin, by those who make skin (Skin.h)
namespace nt::packs::models::hair {

namespace {
u32 srgb(Vec3 linear) {
    const auto of = [](f32 c) { return static_cast<u32>((c <= 0.0031308f ? c * 12.92f : 1.055f * pow(c, 1.0f / 2.4f) - 0.055f) * 255.0f + 0.5f); };
    return of(saturate(linear.x)) << 16 | of(saturate(linear.y)) << 8 | of(saturate(linear.z));
}
// They are asked later and from elsewhere: all they know is the number of the shape
f32 onChest(Vec3 at, const void* shape) { return chestAt(static_cast<u32>(reinterpret_cast<usize>(shape)), at); }
f32 onFeet(Vec3 at, const void*) { return at.y < 0.19f ? smoothstep(0.022f, 0.040f, at.y) * smoothstep(-0.175f, -0.125f, at.z) * (1.0f - smoothstep(0.11f, 0.18f, at.y)) : 0.0f; }
} // namespace

void paint(const Making& making) {
    using skin::Strokes;
    const custom::Traits& traits = making.traits;
    const auto n = [&](const char* id) { return traits.number(id); };
    const u32 body = srgb(bodyColor(traits));
    const auto strokes = [&](Strokes::Area area, f32 density, f32 length, u32 color, f32 curl, f32 (*where)(Vec3, const void*) = nullptr, u32 shape = 0, f32 below = 0.0f) {
        if (density <= 0.01f) return;
        Strokes one;
        if (area == Strokes::Area::Scalp) { // where hair would begin
            const Skull skull(traits.female());
            Hairline line;
            line.make(skull, &traits);
            one.lined = true;
            for (u32 i = 0; i < 73; ++i) one.line[i] = line.up[i] - below;
            const custom::Option* const style = traits.feature("hair.style").option(Name(traits.choice("hair.style")));
            if (const f32 high = style && style->data ? static_cast<f32>((*style->data)["hair"]["shorn"].asNumber()) : 1.0f; high > 0.0f && high < 1.0f) one.top = high * 1.5f + 0.35f;
        }
        one.area = area, one.density = min(density, 1.0f), one.length = length, one.color = color, one.curl = curl;
        one.where = where, one.with = reinterpret_cast<const void*>(static_cast<usize>(shape)), one.id = where ? 1u + shape : 0u;
        skin::paintStrokes(making, one);
    };
    const u32 shape = chestShape(traits);
    strokes(Strokes::Area::Chest, n("hair.chestHair"), 0.014f + 0.010f * n("hair.chestHair"), body, 0.6f, &onChest, shape);
    strokes(Strokes::Area::Back, n("hair.backHair"), 0.014f, body, 0.4f);
    strokes(Strokes::Area::Arms, n("hair.armHair"), 0.010f + 0.007f * n("hair.armHair"), body, 0.25f);
    strokes(Strokes::Area::Legs, n("hair.legHair"), 0.011f + 0.007f * n("hair.legHair"), body, 0.35f);
    if (traits.isSpecies("halfling")) strokes(Strokes::Area::Legs, n("hair.feetHair") * 1.6f, 0.024f, body, 0.9f, &onFeet, 8), strokes(Strokes::Area::Legs, n("hair.feetHair") * 1.4f, 0.017f, body, 0.9f, &onFeet, 9);
    Vec3 color;
    if (const f32 much = stubbleAt(traits, {0.0f, 1.592f, -0.10f}, color); much > 0.0f) strokes(Strokes::Area::Beard, much, 0.002f, srgb(color), 0.0f), strokes(Strokes::Area::Mustache, much * 0.8f, 0.002f, srgb(color), 0.0f);
    // Below a beard too, or skin shines between its locks
    if (making.look.detail > 0.74f && !traits.is("hair.beard", "none") && !traits.is("hair.beard", "stubble") && !traits.is("hair.beard", "chinStrap") && !traits.is("hair.beard", "muttonChops")) strokes(Strokes::Area::Beard, 0.95f, 0.002f, srgb(beardColor(traits)), 0.0f);
    if (const f32 much = stubbleAt(traits, {0.08f, 1.74f, 0.03f}, color); much > 0.0f) strokes(Strokes::Area::Scalp, much, 0.002f, srgb(color), 0.0f);
    // Below long hair the scalp has its color, a little beyond the hairline too: no skin between the locks, and no hard edge
    else if (making.look.detail > 0.74f && !traits.is("hair.style", "none") && !traits.isSpecies("cinderscale")) strokes(Strokes::Area::Scalp, 1.0f, 0.002f, srgb(bodyColor(traits)), 0.0f, nullptr, 0, 0.09f);
}

} // namespace nt::packs::models::hair
