#include "BodyFrame.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::models::shape {

namespace {

// Against the modeled woman and man. They are measured from pictures, so the first two differ a little from those too
struct Kind {
    const char* species;
    bool female;
    f32 torso, neck, head, upperArm, forearm, hand, thigh, shin, foot; // lengths
    f32 shoulders, hips;                                              // between the joints
    Frame::Girth chest, waist, hip;
    f32 neckGirth, shoulder, arm, forearmGirth, wrist, thighGirth, knee, calf, ankle;
    f32 bust, belly;
    f32 crown, lowered; // the last: the shoulders, in meters
};
constexpr Kind kKinds[] = {
    {"human", true, 1, 0.70f, 1, 1, 1, 1, 1, 1, 1, 0.99f, 1.02f, {1, 1, 1}, {1.06f, 1.02f, 1.02f}, {1, 1, 1}, 0.74f, 1, 1, 1, 1, 1, 1.02f, 1.08f, 1.03f, 0, 0, 0, 0.012f},
    {"human", false, 1, 0.84f, 1, 1, 1, 1, 1, 1, 1, 1, 1.02f, {1, 1.02f, 1.02f}, {1.03f, 1.03f, 1.03f}, {1, 1, 1}, 0.97f, 1, 1.02f, 1.03f, 1, 1.02f, 1.02f, 1.1f, 1.05f, 0, 0, 0, 0.01f},
    {"elf", true, 1, 0.73f, 0.95f, 1.02f, 1.04f, 1.02f, 1.04f, 1.05f, 0.96f, 0.95f, 0.97f, {0.95f, 0.95f, 0.95f}, {0.97f, 0.94f, 0.95f}, {0.95f, 0.94f, 0.94f}, 0.66f, 0.92f, 0.9f, 0.9f, 0.92f, 0.92f, 0.93f, 0.97f, 0.94f, 0, 0, 0, 0.018f},
    {"elf", false, 1, 0.88f, 0.96f, 1.02f, 1.04f, 1.02f, 1.04f, 1.05f, 0.97f, 0.98f, 0.98f, {0.97f, 0.95f, 0.97f}, {0.97f, 0.95f, 0.96f}, {0.97f, 0.95f, 0.95f}, 0.86f, 0.93f, 0.9f, 0.92f, 0.92f, 0.93f, 0.94f, 0.98f, 0.95f, 0, 0, 0, 0.018f},
    {"dwarf", true, 1.2f, 0.63f, 1.38f, 0.98f, 1.02f, 1.64f, 0.74f, 0.61f, 1.58f, 1.56f, 1.74f, {1.64f, 1.68f, 1.62f}, {1.68f, 1.62f, 1.6f}, {1.72f, 1.68f, 1.76f}, 1.47f, 1.6f, 1.78f, 1.98f, 1.75f, 1.8f, 1.78f, 2, 2.02f, 0.018f, 0.004f, 0, 0.08f},
    {"dwarf", false, 1.25f, 0.64f, 1.38f, 1.02f, 1.04f, 1.76f, 0.74f, 0.6f, 1.62f, 1.75f, 1.75f, {1.75f, 1.9f, 1.85f}, {1.95f, 2, 1.8f}, {1.68f, 1.8f, 1.7f}, 1.75f, 1.75f, 1.95f, 2.15f, 1.95f, 1.78f, 1.8f, 2, 2.1f, 0, 0.05f, 0, 0.088f},
    {"orc", true, 1.03f, 0.75f, 1.05f, 1.05f, 1.05f, 1.36f, 0.95f, 0.94f, 1.35f, 1.2f, 1.2f, {1.24f, 1.2f, 1.24f}, {1.4f, 1.25f, 1.25f}, {1.18f, 1.16f, 1.18f}, 0.98f, 1.38f, 1.45f, 1.5f, 1.4f, 1.25f, 1.28f, 1.45f, 1.45f, 0.01f, 0, 0, 0.032f},
    {"orc", false, 1.08f, 0.74f, 1.06f, 1.08f, 1.08f, 1.56f, 0.92f, 0.9f, 1.5f, 1.46f, 1.34f, {1.48f, 1.5f, 1.55f}, {1.58f, 1.5f, 1.5f}, {1.36f, 1.38f, 1.36f}, 1.65f, 1.6f, 1.78f, 1.85f, 1.65f, 1.45f, 1.5f, 1.72f, 1.7f, 0, 0.012f, 0, 0.044f},
    {"gnome", true, 1.02f, 0.70f, 1.68f, 0.9f, 0.95f, 1.48f, 0.72f, 0.66f, 1.4f, 1.14f, 1.4f, {1.22f, 1.2f, 1.2f}, {1.45f, 1.35f, 1.3f}, {1.33f, 1.28f, 1.28f}, 1.00f, 1.2f, 1.3f, 1.35f, 1.25f, 1.32f, 1.35f, 1.5f, 1.45f, -0.004f, 0.014f, 0, 0.048f},
    {"gnome", false, 1.06f, 0.74f, 1.66f, 0.94f, 1, 1.64f, 0.7f, 0.64f, 1.6f, 1.24f, 1.45f, {1.34f, 1.5f, 1.42f}, {1.55f, 1.62f, 1.45f}, {1.42f, 1.45f, 1.4f}, 1.35f, 1.22f, 1.38f, 1.5f, 1.45f, 1.38f, 1.45f, 1.6f, 1.65f, 0, 0.03f, 0, 0.062f},
    {"cinderscale", true, 1.02f, 1.15f, 1.08f, 1.05f, 1.08f, 1.25f, 1, 1, 1.3f, 1.06f, 1.08f, {1.07f, 1.06f, 1.1f}, {1.13f, 1.08f, 1.1f}, {1.06f, 1.05f, 1.08f}, 1.2f, 1.12f, 1.18f, 1.28f, 1.2f, 1.14f, 1.16f, 1.28f, 1.25f, -0.002f, 0, 0, 0.026f},
    {"cinderscale", false, 1.05f, 1.1f, 1.08f, 1.06f, 1.08f, 1.4f, 0.97f, 0.96f, 1.45f, 1.24f, 1.18f, {1.26f, 1.26f, 1.32f}, {1.32f, 1.26f, 1.26f}, {1.22f, 1.2f, 1.2f}, 1.45f, 1.3f, 1.42f, 1.52f, 1.42f, 1.28f, 1.3f, 1.45f, 1.45f, 0, 0, 0, 0.036f},
    {"fenhorn", true, 1, 0.77f, 0.98f, 1.02f, 1.03f, 1.05f, 1.02f, 1.02f, 1, 0.97f, 1, {0.98f, 0.98f, 0.98f}, {0.98f, 0.97f, 0.97f}, {0.98f, 0.98f, 0.98f}, 0.70f, 0.97f, 0.98f, 1, 1, 0.98f, 1, 1.05f, 1, 0.002f, 0, 0, 0.016f},
    {"fenhorn", false, 1, 0.86f, 0.98f, 1.02f, 1.03f, 1.05f, 1.02f, 1.02f, 1, 1.05f, 1, {1.04f, 1.04f, 1.06f}, {1, 1, 1}, {1, 1, 1}, 1.02f, 1.06f, 1.08f, 1.1f, 1.04f, 1.02f, 1.03f, 1.12f, 1.03f, 0, 0, 0, 0.016f},
};

// What a slider from -1 to 1 makes of 1
f32 above0(f32 x) { return max(x, 0.0f); }
f32 by(f32 share, f32 less, f32 more) { return share < 0.0f ? 1.0f + share * less : 1.0f + share * more; }

} // namespace

Frame frameOf(const custom::Traits& traits) {
    Frame f;
    const bool female = traits.female();
    const Kind* kind = &kKinds[female ? 0 : 1];
    for (const Kind& one : kKinds) {
        if (one.female == female && traits.isSpecies(one.species)) kind = &one;
    } // halflings are built as humans are, only smaller
    characters::Proportions& b = f.built;
    b.torso = kind->torso, b.neck = kind->neck, b.head = kind->head, b.upperArm = kind->upperArm, b.forearm = kind->forearm, b.hand = kind->hand, b.thigh = kind->thigh, b.shin = kind->shin, b.foot = kind->foot;
    b.shoulders = kind->shoulders, b.hips = kind->hips, b.lowered = kind->lowered;
    f.chest = kind->chest, f.waist = kind->waist, f.hips = kind->hip;
    f.neck = kind->neckGirth, f.shoulder = kind->shoulder, f.upperArm = kind->arm, f.forearm = kind->forearmGirth, f.wrist = kind->wrist, f.thigh = kind->thighGirth, f.knee = kind->knee, f.calf = kind->calf, f.ankle = kind->ankle;
    f.traps = (female ? 0.005f : 0.010f) * f.upperArm, f.bust = kind->bust, f.belly = kind->belly, f.crown = kind->crown;
    const f32 broad = f.upperArm, thick = f.thigh, trunk = f.waist.wide; // meters of muscle and fat are more on whoever is broad

    const auto share = [&](const char* id) { return clamp(traits.share(id), -1.0f, 1.0f); };
    const f32 aged = traits.aged(), old = smoothstep(0.5f, 1.0f, aged);

    // --- From the usual woman to the usual man and beyond, as far as one of them can be like the other
    if (const f32 m = clamp(traits.number("general.masculinity"), -1.0f, 1.0f); m != 0.0f) {
        const f32 to = m * (female == (m > 0.0f) ? 1.0f : 0.55f);
        b.shoulders *= 1.0f + 0.14f * to, b.hips *= 1.0f - 0.06f * to, b.hand *= 1.0f + 0.08f * to, b.foot *= 1.0f + 0.07f * to;
        f.chest.wide *= 1.0f + 0.10f * to, f.waist.wide *= 1.0f + 0.14f * to, f.hips.wide *= 1.0f - 0.09f * to, f.hips.back *= 1.0f - 0.08f * to, f.waist.deeper(1.0f + 0.07f * to), f.chest.back *= 1.0f + 0.08f * to;
        f.neck *= 1.0f + 0.19f * to, f.upperArm *= 1.0f + 0.16f * to, f.shoulder *= 1.0f + 0.14f * to, f.forearm *= 1.0f + 0.16f * to, f.wrist *= 1.0f + 0.10f * to, f.thigh *= 1.0f - 0.04f * to, f.calf *= 1.0f + 0.06f * to;
        f.seat -= 0.015f * to * thick;
        f.bust -= (female ? 0.024f : 0.0f) * to, f.pecs += (female ? 0.005f : 0.012f) * to;
        f.traps += 0.007f * above0(to) * broad, f.delts += 0.004f * to * broad;
    }

    // --- Bones
    const f32 build = share("body.build");
    b.shoulders *= by(build, 0.10f, 0.11f), b.hips *= by(build, 0.07f, 0.08f), b.hand *= by(build, 0.07f, 0.09f), b.foot *= by(build, 0.06f, 0.08f), b.head *= by(build, 0.015f, 0.02f);
    f.chest *= by(build, 0.09f, 0.11f), f.waist *= by(build, 0.08f, 0.10f), f.hips *= by(build, 0.07f, 0.08f), f.neck *= by(build, 0.09f, 0.11f), f.wrist *= by(build, 0.11f, 0.14f), f.ankle *= by(build, 0.10f, 0.12f);
    f.shoulder *= by(build, 0.07f, 0.09f), f.upperArm *= by(build, 0.09f, 0.10f), f.forearm *= by(build, 0.10f, 0.12f), f.thigh *= by(build, 0.07f, 0.08f), f.knee *= by(build, 0.09f, 0.10f), f.calf *= by(build, 0.09f, 0.10f);

    // --- Fat: from what somebody weighs for their height, and from how much of that is fat
    const custom::Feature &weighs = traits.feature("body.weight"), &tall = traits.feature("body.height");
    const f32 heavier = weighs.number > 0.0 ? static_cast<f32>(traits.number("body.weight") / weighs.number) : 1.0f, taller = tall.number > 0.0 ? static_cast<f32>(traits.number("body.height") / tall.number) : 1.0f;
    const f32 mass = heavier / max(taller * taller, 0.01f) - 1.0f; // against the usual, as the body mass index has it
    const f32 fat = clamp((mass > 0.0f ? 1.6f * mass : 1.9f * mass) + 0.95f * share("body.fat"), -1.2f, 1.95f);
    const f32 below = share("body.fatPlace"), muscle = clamp(share("body.muscle") + (mass > 0.0f ? 0.25f * mass : 0.5f * mass) - 0.35f * old, -1.2f, 1.2f);
    f.fat = fat, f.muscle = muscle;
    if (fat != 0.0f) {
        // Where it goes: at 1 much more to hips and legs than to belly and chest
        const f32 up = 1.0f - 0.65f * below, down = 1.0f + 0.65f * below, much = above0(fat), thin = above0(-fat);
        f.waist.wide *= 1.0f + 0.27f * much * up - 0.12f * thin, f.waist.front *= 1.0f + 0.20f * much * up - 0.16f * thin, f.waist.back *= 1.0f + 0.16f * much - 0.12f * thin;
        f.chest.wide *= 1.0f + 0.13f * much * up - 0.06f * thin, f.chest.front *= 1.0f + 0.15f * much * up - 0.08f * thin, f.chest.back *= 1.0f + 0.16f * much - 0.10f * thin;
        f.hips.wide *= 1.0f + 0.17f * much * down - 0.07f * thin, f.hips.front *= 1.0f + 0.17f * much - 0.10f * thin, f.hips.back *= 1.0f + 0.13f * much * down - 0.12f * thin;
        f.thigh *= 1.0f + 0.22f * much * down - 0.17f * thin, f.knee *= 1.0f + 0.16f * much * down - 0.06f * thin, f.calf *= 1.0f + 0.14f * much * down - 0.14f * thin, f.ankle *= 1.0f + 0.10f * much * down - 0.03f * thin;
        f.shoulder *= 1.0f + 0.13f * much - 0.10f * thin, f.upperArm *= 1.0f + 0.24f * much * lerp(1.0f, up, 0.4f) - 0.18f * thin, f.forearm *= 1.0f + 0.13f * much - 0.13f * thin, f.wrist *= 1.0f + 0.07f * much - 0.03f * thin;
        f.neck *= 1.0f + 0.13f * much - 0.09f * thin;
        b.hips *= 1.0f + 0.08f * much * down, b.hand *= 1.0f + 0.04f * much;
        f.belly += 0.052f * much * up * trunk - 0.012f * thin, f.flanks += 0.017f * much * trunk, f.seat += (0.020f * much * down - 0.012f * thin) * thick;
        f.bust += (female ? 0.013f : 0.009f) * much * lerp(1.0f, up, 0.5f) - (female ? 0.008f : 0.0f) * thin;
    }
    if (below != 0.0f) { // also of what little a slender body has
        const f32 moved = below * (0.4f + 0.3f * above0(fat));
        f.waist.wide *= 1.0f - 0.13f * moved, f.waist.front *= 1.0f - 0.09f * moved, f.chest.wide *= 1.0f - 0.05f * moved, f.upperArm *= 1.0f - 0.09f * moved, f.belly -= 0.018f * moved * trunk, f.bust -= 0.010f * moved;
        f.hips.wide *= 1.0f + 0.12f * moved, f.hips.back *= 1.0f + 0.10f * moved, b.hips *= 1.0f + 0.07f * moved, f.thigh *= 1.0f + 0.17f * moved, f.knee *= 1.0f + 0.07f * moved, f.calf *= 1.0f + 0.08f * moved, f.seat += 0.018f * moved * thick;
    }
    // --- Muscles
    if (muscle != 0.0f) {
        const f32 much = above0(muscle), weak = above0(-muscle), k = female ? 0.75f : 1.0f;
        f.shoulder *= 1.0f + 0.12f * k * much - 0.09f * weak, f.upperArm *= 1.0f + 0.17f * k * much - 0.13f * weak, f.forearm *= 1.0f + 0.15f * k * much - 0.11f * weak, f.wrist *= 1.0f + 0.03f * much;
        f.thigh *= 1.0f + 0.10f * k * much - 0.09f * weak, f.calf *= 1.0f + 0.12f * k * much - 0.10f * weak, f.neck *= 1.0f + 0.16f * k * much - 0.08f * weak;
        f.chest.wide *= 1.0f + 0.06f * k * much - 0.04f * weak, f.chest.back *= 1.0f + 0.12f * k * much - 0.06f * weak, f.chest.front *= 1.0f + 0.05f * k * much - 0.05f * weak, f.waist.wide *= 1.0f + 0.03f * much;
        b.shoulders *= 1.0f + 0.05f * k * much - 0.03f * weak;
        f.delts += (0.014f * much - 0.004f * weak) * k * broad, f.biceps += (0.017f * much - 0.004f * weak) * k * broad, f.triceps += (0.016f * much - 0.004f * weak) * k * broad, f.brachs += (0.009f * much - 0.002f * weak) * k * broad;
        f.quads += (0.018f * much - 0.004f * weak) * k * thick, f.hams += (0.012f * much - 0.004f * weak) * k * thick, f.calves += (0.009f * much - 0.004f * weak) * k * thick, f.seat += (0.010f * much - 0.006f * weak) * thick;
        f.pecs += (female ? 0.005f : 0.022f) * much - (female ? 0.002f : 0.008f) * weak, f.traps += (0.026f * much - 0.003f * weak) * k * broad, f.lats += (0.027f * much - 0.006f * weak) * k * broad;
    }
    // --- Age: thinner arms and legs, a rounder belly, less behind
    if (old > 0.0f) {
        f.upperArm *= 1.0f - 0.09f * old, f.thigh *= 1.0f - 0.08f * old, f.calf *= 1.0f - 0.08f * old, f.forearm *= 1.0f - 0.05f * old, f.shoulder *= 1.0f - 0.06f * old, f.neck *= 1.0f - 0.06f * old;
        f.belly += 0.012f * old * trunk, f.seat -= 0.012f * old * thick, f.chest.wide *= 1.0f - 0.03f * old, f.waist.wide *= 1.0f + 0.05f * old, f.bust -= female ? 0.006f * old : 0.0f;
        b.shoulders *= 1.0f - 0.03f * old, b.torso *= 1.0f - 0.02f * old, b.lowered += 0.012f * old;
        f.carriage.spine += 0.10f * old, f.carriage.chest += 0.16f * old, f.carriage.neck -= 0.02f * old, f.carriage.head -= 0.16f * old, f.carriage.shoulders += 0.12f * old, f.carriage.knees += 0.012f * old;
    }

    // --- One measure each
    b.head *= by(share("body.head"), 0.15f, 0.21f);
    if (const f32 t = share("body.torsoLeg"); t != 0.0f) b.torso *= 1.0f - 0.09f * t, b.thigh *= 1.0f + 0.075f * t, b.shin *= 1.0f + 0.075f * t;
    if (const f32 t = share("body.shoulderHip"); t != 0.0f) {
        b.shoulders *= 1.0f + 0.10f * t, f.chest.wide *= 1.0f + 0.07f * t, f.hips.wide *= 1.0f - 0.09f * t, b.hips *= 1.0f - 0.06f * t, f.thigh *= 1.0f - 0.04f * t, f.seat -= 0.004f * t;
    }
    if (const f32 t = share("body.waistHip"); t != 0.0f) f.waist.wide *= by(t, 0.19f, 0.28f), f.hips.wide *= 1.0f - 0.04f * t, f.waist.deeper(1.0f + 0.05f * t);
    if (const f32 t = share("body.limbs"); t != 0.0f) b.upperArm *= 1.0f + 0.13f * t, b.forearm *= 1.0f + 0.13f * t, b.thigh *= 1.0f + 0.10f * t, b.shin *= 1.0f + 0.10f * t;
    b.shoulders *= by(share("body.shoulderWidth"), 0.17f, 0.24f);
    b.lowered += share("body.shoulderSlope") * 0.042f;
    if (const f32 t = share("body.chestSize"); t != 0.0f) {
        if (female) f.bust += t < 0.0f ? 0.024f * t : 0.056f * t;
        else f.pecs += t < 0.0f ? 0.012f * t : 0.034f * t, f.chest.front *= by(t, 0.03f, 0.05f);
    }
    f.chest.wide *= by(share("body.chestWidth"), 0.15f, 0.2f);
    f.chest.deeper(by(share("body.chestDepth"), 0.19f, 0.28f));
    if (const f32 t = share("body.ribcage"); t != 0.0f) f.chest *= by(t, 0.12f, 0.17f), f.waist.wide *= by(t, 0.03f, 0.07f);
    f.lats += share("body.backWidth") * 0.032f * broad;
    if (const f32 t = share("body.backDepth"); t != 0.0f) f.chest.back *= by(t, 0.18f, 0.28f), f.waist.back *= by(t, 0.08f, 0.14f), f.traps += 0.010f * t;
    f.waist.wide *= by(share("body.waistWidth"), 0.2f, 0.3f);
    f.waist.deeper(by(share("body.waistDepth"), 0.2f, 0.3f));
    f.belly += share("body.belly") * (share("body.belly") < 0.0f ? 0.020f : 0.085f) * lerp(1.0f, trunk, 0.6f);
    b.torso *= by(share("body.torsoLength"), 0.12f, 0.13f);
    b.neck *= by(share("body.neckLength"), 0.45f, 0.65f);
    f.neck *= by(share("body.neckWidth"), 0.24f, 0.4f);
    b.upperArm *= by(share("body.upperArmLength"), 0.17f, 0.2f);
    f.upperArm *= by(share("body.upperArmWidth"), 0.26f, 0.42f), f.shoulder *= by(share("body.upperArmWidth"), 0.10f, 0.13f);
    f.biceps += share("body.biceps") * (share("body.biceps") < 0.0f ? 0.009f : 0.022f) * broad, f.triceps += above0(share("body.biceps")) * 0.006f * broad;
    b.forearm *= by(share("body.forearmLength"), 0.17f, 0.2f);
    f.forearm *= by(share("body.forearmWidth"), 0.27f, 0.42f);
    f.wrist *= by(share("body.wrist"), 0.27f, 0.45f);
    b.hand *= by(share("body.hands"), 0.21f, 0.32f);
    f.finger *= by(share("body.fingers"), 0.28f, 0.42f);
    f.hips.wide *= by(share("body.hipWidth"), 0.15f, 0.22f), b.hips *= by(share("body.hipWidth"), 0.10f, 0.13f);
    f.hips.deeper(by(share("body.hipDepth"), 0.19f, 0.3f));
    f.seat += share("body.buttocks") * (share("body.buttocks") < 0.0f ? 0.025f : 0.042f) * thick;
    b.thigh *= by(share("body.thighLength"), 0.14f, 0.15f);
    f.thigh *= by(share("body.thighWidth"), 0.23f, 0.36f), b.hips *= 1.0f + 0.05f * above0(share("body.thighWidth"));
    b.shin *= by(share("body.shinLength"), 0.14f, 0.15f);
    f.calves += share("body.calves") * (share("body.calves") < 0.0f ? 0.012f : 0.020f) * thick, f.calf *= by(share("body.calves"), 0.08f, 0.08f);
    if (const f32 t = share("body.legLength"); t != 0.0f) b.thigh *= by(t, 0.13f, 0.14f), b.shin *= by(t, 0.13f, 0.14f);
    f.ankle *= by(share("body.ankles"), 0.24f, 0.48f);
    b.foot *= by(share("body.feet"), 0.2f, 0.32f);
    f.side = share("body.asymmetry");
    b.animal = traits.is("species.legs", "animal") ? 1.0f : 0.0f;

    // Many at their ends at once: nobody becomes a thread or a ball
    const auto within = [](f32& value, f32 usual, f32 least, f32 most) { value = clamp(value, usual * least, usual * most); };
    for (u32 i = 0; i < 3; ++i) {
        const auto each = [&](Frame::Girth& now, const Frame::Girth& usual, f32 least, f32 most) { within(i == 0 ? now.wide : i == 1 ? now.front : now.back, i == 0 ? usual.wide : i == 1 ? usual.front : usual.back, least, most); };
        each(f.chest, kind->chest, 0.72f, 1.6f), each(f.waist, kind->waist, 0.7f, 1.9f), each(f.hips, kind->hip, 0.72f, 1.65f);
    }
    within(b.shoulders, kind->shoulders, 0.74f, 1.45f), within(b.hips, kind->hips, 0.78f, 1.4f);
    within(f.neck, kind->neckGirth, 0.7f, 1.6f), within(f.shoulder, kind->shoulder, 0.72f, 1.6f), within(f.upperArm, kind->arm, 0.62f, 1.85f), within(f.forearm, kind->forearmGirth, 0.65f, 1.7f), within(f.wrist, kind->wrist, 0.7f, 1.55f);
    within(f.thigh, kind->thighGirth, 0.65f, 1.7f), within(f.knee, kind->knee, 0.75f, 1.55f), within(f.calf, kind->calf, 0.65f, 1.65f), within(f.ankle, kind->ankle, 0.7f, 1.6f);
    // And what belongs together does not part too far: one comes half of the way after the other
    const auto together = [](f32& a, f32 usualA, f32& b, f32 usualB, f32 most) {
        const f32 apart = (a / usualA) / (b / usualB), over = apart > most ? apart / most : apart < 1.0f / most ? apart * most : 1.0f;
        a /= sqrt(over), b *= sqrt(over);
    };
    together(f.waist.wide, kind->waist.wide, f.hips.wide, kind->hip.wide, 1.30f), together(f.waist.wide, kind->waist.wide, f.chest.wide, kind->chest.wide, 1.34f), together(f.hips.wide, kind->hip.wide, f.chest.wide, kind->chest.wide, 1.42f);
    together(f.waist.front, kind->waist.front, f.chest.front, kind->chest.front, 1.45f), together(f.waist.back, kind->waist.back, f.hips.back, kind->hip.back, 1.38f);
    together(b.shoulders, kind->shoulders, f.chest.wide, kind->chest.wide, 1.28f);
    together(f.upperArm, kind->arm, f.forearm, kind->forearmGirth, 1.38f), together(f.forearm, kind->forearmGirth, f.wrist, kind->wrist, 1.35f), together(f.shoulder, kind->shoulder, f.upperArm, kind->arm, 1.3f);
    together(f.thigh, kind->thighGirth, f.calf, kind->calf, 1.36f), together(f.calf, kind->calf, f.ankle, kind->ankle, 1.35f), together(f.hips.wide, kind->hip.wide, f.thigh, kind->thighGirth, 1.32f);
    f.knee = clamp(f.knee, 0.92f * min(f.thigh / kind->thighGirth, f.calf / kind->calf) * kind->knee, 1.1f * max(f.thigh / kind->thighGirth, f.calf / kind->calf) * kind->knee);
    f.bust = clamp(f.bust, -0.030f, 0.075f), f.pecs = clamp(f.pecs, -0.016f, 0.045f), f.belly = clamp(f.belly, -0.025f, 0.16f), f.seat = clamp(f.seat, -0.035f, 0.07f);

    // --- How clearly muscles are seen: less under fat, more on muscles
    const f32 all = clamp(traits.number("body.definition") - 0.35f * above0(fat) + 0.15f * above0(-fat) + 0.12f * muscle, 0.0f, 1.0f);
    static constexpr const char* const kRegions[] = {"body.definitionArms", "body.definitionChest", "body.definitionBelly", "body.definitionBack", "body.definitionLegs"};
    for (u32 i = 0; i < static_cast<u32>(Region::Count); ++i) {
        const f32 own = traits.number(kRegions[i]) * 2.0f;
        f.definition[i] = own < 1.0f ? all * own : clamp(all + (own - 1.0f) * 0.7f, 0.0f, 1.0f);
    }

    // --- How they carry it
    if (const StringView posture = traits.choice("body.posture"); !posture.empty() && posture != "usual") {
        const f32 k = traits.number("body.postureStrength") / 0.6f;
        characters::Carriage& c = f.carriage;
        if (posture == "upright") c.spine -= 0.05f * k, c.chest -= 0.07f * k, c.neck += 0.02f * k, c.head += 0.05f * k, c.shoulders -= 0.10f * k;
        else if (posture == "proud") c.hips += 0.03f * k, c.spine -= 0.08f * k, c.chest -= 0.14f * k, c.neck += 0.05f * k, c.head += 0.02f * k, c.shoulders -= 0.20f * k, c.armsOut += 0.07f * k;
        else if (posture == "relaxed") c.hips -= 0.05f * k, c.spine += 0.05f * k, c.chest += 0.04f * k, c.neck += 0.04f * k, c.head -= 0.06f * k, c.shoulders += 0.04f * k, c.knees += 0.008f * k;
        else if (posture == "slouched") c.hips -= 0.08f * k, c.spine += 0.12f * k, c.chest += 0.13f * k, c.neck += 0.10f * k, c.head -= 0.18f * k, c.shoulders += 0.16f * k, c.knees += 0.012f * k;
        else if (posture == "hunched") c.hips += 0.05f * k, c.spine += 0.16f * k, c.chest += 0.24f * k, c.neck += 0.14f * k, c.head -= 0.38f * k, c.shoulders += 0.26f * k, c.knees += 0.025f * k;
        else if (posture == "swayback") c.hips += 0.16f * k, c.spine -= 0.24f * k, c.chest += 0.05f * k, c.neck += 0.05f * k, c.head -= 0.02f * k, c.shoulders += 0.04f * k;
    }
    // Arms hang beside the body, however broad it is: from the shoulder to where the hand passes the widest place
    const f32 reach = 0.285f * b.upperArm + 0.255f * b.forearm * 0.7f;
    const f32 widest = max(0.150f * f.waist.wide + f.flanks * 0.7f, 0.168f * f.hips.wide) + 0.030f * f.wrist + 0.012f, starts = 0.185f * b.shoulders;
    const f32 ribs = 0.158f * f.chest.wide + f.lats * 0.8f + 0.042f * f.upperArm;
    f.carriage.armsOut += clamp(max(asin(clamp((widest - starts) / reach, -0.3f, 0.7f)), asin(clamp((ribs - starts) / (0.2f * b.upperArm), -0.3f, 0.6f))) - 0.02f, 0.0f, 0.75f);
    // For cloth, ragdolls and hands
    b.chest = 0.5f * (f.chest.wide + f.chest.back), b.waist = 0.5f * (f.waist.wide + f.waist.front), b.arm = f.upperArm, b.leg = f.thigh, b.belly = f.belly;
    return f;
}

} // namespace nt::packs::models::shape
