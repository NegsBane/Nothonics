#include "HairLook.h"

// What hair leaves to others: rooms, stubble and fine hair on the skin.
namespace nt::packs::models::hair {

void roomsOf(const custom::Traits& traits, Array<Room>& rooms) {
    const custom::Option* const horns = traits.feature("species.horns").option(Name(traits.choice("species.horns")));
    for (const JsonValue& one : horns && horns->data ? (*horns->data)["room"].items() : Span<const JsonValue>{}) {
        if (one.size() != 4) continue;
        const Vec3 at{static_cast<f32>(one[0u].asNumber()), static_cast<f32>(one[1u].asNumber()), static_cast<f32>(one[2u].asNumber())};
        const f32 radius = static_cast<f32>(one[3u].asNumber());
        rooms.push(Room{at, radius});
        if (abs(at.x) > 0.01f) rooms.push(Room{{-at.x, at.y, at.z}, radius});
    }
}

// --- What is painted ------------------------------------------------------------------------------------------------------------

namespace {
Vec3 colorOf(const custom::Traits& traits, bool beard) {
    Colors colors;
    if (beard) colors.beard(traits);
    else colors.hair(traits);
    return colors.at({0.05f, 0.5f, 0.0f, 0.3f, true});
}
f32 bump(f32 x) { return exp(-x * x); }
bool shorn(const custom::Traits& traits, const char* feature) {
    const custom::Option* const option = traits.feature(feature).option(Name(traits.choice(feature)));
    if (!option || !option->data) return false;
    const JsonValue& hair = (*option->data)["hair"];
    bool found = hair["shorn"].asNumber() > 0.0;
    for (const JsonValue& piece : hair["pieces"].items()) found |= piece["shorn"].asBool();
    return found;
}
} // namespace

f32 stubbleAt(const custom::Traits& traits, Vec3 at, Vec3& color) {
    const Vec3 from = at - Skull::kMiddle;
    const f32 around = abs(aroundOf(from)) * kRadiansToDegrees;
    f32 head = 0.0f, face = 0.0f;
    if (shorn(traits, "hair.style")) {
        const Skull skull(traits.female());
        Hairline line;
        line.make(skull, &traits);
        const f32 up = asin(clamp(from.y / max(length(from), 1e-4f), -1.0f, 1.0f)) - line.at(aroundOf(from));
        const custom::Option* const option = traits.feature("hair.style").option(Name(traits.choice("hair.style")));
        const f32 high = static_cast<f32>((*option->data)["hair"]["shorn"].asNumber());
        head = smoothstep(-0.02f, 0.06f, up) * (high >= 1.0f ? 1.0f : smoothstep(0.9f, 0.7f, up)) * 0.55f;
    }
    // A shadow is left where a beard would grow, on men who shave: more with thick dark hair
    const bool grows = !traits.female() && !traits.isSpecies("cinderscale") && !traits.isSpecies("elf") && !traits.isSpecies("halfling");
    const f32 much = shorn(traits, "hair.beard") ? 0.95f : grows && traits.is("hair.beard", "none") ? 0.10f : 0.0f;
    if (much > 0.0f && at.z < 0.02f) {
        const f32 upper = around < 12.0f ? 1.613f : lerp(1.630f, 1.676f, smoothstep(12.0f, 78.0f, around));
        const f32 jaws = smoothstep(upper + 0.004f, upper - 0.004f, at.y) * smoothstep(1.555f, 1.572f, at.y) * smoothstep(82.0f, 74.0f, around);
        const f32 lip = smoothstep(1.6335f, 1.6365f, at.y) * smoothstep(1.652f, 1.648f, at.y) * smoothstep(0.032f, 0.024f, abs(at.x));
        face = much * max(jaws, lip);
    }
    color = colorOf(traits, face > head);
    return max(head, face);
}

u32 chestShape(const custom::Traits& traits) {
    const StringView shape = traits.choice("hair.bodyHairStyle");
    return shape == "trail" ? 1u : shape == "patch" ? 2u : shape == "full" ? 3u : 0u;
}
f32 chestAt(u32 shape, Vec3 at) {
    const f32 x = abs(at.x), y = at.y;
    if (x > 0.20f || y < 0.90f || y > 1.50f || at.z > 0.02f) return 0.0f;
    const f32 upper = bump(x / 0.085f) * bump((y - 1.345f) / 0.055f), line = bump(x / 0.014f) * smoothstep(1.32f, 1.26f, y), belly = bump(x / 0.07f) * smoothstep(1.16f, 1.04f, y);
    switch (shape) {
        case 1: return max(line, 0.5f * belly);
        case 2: return 1.2f * bump(x / 0.035f) * bump((y - 1.34f) / 0.04f);
        case 3: return max(max(upper * 1.3f, bump(x / 0.13f) * smoothstep(1.43f, 1.38f, y) * 0.85f), belly);
        default: return max(max(upper, line * 0.8f), belly * 0.5f);
    }
}

// The places are those of the body in its rest pose: arms 52 degrees from it
Fine fineAt(const custom::Traits& traits, Vec3 at, Vec3 normal) {
    Fine fine;
    const f32 x = abs(at.x), y = at.y;
    const auto add = [&](f32 density, f32 length, f32 curl, Vec3 along) {
        if (density <= fine.density) return;
        fine = Fine{min(density, 1.0f), length, curl, normalize(along - normal * dot(along, normal) + Vec3{1e-5f})};
    };
    const f32 chest = traits.number("hair.chestHair"), arms = traits.number("hair.armHair"), legs = traits.number("hair.legHair"), back = traits.number("hair.backHair"), feet = traits.number("hair.feetHair");
    const bool trunk = x < 0.20f && y > 0.90f && y < 1.50f;
    if (trunk && normal.z < 0.15f && chest > 0.0f) {
        const f32 there = chestAt(chestShape(traits), at);
        // Toward the middle, and down on the belly
        add(chest * there, 0.016f + 0.010f * chest, 0.6f, Vec3{at.x > 0.0f ? -0.7f : 0.7f, y > 1.28f ? -0.5f : -1.0f, 0.0f});
    }
    if (trunk && normal.z >= 0.0f && back > 0.0f) add(back * max(bump((y - 1.40f) / 0.07f) * (0.5f + 0.5f * smoothstep(0.02f, 0.10f, x)), 0.55f * bump(x / 0.07f) * smoothstep(1.12f, 1.0f, y)), 0.014f + 0.008f * back, 0.4f, Vec3{at.x > 0.0f ? -0.4f : 0.4f, -1.0f, 0.0f});
    // From the elbow to the back of the hand
    if (x > 0.24f && arms > 0.0f) {
        const Vec3 down = normalize(Vec3{at.x > 0.0f ? 0.783f : -0.783f, -0.622f, 0.0f});
        const f32 along = (x - 0.185f) / 0.783f, outer = saturate(0.5f + 0.7f * normal.y + 0.35f * normal.z);
        add(arms * outer * smoothstep(0.16f, 0.32f, along) * smoothstep(0.60f, 0.54f, along), 0.010f + 0.007f * arms, 0.25f, down + Vec3{0.0f, -0.35f, 0.35f});
    }
    if (y < 0.86f && y > 0.10f && legs > 0.0f) add(legs * (0.35f + 0.65f * smoothstep(0.62f, 0.40f, y)) * smoothstep(0.10f, 0.15f, y), 0.011f + 0.007f * legs, 0.35f, {0.0f, -1.0f, 0.12f});
    // On the instep and the toes: long and curly
    if (y < 0.12f && feet > 0.0f && traits.isSpecies("halfling")) add(feet * smoothstep(0.1f, 0.6f, normal.y) * smoothstep(-0.18f, -0.06f, at.z + 0.02f) * 1.2f, 0.018f + 0.012f * feet, 0.9f, {at.x > 0.0f ? 0.3f : -0.3f, -0.2f, -1.0f});
    return fine;
}
Vec3 beardColor(const custom::Traits& traits) { return colorOf(traits, true); }
Vec3 bodyColor(const custom::Traits& traits) { return colorOf(traits, false) * 0.85f; }

} // namespace nt::packs::models::hair
