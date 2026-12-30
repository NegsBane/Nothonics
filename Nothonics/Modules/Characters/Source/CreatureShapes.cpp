#include <Nothonics/Characters/Creature.h>
#include <Nothonics/Characters/Sculpt.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Utility.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using Look = CreatureLook;
using Layer = Sculptor::Layer;

// --- Words --------------------------------------------------------------------------------------------------------------------------

namespace {
template <typename E, usize N>
void word(const JsonValue& json, const char* key, const char* const (&words)[N], E& out) {
    const StringView said = json[key].asString();
    for (usize i = 0; i < N; ++i) {
        if (said == words[i]) out = static_cast<E>(i);
    }
}
void color(const JsonValue& json, const char* key, u32& out) {
    const StringView said = json[key].asString();
    if (said.size() != 7 || said[0] != '#') return;
    u32 value = 0;
    for (usize i = 1; i < 7; ++i) {
        const char c = said[i];
        value = value << 4 | (c >= '0' && c <= '9' ? static_cast<u32>(c - '0') : (static_cast<u32>(c) | 32u) - 87u);
    }
    out = max(value & 0xFFFFFFu, 1u);
}
} // namespace

void readCreature(const JsonValue& json, CreatureLook& look) {
    static constexpr const char* kPlans[] = {"beast", "crawler", "floater", "swarm", "serpent", "kraken", "bloom", "bird", "mound", "tree", "scorpion", "crab", "insect", "centipede", "worm", "slug", "jelly", "fish", "spook"};
    static constexpr const char* kHeads[] = {"wolf", "bear", "boar", "rat", "cat", "owl", "lion", "eagle", "lizard", "toad", "bug", "centaur", "horse", "croc", "stag", "elephant", "rhino", "fox", "ape", "tortoise", "hare", "seal", "man"};
    static constexpr const char* kTails[] = {"none", "bushy", "thin", "stub", "tuft", "lizard", "spiked", "feathers", "hand", "serpent", "sting", "flipper"};
    static constexpr const char* kPatterns[] = {"none", "stripes", "spots", "scales", "blaze", "dorsal", "mask", "shag"};
    static constexpr const char* kForms[] = {"usual", "wisp", "bell", "flame", "wave", "cloud", "rat", "bat", "bug", "crow", "fish", "snake", "weasel", "firefly", "ant", "beetle", "mantis", "hornet", "shark", "catfish", "angler", "whale", "dolphin", "ray", "makara", "umbrella", "lantern", "head", "monk", "cloth"};
    word(json, "plan", kPlans, look.plan), word(json, "head", kHeads, look.head), word(json, "tail", kTails, look.tail), word(json, "pattern", kPatterns, look.pattern), word(json, "form", kForms, look.form);
    color(json, "coat", look.coat), color(json, "light", look.light), color(json, "eyes", look.eyes), color(json, "accent", look.accent), color(json, "horns", look.horns), color(json, "mane", look.mane);
    color(json, "wings", look.wings), color(json, "spines", look.spines), color(json, "shell", look.shell), color(json, "antlers", look.antlers), color(json, "tusks", look.tusks), color(json, "hood", look.hood);
    color(json, "saddle", look.saddle), color(json, "growth", look.growth), color(json, "horn", look.horn);
    if (json["model"].isString()) look.model = Name(json["model"].asString());
    look.heads = clamp(static_cast<u32>(json["heads"].asNumber(static_cast<f64>(look.heads))), 1u, 9u), look.tails = clamp(static_cast<u32>(json["tails"].asNumber(static_cast<f64>(look.tails))), 1u, 9u);
    look.glowingEyes = json["glowingEyes"].asBool(look.glowingEyes), look.glows = json["glows"].asBool(look.glows), look.squat = json["squat"].asBool(look.squat), look.longNeck = json["longNeck"].asBool(look.longNeck);
    look.sabres = json["sabres"].asBool(look.sabres), look.flies = json["flies"].asBool(look.flies), look.detail = static_cast<f32>(json["detail"].asNumber(static_cast<f64>(look.detail)));
}

// --- Shapes -------------------------------------------------------------------------------------------------------------------------

namespace {

f32 mirrored(u32 side) { return side ? 1.0f : -1.0f; }

// How animals are built, in meters
struct Breed {
    f32 leg, body, chest, length, neck, rise, skull, muzzle, wide, tip, limb;
    enum Ears : u8 { None, Pointed, Round, Long, Flop } ears;
    bool hoofs, beak;
};
Breed breedOf(Look::Head head) {
    static constexpr Breed kBreeds[] = {
        {0.62f, 0.16f, 0.2f, 0.85f, 0.26f, 0.6f, 0.112f, 0.16f, 0.068f, 0.042f, 0.042f, Breed::Pointed, false, false}, // wolf
        {0.52f, 0.33f, 0.33f, 0.7f, 0.23f, 0.1f, 0.16f, 0.15f, 0.088f, 0.06f, 0.1f, Breed::Round, false, false}, // bear: after its sheet, see Packs/Models/Blender/BEASTS.md
        {0.48f, 0.23f, 0.27f, 0.85f, 0.18f, 0.0f, 0.145f, 0.22f, 0.095f, 0.062f, 0.05f, Breed::Pointed, true, false},
        {0.27f, 0.15f, 0.14f, 0.62f, 0.13f, 0.15f, 0.095f, 0.13f, 0.055f, 0.022f, 0.028f, Breed::Round, false, false},
        {0.64f, 0.15f, 0.185f, 0.95f, 0.24f, 0.5f, 0.11f, 0.065f, 0.062f, 0.045f, 0.046f, Breed::Pointed, false, false},
        {0.6f, 0.2f, 0.24f, 0.9f, 0.2f, 0.8f, 0.17f, 0.07f, 0.045f, 0.014f, 0.055f, Breed::Pointed, false, true},
        {0.7f, 0.19f, 0.25f, 0.9f, 0.3f, 0.5f, 0.145f, 0.12f, 0.082f, 0.062f, 0.062f, Breed::Round, false, false}, // lion: after its sheet, see Packs/Models/Blender/BEASTS.md
        {0.7f, 0.18f, 0.23f, 1.0f, 0.32f, 0.9f, 0.12f, 0.13f, 0.055f, 0.012f, 0.055f, Breed::None, false, true},
        {0.5f, 0.22f, 0.24f, 1.1f, 0.42f, 0.7f, 0.128f, 0.24f, 0.085f, 0.05f, 0.066f, Breed::None, false, false},
        {0.24f, 0.29f, 0.29f, 0.6f, 0.06f, 0.4f, 0.22f, 0.1f, 0.17f, 0.13f, 0.055f, Breed::None, false, false},
        {0.45f, 0.24f, 0.2f, 0.8f, 0.12f, 0.2f, 0.14f, 0.05f, 0.05f, 0.03f, 0.03f, Breed::None, false, false},
        {0.98f, 0.21f, 0.23f, 1.15f, 0.2f, 1.2f, 0.1f, 0.0f, 0.05f, 0.05f, 0.045f, Breed::None, true, false},
        {0.98f, 0.21f, 0.23f, 1.15f, 0.58f, 0.95f, 0.098f, 0.27f, 0.08f, 0.052f, 0.045f, Breed::Pointed, true, false},
        {0.36f, 0.21f, 0.18f, 0.63f, 0.23f, 0.1f, 0.12f, 0.3f, 0.09f, 0.048f, 0.05f, Breed::None, false, false}, // croc: after its sheet, see Packs/Models/Blender/BEASTS.md
        {0.72f, 0.22f, 0.25f, 0.81f, 0.508f, 0.808f, 0.09f, 0.19f, 0.06f, 0.036f, 0.034f, Breed::Long, true, false}, // stag: after its sheet, see Packs/Models/Blender/BEASTS.md
        {1.0f, 0.4f, 0.42f, 1.2f, 0.16f, 0.35f, 0.26f, 0.05f, 0.16f, 0.14f, 0.13f, Breed::Flop, true, false},
        {0.62f, 0.32f, 0.34f, 1.2f, 0.2f, -0.1f, 0.18f, 0.27f, 0.13f, 0.095f, 0.1f, Breed::Round, true, false},
        {0.44f, 0.115f, 0.135f, 0.62f, 0.18f, 0.5f, 0.085f, 0.13f, 0.05f, 0.02f, 0.03f, Breed::Pointed, false, false},
        {0.6f, 0.21f, 0.27f, 0.7f, 0.14f, 0.6f, 0.15f, 0.07f, 0.085f, 0.075f, 0.068f, Breed::None, false, false},
        {0.24f, 0.24f, 0.24f, 0.75f, 0.24f, 0.35f, 0.1f, 0.07f, 0.075f, 0.05f, 0.065f, Breed::None, false, true},
        {0.33f, 0.14f, 0.135f, 0.5f, 0.11f, 0.8f, 0.095f, 0.07f, 0.052f, 0.035f, 0.034f, Breed::Long, false, false},
        {0.14f, 0.2f, 0.22f, 1.05f, 0.2f, 0.8f, 0.12f, 0.09f, 0.065f, 0.05f, 0.045f, Breed::None, false, false},
        {0.7f, 0.19f, 0.25f, 1.05f, 0.22f, 0.9f, 0.125f, 0.0f, 0.05f, 0.05f, 0.062f, Breed::None, false, false},
    };
    return kBreeds[static_cast<u32>(head)];
}
// Scaly beasts are built in more ways than their heads say. A lizard that stands up on its legs (a drake, a dragon, a hydra) has a
// short deep trunk on tall legs, a long tail and wide wings; one that lies low sprawls, as a crocodile does, whose tail is more than
// twice its trunk. The same numbers as build() in Packs/Models/Blender/BeastTools.py: the models are made for these bones.
struct Build {
    bool upright = false; // a lizard on tall legs: it has a row of its own
    f32 tail = 1.0f; // how long a long tail is, in trunks
    f32 sprawl = 0.0f; // how far the feet stand out beside the hips, m
    f32 span = 1.25f; // of the wings, in trunks
    f32 drop = 0.0f, sinks = 0.0f; // the line of the tail, if drop is not 0: how steeply it goes down, and how far its end hangs below that (above it, under 0), m
};
Build buildOf(const Look& look) {
    const bool lizard = look.head == Look::Head::Lizard;
    if (look.head == Look::Head::Croc) return {.upright = false, .tail = 2.37f, .sprawl = 0.22f, .span = 1.25f, .drop = -0.6f, .sinks = -0.42f}; // its tail falls to the ground and lies along it
    if (lizard && !look.squat) return {.upright = true, .tail = 1.5f, .sprawl = 0.0f, .span = 2.0f, .drop = -0.45f, .sinks = 0.058f};
    if (lizard && !look.longNeck) return {.upright = false, .tail = 1.0f, .sprawl = 0.16f, .span = 1.25f, .drop = 0.0f, .sinks = 0.0f};
    return {};
}
constexpr Breed kUprightLizard = {0.48f, 0.26f, 0.27f, 0.7f, 0.44f, 1.1f, 0.128f, 0.24f, 0.085f, 0.05f, 0.07f, Breed::None, false, false};

struct Breeder {
    const Look& look;
    CreatureKit& kit;
    Array<Vec3> at; // of the joints, in the mesh
    UniquePtr<Sculptor> sculptor;

    // Bones first: all of them, and then the shapes
    u32 joint(i32 parent, Vec3 place) {
        if (look.places && at.size() < look.placeCount) place = look.places[at.size()];
        at.push(place);
        const u32 n = at.size() - 1;
        const char name[4] = {'j', static_cast<char>('0' + n / 100), static_cast<char>('0' + n / 10 % 10), static_cast<char>('0' + n % 10)};
        return kit.skeleton.addJoint(Name(StringView(name, 4)), parent, Transform::fromTranslation(parent < 0 ? place : place - at[static_cast<u32>(parent)]));
    }
    void done() {
        kit.skeleton.bindToRest();
        sculptor = makeUnique<Sculptor>(kit.skeleton);
        sculptor->detail = look.detail;
    }
    Layer& layer(CreaturePart part, f32 step) { return sculptor->layer(static_cast<u32>(part), step); }
    // The body itself, painted
    Layer& coat(f32 step) {
        Layer& of = layer(CreaturePart::Coat, step);
        of.paint = &Breeder::paint, of.painter = this;
        return of;
    }
    f32 middle = 0.5f, around = 0.2f; // of the body, for the paint
    static u32 paint(const void* user, Vec3 p, Vec3 n) {
        const Breeder& self = *static_cast<const Breeder*>(user);
        const Look& look = self.look;
        const auto as = [](CreaturePart part) { return static_cast<u32>(part); };
        const f32 wave = 0.02f * sin(p.x * 23.0f + p.y * 17.0f), side = abs(p.x);
        switch (look.pattern) {
        case Look::Pattern::Stripes:
            if (sin((p.z + 0.35f * side + wave) * 46.0f) > 0.55f && n.y > -0.4f) return as(CreaturePart::Accent);
            break;
        case Look::Pattern::Spots:
            if (sin(p.x * 39.0f + 1.0f) * sin(p.y * 41.0f + p.z * 9.0f) * sin(p.z * 37.0f + p.x * 8.0f) > 0.28f && n.y > -0.5f) return as(CreaturePart::Accent);
            break;
        case Look::Pattern::Scales:
            if (sin(p.z * 70.0f + p.y * 40.0f) * sin(p.z * 70.0f - p.y * 40.0f + p.x * 60.0f) > 0.45f && n.y > 0.0f) return as(CreaturePart::Accent);
            break;
        case Look::Pattern::Blaze:
        case Look::Pattern::Dorsal:
            if (side < (look.pattern == Look::Pattern::Blaze ? 0.06f : 0.035f) + wave * 0.4f && n.y > 0.35f) return as(CreaturePart::Accent);
            break;
        case Look::Pattern::Mask:
            if (self.kit.rig.necks.size() && abs(p.y - self.eyesAt.y) < 0.035f && p.z < self.eyesAt.z + 0.07f && p.z > self.eyesAt.z - 0.05f) return as(CreaturePart::Accent);
            break;
        case Look::Pattern::Shag:
        case Look::Pattern::None: break;
        }
        if (look.light && n.y < -0.35f + wave * 3.0f && p.y < self.middle + 0.3f * self.around) return as(CreaturePart::Light);
        return as(CreaturePart::Coat);
    }
    Vec3 eyesAt{};

    void eye(u32 joint, Vec3 from, f32 r) {
        Layer& of = layer(look.glowingEyes || look.glows ? CreaturePart::Eyes : CreaturePart::Eyes, r * 0.42f);
        of.ball(joint, from, r, 0.0f), of.rigid = static_cast<i32>(joint);
        if (look.glowingEyes || look.glows) return;
        Layer& pupil = layer(CreaturePart::Dark, r * 0.34f);
        pupil.ball(joint, from + normalize(Vec3{from.x * 5.0f, 0.02f, -0.25f}) * (r * 0.62f), r * 0.52f, 0.0f), pupil.rigid = static_cast<i32>(joint);
    }

    // A neck of some joints, and a head at its end
    CreatureRig::Neck& neck(u32 body, Vec3 root, Vec3 way, f32 length, u32 count) {
        CreatureRig::Neck& of = kit.rig.necks.emplace();
        i32 parent = static_cast<i32>(body);
        for (u32 i = 0; i <= count; ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(count);
            parent = static_cast<i32>(joint(parent, root + way * (length * t)));
            of.joints.push(static_cast<u32>(parent));
        }
        return of;
    }
    CreatureRig::Chain& chain(Array<CreatureRig::Chain>& into, u32 body, Vec3 root, Vec3 way, f32 length, u32 count, f32 phase = 0.0f, f32 sinks = 0.0f) {
        CreatureRig::Chain& of = into.emplace();
        of.phase = phase;
        i32 parent = static_cast<i32>(body);
        for (u32 i = 0; i < count; ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(max(count, 2u) - 1);
            Vec3 place = root + way * (length * t);
            place.y -= sinks * t * t;
            parent = static_cast<i32>(joint(parent, place));
            of.joints.push(static_cast<u32>(parent));
        }
        return of;
    }
    void leg(u32 body, Vec3 hip, Vec3 foot, Vec3 knee, f32 phase, bool front, f32 side, f32 lifts) {
        CreatureRig::Leg of;
        of.hip = joint(static_cast<i32>(body), hip), of.knee = joint(static_cast<i32>(of.hip), knee), of.foot = joint(static_cast<i32>(of.knee), foot);
        hip = at[of.hip], knee = at[of.knee], foot = at[of.foot]; // a model has its own
        of.stands = foot, of.knees = knee + (knee - (hip + foot) * 0.5f) * 6.0f, of.phase = phase, of.front = front, of.side = side, of.lifts = lifts;
        kit.rig.legs.push(of);
    }
    void wingsOf(u32 body, Vec3 root, f32 span) {
        for (u32 side = 0; side < 2; ++side) {
            CreatureRig::Wing of;
            const f32 m = mirrored(side);
            of.inner = joint(static_cast<i32>(body), {m * root.x, root.y, root.z}), of.outer = joint(static_cast<i32>(of.inner), {m * (root.x + span * 0.42f), root.y + 0.03f, root.z}), of.side = m, of.phase = 0.0f;
            kit.rig.wings.push(of);
        }
    }
    void growWings(f32 span, f32 deep, bool feathers, CreaturePart part = CreaturePart::Wings) {
        for (const CreatureRig::Wing& wing : kit.rig.wings) {
            const f32 m = wing.side, thin = 0.011f * max(span, 0.7f);
            Layer& of = layer(part, thin * 1.35f);
            of.cone(wing.inner, {}, thin * 2.6f, {m * span * 0.42f, 0.03f, 0}, thin * 2.0f, 0.02f), of.cone(wing.outer, {}, thin * 2.0f, {m * span * 0.58f, 0.0f, deep * 0.25f}, thin, 0.02f);
            const u32 count = feathers ? 6 : 4;
            for (u32 i = 0; i < count; ++i) {
                const f32 t = static_cast<f32>(i) / static_cast<f32>(count - 1);
                const bool out = t > 0.45f;
                const f32 x = out ? (t - 0.45f) / 0.55f * span * 0.54f : t / 0.45f * span * 0.36f + 0.05f * span;
                const Vec3 from{m * x, 0.0f, out ? deep * 0.2f * (t - 0.45f) : 0.0f}, to = from + Vec3{m * span * 0.1f * t, -0.01f, deep * (feathers ? 1.0f - 0.35f * t : 0.85f + 0.15f * cos(t * 9.0f))};
                const Vec3 along = normalize(to - from);
                of.egg(out ? wing.outer : wing.inner, (from + to) * 0.5f, {span * (feathers ? 0.105f : 0.15f), thin * 1.1f, length(to - from) * 0.54f}, 0.02f, Quat::fromTo({0, 0, 1}, along));
            }
        }
    }

    void head(const CreatureRig::Neck& of, const Breed& b, Look::Head kind, Layer& skin) {
        const u32 h = of.joints.back();
        const f32 s = b.skull;
        const f32 step = clamp(s * 0.085f, 0.007f, 0.016f);
        if (kind == Look::Head::Man || kind == Look::Head::Centaur) {
            // A face of their own above the shoulders of an animal
            Layer& face = layer(CreaturePart::Light, 0.0085f);
            face.egg(h, {0, 0.04f, 0}, {s * 0.82f, s * 1.05f, s * 0.95f}), face.cone(h, {0, -0.05f, -0.03f}, s * 0.5f, {0, -0.075f, -0.05f}, s * 0.38f, 0.04f);
            face.cone(h, {0, 0.05f, -s * 0.9f}, 0.009f, {0, 0.0f, -s * 1.02f}, 0.014f, 0.015f), face.cone(h, {-0.02f, -0.045f, -s * 0.86f}, 0.006f, {0.02f, -0.045f, -s * 0.86f}, 0.006f, 0.01f), face.rigid = static_cast<i32>(h);
            for (u32 side = 0; side < 2; ++side) eye(h, {mirrored(side) * s * 0.36f, 0.045f, -s * 0.84f}, 0.0165f);
            Layer& hair = layer(CreaturePart::Mane, 0.012f);
            hair.egg(h, {0, 0.075f, 0.03f}, {s * 0.95f, s * 1.05f, s * 0.95f});
            for (u32 i = 0; i < 5; ++i) hair.cone(h, {(static_cast<f32>(i) - 2.0f) * s * 0.4f, 0.02f, s * 0.55f}, s * 0.3f, {(static_cast<f32>(i) - 2.0f) * s * 0.45f, -0.2f, s * 0.75f}, s * 0.16f, 0.03f);
            hair.cone(h, {0, -0.09f, -s * 0.6f}, s * 0.3f, {0, -0.2f, -s * 0.75f}, 0.02f, 0.02f);
            hair.egg(h, {0, 0.02f, -s * 1.05f}, {s * 0.62f, s * 0.8f, s * 0.5f}, -0.01f), hair.rigid = static_cast<i32>(h);
            return;
        }
        const f32 droops = b.hoofs && kind != Look::Head::Boar && kind != Look::Head::Rhino ? 0.62f * b.muzzle : 0.0f; // horses, stags
        const Vec3 nose{0, -0.12f * s - droops, -s * 0.55f - b.muzzle + 0.25f * droops};
        if (kind == Look::Head::Bug) skin.egg(h, {}, {s, s * 0.85f, s * 0.9f}, 0.03f);
        else skin.egg(h, {}, {s * 0.92f, s * 0.95f, s * 1.08f}, 0.06f);
        const bool elephant = kind == Look::Head::Elephant;
        if (b.beak) {
            Layer& beak = layer(CreaturePart::Horns, step);
            beak.cone(h, {0, 0.0f, -s * 0.75f}, b.wide, nose + Vec3{0, -0.35f * s, 0}, b.tip, 0.01f), beak.rigid = static_cast<i32>(h);
        } else if (!elephant) {
            skin.cone(h, {0, -0.02f * s, -s * 0.4f}, b.wide * 1.1f, nose, b.tip, 0.05f);
            Layer& tip = layer(CreaturePart::Dark, step);
            if (kind != Look::Head::Lizard && kind != Look::Head::Croc && kind != Look::Head::Toad && kind != Look::Head::Bug && !b.hoofs) tip.ball(h, nose + Vec3{0, b.tip * 0.55f, -b.tip * 0.75f}, b.tip * 0.42f, 0.0f);
            else for (u32 side = 0; side < 2; ++side) tip.ball(h, nose + Vec3{mirrored(side) * b.tip * 0.5f, b.tip * 0.6f, -b.tip * 0.62f}, b.tip * 0.2f, 0.0f);
            tip.rigid = static_cast<i32>(h);
        }
        if (of.jaw >= 0) { // below, with teeth
            const u32 j = static_cast<u32>(of.jaw);
            const Vec3 end = nose - (at[j] - at[h]) + Vec3{0, -b.tip * 0.7f, 0.035f};
            skin.cone(j, {0, 0, 0}, b.wide * 0.72f, end, b.tip * 0.62f, 0.012f);
            const bool flat = b.hoofs || kind == Look::Head::Toad || kind == Look::Head::Tortoise;
            Layer& mouth = layer(CreaturePart::Mouth, step);
            mouth.cone(h, {0, -0.32f * s, -s * 0.4f}, b.wide * 0.55f, nose + Vec3{0, -b.tip * 0.6f, 0.03f}, b.tip * 0.4f), mouth.rigid = static_cast<i32>(h);
            if (!flat) {
                Layer& teeth = layer(CreaturePart::Claws, max(step * 0.55f, 0.0045f));
                const u32 rows = kind == Look::Head::Croc || kind == Look::Head::Lizard ? 5 : 2;
                for (u32 side = 0; side < 2; ++side) {
                    for (u32 i = 0; i < rows; ++i) {
                        const f32 t = 1.0f - 0.72f * static_cast<f32>(i) / static_cast<f32>(rows), r = lerp(b.wide, b.tip, t), big = look.sabres && i == 0 ? 3.2f : 1.0f;
                        const Vec3 gum = Vec3{mirrored(side) * r * 0.62f, -0.02f * s - r * 0.55f, -s * 0.4f} + (nose - Vec3{0, -0.02f * s, -s * 0.4f}) * t;
                        teeth.cone(h, gum, r * 0.17f + 0.003f, gum + Vec3{0, -r * 0.62f * big, -0.004f}, 0.0022f, 0.0f);
                    }
                }
                teeth.rigid = static_cast<i32>(h);
            }
        }
        for (u32 side = 0; side < 2; ++side) {
            const f32 m = mirrored(side);
            const bool high = kind == Look::Head::Toad || kind == Look::Head::Croc;
            const f32 big = kind == Look::Head::Owl || kind == Look::Head::Bug ? 0.34f : kind == Look::Head::Toad ? 0.26f : elephant || kind == Look::Head::Rhino ? 0.1f : 0.165f;
            Vec3 place{m * s * (b.beak || kind == Look::Head::Cat || kind == Look::Head::Lion ? 0.5f : 0.66f), s * (high ? 0.85f : 0.3f), -s * (high ? 0.4f : 0.72f)};
            if (kind == Look::Head::Bug) place = {m * s * 0.7f, s * 0.2f, -s * 0.5f};
            eyesAt = at[h] + place;
            if (high) skin.ball(h, place, s * big * 1.1f, 0.02f);
            eye(h, place + Vec3{0, 0, high ? -0.012f : 0.0f}, s * big);
            if (!b.beak && !high && kind != Look::Head::Bug && kind != Look::Head::Hare) skin.cone(h, place + Vec3{-m * 0.01f, s * 0.17f, -0.004f}, s * 0.07f, place + Vec3{m * 0.02f, s * 0.24f, 0.05f}, s * 0.07f, 0.015f); // brows
            switch (b.ears) {
            case Breed::Pointed: skin.cone(h, {m * s * 0.55f, s * 0.65f, s * 0.25f}, s * 0.3f, {m * s * 0.78f, s * (kind == Look::Head::Boar ? 1.25f : 1.65f), s * 0.25f}, s * 0.05f, 0.015f); break;
            case Breed::Round: skin.egg(h, {m * s * 0.75f, s * 0.78f, s * 0.25f}, {s * 0.32f, s * 0.36f, s * 0.13f}, 0.015f); break;
            case Breed::Long: skin.cone(h, {m * s * 0.4f, s * 0.7f, s * 0.35f}, s * 0.2f, {m * s * (kind == Look::Head::Hare ? 0.55f : 1.6f), s * (kind == Look::Head::Hare ? 2.7f : 1.25f), s * 0.6f}, s * 0.1f, 0.015f); break;
            case Breed::Flop: skin.egg(h, {m * s * 1.25f, 0.0f, s * 0.35f}, {s * 0.62f, s * 0.95f, s * 0.1f}, 0.03f, Quat::fromAxisAngle({0, 1, 0}, -m * 0.5f)); break;
            case Breed::None: break;
            }
            if (look.horns) {
                Layer& horn = layer(CreaturePart::Horns, step);
                const Vec3 way[] = {{m * s * 0.45f, s * 0.75f, s * 0.1f}, {m * s * 0.8f, s * 1.5f, s * 0.55f}, {m * s * 0.95f, s * 1.9f, s * 1.35f}, {m * s * 0.85f, s * 1.85f, s * 2.1f}};
                horn.curve(h, way, s * 0.19f, s * 0.03f), horn.rigid = static_cast<i32>(h);
            }
            if (look.antlers) {
                Layer& horn = layer(CreaturePart::Horns, step);
                const Vec3 way[] = {{m * s * 0.35f, s * 0.85f, s * 0.2f}, {m * s * 1.4f, s * 2.6f, s * 0.9f}, {m * s * 2.3f, s * 4.1f, s * 0.3f}, {m * s * 2.0f, s * 5.4f, -s * 0.9f}};
                horn.curve(h, way, s * 0.15f, s * 0.05f);
                for (u32 i = 0; i < 3; ++i) horn.cone(h, way[i] + (way[i + 1] - way[i]) * 0.6f, s * 0.1f, way[i] + (way[i + 1] - way[i]) * 0.6f + Vec3{m * s * 0.35f, s * 0.9f, -s * 1.0f}, s * 0.03f, 0.01f);
                horn.rigid = static_cast<i32>(h);
            }
            if (look.tusks || kind == Look::Head::Boar) {
                Layer& tusk = layer(CreaturePart::Claws, step * 0.8f);
                if (elephant) {
                    const Vec3 way[] = {{m * s * 0.45f, -s * 0.5f, -s * 0.7f}, {m * s * 0.55f, -s * 1.3f, -s * 1.4f}, {m * s * 0.5f, -s * 1.35f, -s * 2.3f}, {m * s * 0.35f, -s * 0.9f, -s * 2.9f}};
                    tusk.curve(h, way, s * 0.17f, s * 0.03f);
                } else tusk.cone(h, nose + Vec3{m * b.tip * 0.9f, -b.tip * 0.5f, s * 0.35f}, s * 0.11f, nose + Vec3{m * b.tip * 1.5f, b.tip * 1.4f, s * 0.05f}, s * 0.025f);
                tusk.rigid = static_cast<i32>(h);
            }
        }
        if (elephant) {
            const Vec3 way[] = {{0, -s * 0.1f, -s * 0.8f}, {0, -s * 0.9f, -s * 1.35f}, {0, -s * 1.9f, -s * 1.45f}, {0, -s * 2.9f, -s * 1.3f}, {0, -s * 3.3f, -s * 1.6f}};
            skin.curve(h, way, s * 0.42f, s * 0.15f, 0.05f);
        }
        if (kind == Look::Head::Rhino || look.spines == look.horns) {
            if (kind == Look::Head::Rhino) {
                Layer& horn = layer(CreaturePart::Horns, step);
                horn.cone(h, nose + Vec3{0, b.tip * 0.7f, 0.02f}, b.tip * 0.6f, nose + Vec3{0, b.tip * 4.0f, 0.03f - b.tip}, 0.008f), horn.rigid = static_cast<i32>(h);
            }
        }
        if (kind == Look::Head::Bug) {
            Layer& feeler = layer(CreaturePart::Dark, 0.007f);
            for (u32 side = 0; side < 2; ++side) feeler.cone(h, {mirrored(side) * s * 0.3f, s * 0.6f, -s * 0.5f}, 0.009f, {mirrored(side) * s * 1.1f, s * 1.6f, -s * 1.8f}, 0.005f), feeler.cone(h, {mirrored(side) * s * 0.35f, -s * 0.4f, -s * 0.7f}, 0.02f, {mirrored(side) * s * 0.1f, -s * 0.5f, -s * 1.35f}, 0.006f);
            feeler.rigid = static_cast<i32>(h);
        }
        if (look.mane) {
            Layer& mane = layer(CreaturePart::Mane, step * 1.4f);
            if (b.hoofs) { // along the neck
                for (u32 i = 0; i + 1 < of.joints.size(); ++i) {
                    const f32 n = static_cast<f32>(of.joints.size() - 1);
                    const auto off = [&](u32 k) { return Vec3{0, cos(b.rise), sin(b.rise)} * lerp(b.chest * 0.62f, s * 0.8f, static_cast<f32>(k) / n); };
                    mane.cone(of.joints[i], off(i), 0.032f, at[of.joints[i + 1]] - at[of.joints[i]] + off(i + 1), 0.032f, 0.02f);
                }
                mane.cone(h, {0, s * 0.8f, s * 0.5f}, 0.035f, {0, s * 0.75f, -s * 0.75f}, 0.018f, 0.02f);
            } else {
                for (u32 i = 0; i < 14; ++i) {
                    const f32 a = kTwoPi * static_cast<f32>(i) / 14.0f;
                    mane.cone(h, {sin(a) * s * 0.75f, cos(a) * s * 0.75f, s * 0.35f}, s * 0.45f, {sin(a) * s * 1.55f, cos(a) * s * 1.45f - s * 0.2f, s * 0.95f}, s * 0.14f, 0.03f);
                }
                mane.egg(h, {0, 0, -s * 0.75f}, {s * 0.95f, s * 0.95f, s * 0.75f}, -0.01f);
            }
        }
        if (look.hood) {
            Layer& hood = layer(CreaturePart::Accent, step * 1.2f);
            hood.egg(h, {0, -s * 0.8f, s * 0.75f}, {s * 2.0f, s * 1.9f, s * 0.3f}, 0.02f), hood.rigid = static_cast<i32>(h);
        }
    }

    void tail(const CreatureRig::Chain& of, f32 thick, Layer& skin) {
        const u32 n = of.joints.size();
        if (n < 2) return;
        const bool bushy = look.tail == Look::Tail::Bushy, reptile = look.tail == Look::Tail::Lizard || look.tail == Look::Tail::Spiked || look.tail == Look::Tail::Serpent || look.tail == Look::Tail::Sting;
        for (u32 i = 0; i + 1 < n; ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(n - 1), u = static_cast<f32>(i + 1) / static_cast<f32>(n - 1);
            const auto r = [&](f32 x) { return bushy ? thick * (0.35f + 0.75f * sin(kPi * min(x * 0.85f + 0.08f, 1.0f))) : reptile ? thick * (1.0f - 0.86f * x) : thick * (0.3f - 0.12f * x); };
            skin.cone(of.joints[i], {}, r(t), at[of.joints[i + 1]] - at[of.joints[i]], r(u), 0.04f);
        }
        const u32 end = of.joints.back();
        const Vec3 way = normalize(at[end] - at[of.joints[n - 2]]);
        if (look.tail == Look::Tail::Tuft || look.tail == Look::Tail::Hand) {
            Layer& tuft = layer(CreaturePart::Mane, 0.011f);
            tuft.egg(end, way * thick * 0.4f, {thick * 0.55f, thick * 0.55f, thick * 0.85f}), tuft.rigid = static_cast<i32>(end);
        }
        if (look.tail == Look::Tail::Sting || look.tail == Look::Tail::Spiked) {
            Layer& spike = layer(CreaturePart::Claws, 0.0085f);
            spike.cone(end, {}, thick * 0.3f, way * thick * 1.5f, 0.004f);
            if (look.tail == Look::Tail::Spiked) for (u32 i = 0; i < 4; ++i) spike.cone(end, way * (-0.05f * static_cast<f32>(i % 2)), thick * 0.24f, way * (-0.05f * static_cast<f32>(i % 2)) + Vec3{mirrored(i / 2) * thick * 1.2f, thick * 0.6f, 0}, 0.004f);
            spike.rigid = static_cast<i32>(end);
        }
        if (look.tail == Look::Tail::Serpent) {
            skin.egg(end, way * thick * 0.4f, {thick * 0.42f, thick * 0.34f, thick * 0.6f}, 0.02f);
            for (u32 side = 0; side < 2; ++side) eye(end, way * thick * 0.6f + Vec3{mirrored(side) * thick * 0.3f, thick * 0.2f, 0}, thick * 0.1f);
        }
        if (look.tail == Look::Tail::Flipper || look.tail == Look::Tail::Feathers) {
            Layer& fan = layer(look.tail == Look::Tail::Feathers && look.wings ? CreaturePart::Wings : CreaturePart::Coat, 0.013f);
            for (u32 i = 0; i < 3; ++i) fan.egg(end, way * thick * 1.1f + Vec3{(static_cast<f32>(i) - 1.0f) * thick * 0.9f, 0, 0}, {thick * 0.55f, 0.018f, thick * 1.5f}, 0.02f, Quat::fromAxisAngle({0, 1, 0}, (static_cast<f32>(i) - 1.0f) * 0.4f));
        }
    }

    // --- The plans
    void beast() {
        CreatureRig& rig = kit.rig;
        const Look::Head kind = look.head == Look::Head::Owl ? Look::Head::Eagle : look.head; // an owl's head is for birds
        Build build = buildOf(look);
        Breed b = build.upright ? kUprightLizard : breedOf(kind);
        if (const Look::Proportions* own = look.proportions) {
            b.leg = own->leg, b.body = own->body, b.chest = own->chest, b.length = own->length, b.neck = own->neck, b.rise = own->rise, b.skull = own->skull, b.muzzle = own->muzzle, b.limb = own->limb, b.hoofs = own->hoofs;
            build.tail = own->tail, build.sprawl = own->sprawl, build.span = own->span, build.drop = own->drop, build.sinks = own->sinks;
        }
        if (look.squat && !look.proportions) b.leg *= 0.62f, b.body *= 1.1f;
        if (look.longNeck && !look.proportions) b.neck = max(b.neck, 0.4f) * 1.7f, b.rise = max(b.rise, 0.95f);
        const f32 y = b.leg + b.body * 0.55f, half = b.length * 0.5f;
        middle = y, around = b.body;
        const u32 body = joint(-1, {0, y, 0});
        const bool man = look.head == Look::Head::Centaur;
        for (u32 i = 0; i < look.heads; ++i) {
            const Look::Proportions usual, &own = look.proportions ? *look.proportions : usual;
            const f32 place = look.heads > 1 ? static_cast<f32>(i) / static_cast<f32>(look.heads - 1) - 0.5f : 0.0f, spread = place * (own.fan > 0.0f ? own.fan : min(0.55f * static_cast<f32>(look.heads), 2.2f));
            const f32 up = b.rise + (look.heads > 2 ? (0.25f + own.lift) * static_cast<f32>(i % 2) : 0.0f);
            const Vec3 way = Quat::fromAxisAngle({0, 1, 0}, -spread).rotate({0, sin(up), -cos(up)});
            CreatureRig::Neck& n = neck(body, {sin(spread) * b.chest * 0.55f + 2.0f * place * own.apart, y + b.chest * 0.45f, -half - b.chest * 0.12f}, man ? Vec3{0, 1, 0} : way, man ? 0.62f : b.neck, b.neck > 0.4f || man ? 3 : 2);
            n.aside = spread;
            const u32 h = n.joints.back();
            const Vec3 top = at[h];
            if (look.head != Look::Head::Man && !man && !b.beak && look.head != Look::Head::Bug) n.jaw = static_cast<i32>(joint(static_cast<i32>(h), top + Vec3{0, -0.42f * b.skull, -0.15f * b.skull}));
            n.mouth = {0, -0.15f * b.skull, -b.skull * 0.6f - b.muzzle};
        }
        for (u32 side = 0; side < 2; ++side) {
            const f32 m = mirrored(side), wide = b.body * 0.62f + b.limb * 0.4f, out = wide + build.sprawl; // the hips under the trunk, the feet out beside it if it sprawls
            const f32 bent = build.sprawl > 0.0f ? wide + build.sprawl * 0.8f : wide + (look.squat || b.leg < 0.3f ? 0.09f : 0.01f); // where the knees and elbows are
            const f32 bow = b.hoofs ? 0.03f : 0.05f;
            leg(body, {m * wide, y - b.chest * 0.15f, -half + 0.02f}, {m * out, b.limb * 0.7f, -half - 0.02f}, {m * bent, y * 0.5f + 0.02f, -half + bow}, side ? 0.5f : 0.0f, true, m, 0.13f);
            leg(body, {m * wide, y - b.body * 0.1f, half - 0.02f}, {m * out, b.limb * 0.7f, half + 0.04f}, {m * bent, y * 0.5f + 0.03f, half - bow * 0.6f + 0.05f}, side ? 0.0f : 0.5f, false, m, 0.13f);
        }
        // Hoofed animals bend their front legs forward, like the hind legs of others
        if (b.hoofs) for (CreatureRig::Leg& l : rig.legs) if (l.front) l.knees.z = -half - 0.2f;
        if (look.tail != Look::Tail::None) {
            const f32 lengthOf = look.proportions ? b.length * build.tail : look.tail == Look::Tail::Stub ? 0.12f : look.tail == Look::Tail::Lizard || look.tail == Look::Tail::Spiked || look.tail == Look::Tail::Serpent || look.tail == Look::Tail::Sting ? b.length * build.tail : b.length * 0.6f;
            for (u32 i = 0; i < look.tails; ++i) {
                static constexpr f32 kAside[] = {0.0f, 0.6f, 1.15f, 0.95f, 0.3f}, kUp[] = {-0.55f, 0.95f, 0.35f, -0.35f, 0.15f}; // in tiers, from the middle one outward
                const u32 out = min(i > look.tails / 2 ? i - look.tails / 2 : look.tails / 2 - i, 4u);
                const f32 tiers = look.proportions ? look.proportions->tiers : 0.0f, spread = look.tails > 1 ? lerp((static_cast<f32>(i) / static_cast<f32>(look.tails - 1) - 0.5f) * 1.9f, i > look.tails / 2 ? kAside[out] : -kAside[out], tiers) : 0.0f;
                chain(rig.tails, body, {0, y + b.body * 0.35f + (look.proportions ? look.proportions->dock : 0.0f), half + b.body * 0.45f}, normalize(Vec3{sin(spread), look.tails > 1 ? lerp(0.5f, kUp[out], tiers) : build.drop != 0.0f ? build.drop : look.head == Look::Head::Croc || look.head == Look::Head::Lizard ? -0.15f : -0.45f, cos(spread)}), lengthOf, look.tail == Look::Tail::Stub ? 2 : 5, static_cast<f32>(i) * 0.7f, build.drop != 0.0f ? build.sinks : look.head == Look::Head::Lizard ? 0.12f * b.leg : 0.0f);
            }
        }
        const f32 span = b.length * build.span;
        if (look.wings) {
            const Look::Proportions usual, &own = look.proportions ? *look.proportions : usual;
            wingsOf(body, {b.body * 0.5f + own.out, y + b.chest * 0.75f - own.low, -half * 0.45f - own.ahead}, span);
            for (CreatureRig::Wing& wing : rig.wings) wing.hang = own.hang, wing.raised = own.raised, wing.wrist = own.wrist, wing.turns = own.turns;
        }
        rig.height = y + b.body + sin(b.rise) * b.neck, rig.radius = b.body * 1.35f + 0.06f, rig.reach = half + b.neck * cos(b.rise) + b.muzzle + b.skull, rig.stride = b.leg * 1.25f, rig.lies = b.body * 0.9f;
        rig.saddle = {0, b.body * 1.04f + (look.proportions ? look.proportions->seat : 0.0f), -0.12f * b.length};
        done();

        Layer& skin = coat(clamp(b.body * 0.075f, 0.012f, 0.026f));
        skin.egg(body, {0, 0.02f, -half * 0.55f}, {b.chest * 0.92f, b.chest * 1.08f, half * 0.72f}, 0.08f);
        skin.egg(body, {0, 0.0f, half * 0.45f}, {b.body * 0.95f, b.body, half * 0.78f}, 0.1f);
        skin.cone(body, {0, 0.0f, -half * 0.7f}, b.body * 0.85f, {0, 0.02f, half * 0.8f}, b.body * 0.85f, 0.1f);
        for (const CreatureRig::Leg& l : rig.legs) {
            const f32 big = l.front ? 1.0f : 1.25f;
            skin.cone(l.hip, {-l.side * b.limb * 0.3f, 0, 0}, b.limb * 1.9f * big, at[l.knee] - at[l.hip], b.limb * 1.05f, 0.06f), skin.cone(l.knee, {}, b.limb * 1.05f, at[l.foot] - at[l.knee], b.limb * 0.72f, 0.02f);
            if (!b.hoofs) skin.egg(l.foot, {0, -b.limb * 0.2f, -b.limb * 0.55f}, {b.limb * 1.0f, b.limb * 0.55f, b.limb * 1.5f}, 0.02f);
        }
        Layer& claws = layer(CreaturePart::Claws, clamp(b.limb * 0.16f, 0.006f, 0.014f));
        for (const CreatureRig::Leg& l : rig.legs) {
            if (b.hoofs) claws.cone(l.foot, {0, b.limb * 0.35f, 0}, b.limb * 0.8f, {0, -b.limb * 0.05f, -b.limb * 0.15f}, b.limb * 1.02f, 0.0f), claws.cut(l.foot, {0, -b.limb * 0.7f, 0}, {0, -1, 0});
            else for (u32 i = 0; i < 3; ++i) claws.cone(l.foot, {(static_cast<f32>(i) - 1.0f) * b.limb * 0.6f, -b.limb * 0.2f, -b.limb * 1.75f}, b.limb * 0.24f, {(static_cast<f32>(i) - 1.0f) * b.limb * 0.65f, -b.limb * 0.6f, -b.limb * 2.35f}, 0.004f, 0.0f);
        }
        for (const CreatureRig::Neck& n : rig.necks) {
            const u32 count = n.joints.size();
            for (u32 i = 0; i + 1 < count && !man; ++i) {
                const f32 t = static_cast<f32>(i) / static_cast<f32>(count - 1), u = static_cast<f32>(i + 1) / static_cast<f32>(count - 1);
                const f32 thick = look.heads > 1 || b.hoofs ? 0.62f : 0.82f;
                skin.cone(n.joints[i], {}, lerp(b.chest * thick, b.skull * 0.72f, t), at[n.joints[i + 1]] - at[n.joints[i]], lerp(b.chest * thick, b.skull * 0.72f, u), 0.07f);
            }
            if (man) manTorso(n);
            head(n, b, kind, skin);
        }
        for (const CreatureRig::Chain& t : rig.tails) tail(t, look.tail == Look::Tail::Bushy ? b.body * 0.5f : look.tail == Look::Tail::Stub ? b.body * 0.75f : b.body * 0.62f, skin);
        if (look.wings) growWings(span, b.length * 0.62f, kind == Look::Head::Eagle || look.head == Look::Head::Horse || look.head == Look::Head::Man);
        if (look.spines || look.pattern == Look::Pattern::Shag) {
            Layer& spines = layer(look.spines ? CreaturePart::Horns : CreaturePart::Coat, 0.012f);
            if (look.spines) for (u32 i = 0; i < 9; ++i) {
                const f32 t = static_cast<f32>(i) / 8.0f, z = lerp(-half * 1.05f, half * 1.1f, t), up = b.body * 0.86f, tall = 0.05f + 0.1f * sin(kPi * t);
                spines.cone(body, {0, up, z}, 0.028f, {0, up + tall, z + 0.05f}, 0.005f, 0.01f);
            }
            else for (u32 i = 0; i < 20; ++i) {
                const f32 z = lerp(-half * 1.1f, half * 1.1f, static_cast<f32>(i / 2) / 9.0f), m = mirrored(i % 2);
                spines.cone(body, {m * b.body * 0.75f, 0, z}, 0.07f, {m * b.body * 0.95f, -b.body * 1.35f, z + 0.03f}, 0.016f, 0.04f);
            }
        }
        if (look.shell) {
            Layer& shell = layer(CreaturePart::Shell, 0.017f);
            shell.egg(body, {0, b.body * 0.3f, 0}, {b.body * 1.35f, b.body * 1.25f, half * 1.35f}), shell.cut(body, {0, -0.02f, 0}, {0, -1, 0});
            for (u32 i = 0; i < 9; ++i) shell.egg(body, {(static_cast<f32>(i % 3) - 1.0f) * b.body * 0.8f, b.body * (i % 3 == 1 ? 1.5f : 1.12f), (static_cast<f32>(i / 3) - 1.0f) * half * 0.75f}, {b.body * 0.42f, b.body * 0.16f, half * 0.32f}, 0.02f);
            shell.rigid = static_cast<i32>(body);
        }
        if (look.growth) {
            Layer& moss = layer(CreaturePart::Mane, 0.017f);
            for (u32 i = 0; i < 12; ++i) moss.ball(body, {sin(static_cast<f32>(i) * 2.1f) * b.body * 0.7f, b.body * 0.9f, lerp(-half, half, static_cast<f32>(i) / 11.0f)}, 0.05f + 0.03f * static_cast<f32>(i % 3), 0.03f);
        }
        if (look.saddle) {
            Layer& saddle = layer(CreaturePart::Leather, 0.014f);
            const f32 z = rig.saddle.z;
            saddle.egg(body, {0, 0.01f, z}, {b.body * 1.13f, b.body * 1.13f, 0.24f}), saddle.cut(body, {0, b.body * 0.1f, 0}, {0, -1, 0});
            saddle.cone(body, {0, b.body * 1.1f, z - 0.2f}, 0.035f, {0, b.body * 1.35f, z - 0.24f}, 0.03f, 0.04f), saddle.cone(body, {-0.1f, b.body * 1.14f, z + 0.24f}, 0.035f, {0.1f, b.body * 1.14f, z + 0.24f}, 0.035f, 0.05f), saddle.cone(body, {0, b.body * 1.14f, z + 0.24f}, 0.04f, {0, b.body * 1.32f, z + 0.28f}, 0.05f, 0.04f);
            Layer& girth = layer(CreaturePart::Leather, 0.012f);
            girth.egg(body, {0, 0.0f, -half * 0.3f}, {b.chest * 1.0f, b.chest * 1.12f, half * 0.8f}, 0.0f), girth.cut(body, {0, 0, z - 0.05f}, {0, 0, -1}), girth.cut(body, {0, 0, z + 0.03f}, {0, 0, 1});
        }
    }
    void manTorso(const CreatureRig::Neck& n) {
        Layer& torso = layer(CreaturePart::Light, 0.014f);
        const u32 root = n.joints[0], chest = n.joints[1];
        torso.cone(root, {0, -0.12f, 0.05f}, 0.17f, {0, 0.16f, 0}, 0.13f, 0.06f), torso.egg(chest, {0, 0.1f, 0}, {0.19f, 0.2f, 0.12f}, 0.07f), torso.cone(chest, {-0.17f, 0.2f, 0}, 0.06f, {0.17f, 0.2f, 0}, 0.06f, 0.05f), torso.cone(chest, {0, 0.2f, 0}, 0.06f, {0, 0.38f, 0}, 0.055f, 0.03f);
        for (u32 side = 0; side < 2; ++side) {
            const f32 m = mirrored(side);
            torso.cone(chest, {m * 0.2f, 0.19f, 0}, 0.055f, {m * 0.29f, -0.06f, -0.04f}, 0.045f, 0.03f), torso.cone(chest, {m * 0.29f, -0.06f, -0.04f}, 0.043f, {m * 0.2f, -0.02f, -0.3f}, 0.033f, 0.015f), torso.ball(chest, {m * 0.19f, -0.01f, -0.34f}, 0.04f);
        }
    }

    void legsAround(u32 body, u32 pairs, f32 fromZ, f32 toZ, f32 hipX, f32 y, f32 out, f32 kneeUp, f32 fan) {
        for (u32 i = 0; i < pairs; ++i) {
            const f32 t = pairs > 1 ? static_cast<f32>(i) / static_cast<f32>(pairs - 1) : 0.5f, a = (t - 0.5f) * fan;
            for (u32 side = 0; side < 2; ++side) {
                const f32 m = mirrored(side), z = lerp(fromZ, toZ, t);
                const Vec3 hip{m * hipX, y, z}, foot{m * (hipX + out * cos(a)), 0.015f, z + out * sin(a)};
                leg(body, hip, foot, (hip + foot) * 0.5f + Vec3{m * out * 0.05f, kneeUp, 0}, 0.5f * static_cast<f32>((i + side) % 2), i == 0, m, 0.09f);
            }
        }
    }
    void growLegs(CreaturePart part, f32 thick, f32 step) {
        Layer& legs = layer(part, step);
        for (const CreatureRig::Leg& l : kit.rig.legs) legs.cone(l.hip, {}, thick * 1.3f, at[l.knee] - at[l.hip], thick, 0.012f), legs.cone(l.knee, {}, thick, at[l.foot] - at[l.knee], thick * 0.35f, 0.012f);
    }

    void spider() {
        CreatureRig& rig = kit.rig;
        const u32 body = joint(-1, {0, 0.36f, 0});
        CreatureRig::Neck& n = neck(body, {0, 0.36f, -0.12f}, {0, 0, -1}, 0.12f, 1);
        n.mouth = {0, -0.04f, -0.16f};
        const u32 h = n.joints.back();
        chain(rig.tails, body, {0, 0.4f, 0.12f}, {0, 0.2f, 1}, 0.24f, 2);
        legsAround(body, 4, -0.13f, 0.11f, 0.09f, 0.36f, 0.62f, 0.34f, 2.1f);
        rig.height = 0.75f, rig.radius = 0.36f, rig.reach = 0.75f, rig.stride = 0.42f, rig.lies = 0.2f;
        middle = 0.36f, around = 0.2f;
        done();
        Layer& skin = coat(0.014f);
        skin.egg(body, {}, {0.14f, 0.1f, 0.17f}), skin.egg(h, {0, 0.01f, 0}, {0.1f, 0.085f, 0.1f}), skin.egg(rig.tails[0].joints[0], {0, 0.03f, 0.18f}, {0.22f, 0.2f, 0.27f}, 0.03f);
        for (u32 i = 0; i < 8; ++i) eye(h, {mirrored(i % 2) * (0.02f + 0.022f * static_cast<f32>(i / 2 % 2)), 0.03f + 0.026f * static_cast<f32>(i / 4), -0.09f + 0.012f * static_cast<f32>(i / 2)}, i < 2 ? 0.018f : 0.012f);
        Layer& fangs = layer(CreaturePart::Claws, 0.007f);
        for (u32 side = 0; side < 2; ++side) fangs.cone(h, {mirrored(side) * 0.035f, -0.03f, -0.08f}, 0.024f, {mirrored(side) * 0.022f, -0.12f, -0.12f}, 0.005f);
        fangs.rigid = static_cast<i32>(h);
        growLegs(CreaturePart::Coat, 0.026f, 0.0105f);
        if (look.light) {
            Layer& mark = layer(CreaturePart::Light, 0.012f);
            mark.egg(rig.tails[0].joints[0], {0, 0.13f, 0.2f}, {0.06f, 0.12f, 0.12f});
        }
    }

    void scorpion() {
        CreatureRig& rig = kit.rig;
        const u32 body = joint(-1, {0, 0.24f, 0});
        CreatureRig::Neck& n = neck(body, {0, 0.24f, -0.3f}, {0, 0, -1}, 0.06f, 1);
        n.mouth = {0, 0, -0.08f};
        const u32 h = n.joints.back();
        CreatureRig::Chain& t = chain(rig.tails, body, {0, 0.28f, 0.34f}, {0, 0.35f, 1}, 0.95f, 6);
        look.plan == Look::Plan::Scorpion ? void() : void(t.joints.clear());
        legsAround(body, 3, -0.15f, 0.2f, 0.13f, 0.24f, 0.42f, 0.2f, 1.6f);
        for (u32 side = 0; side < 2; ++side) chain(rig.arms, body, {mirrored(side) * 0.15f, 0.24f, -0.26f}, normalize(Vec3{mirrored(side) * 0.55f, 0.15f, -1}), look.plan == Look::Plan::Crab ? 0.36f : 0.46f, 3, static_cast<f32>(side));
        const bool crab = look.plan == Look::Plan::Crab;
        rig.height = crab ? 0.55f : 0.9f, rig.radius = 0.38f, rig.reach = 0.95f, rig.stride = 0.34f, rig.lies = 0.14f;
        middle = 0.24f, around = 0.15f;
        done();
        Layer& skin = coat(0.0145f);
        if (crab) skin.egg(body, {0, 0.03f, -0.02f}, {0.36f, 0.17f, 0.27f});
        else for (u32 i = 0; i < 5; ++i) skin.egg(body, {0, 0.0f, -0.26f + 0.14f * static_cast<f32>(i)}, {0.17f - 0.012f * static_cast<f32>(i), 0.1f, 0.1f}, 0.012f);
        for (u32 side = 0; side < 2; ++side) {
            if (crab) skin.cone(h, {mirrored(side) * 0.07f, 0.05f, 0.08f}, 0.02f, {mirrored(side) * 0.08f, 0.17f, 0.04f}, 0.018f), eye(h, {mirrored(side) * 0.08f, 0.2f, 0.03f}, 0.032f);
            else eye(h, {mirrored(side) * 0.04f, 0.09f, 0.0f}, 0.02f);
            const CreatureRig::Chain& arm = rig.arms[side];
            const f32 big = crab ? 0.135f : 0.1f, m = mirrored(side);
            skin.cone(arm.joints[0], {}, 0.04f, at[arm.joints[1]] - at[arm.joints[0]], 0.036f), skin.cone(arm.joints[1], {}, 0.036f, at[arm.joints[2]] - at[arm.joints[1]], 0.045f);
            skin.egg(arm.joints[2], {0, 0, -big * 0.5f}, {big * 0.7f, big * 0.55f, big});
            skin.cone(arm.joints[2], {m * big * 0.4f, 0, -big * 1.0f}, big * 0.34f, {m * big * 0.05f, 0, -big * 2.3f}, 0.012f), skin.cone(arm.joints[2], {-m * big * 0.4f, 0, -big * 1.0f}, big * 0.26f, {-m * big * 0.15f, 0, -big * 2.1f}, 0.01f);
        }
        if (!crab) {
            const CreatureRig::Chain& c = rig.tails[0];
            for (u32 i = 0; i + 1 < c.joints.size(); ++i) skin.cone(c.joints[i], {0, 0, 0.02f}, 0.075f - 0.007f * static_cast<f32>(i), (at[c.joints[i + 1]] - at[c.joints[i]]) * 0.8f, 0.055f - 0.006f * static_cast<f32>(i), 0.01f);
            skin.egg(c.joints.back(), {0, 0, 0.05f}, {0.06f, 0.055f, 0.08f});
            Layer& sting = layer(CreaturePart::Claws, 0.0075f);
            sting.cone(c.joints.back(), {0, 0.01f, 0.1f}, 0.028f, {0, 0.07f, 0.22f}, 0.004f), sting.rigid = static_cast<i32>(c.joints.back());
        } else rig.tails.clear();
        growLegs(CreaturePart::Coat, 0.025f, 0.0105f);
        if (look.spines) {
            Layer& s = layer(CreaturePart::Horns, 0.01f);
            for (u32 i = 0; i < 10; ++i) s.cone(body, {(static_cast<f32>(i % 5) - 2.0f) * 0.12f, 0.15f, -0.08f + 0.16f * static_cast<f32>(i / 5)}, 0.025f, {(static_cast<f32>(i % 5) - 2.0f) * 0.15f, 0.28f, -0.06f + 0.16f * static_cast<f32>(i / 5)}, 0.004f);
        }
    }

    void insect() {
        CreatureRig& rig = kit.rig;
        const bool hornet = look.form == Look::Form::Hornet, beetle = look.form == Look::Form::Beetle, mantis = look.form == Look::Form::Mantis;
        const f32 y = mantis ? 0.5f : 0.33f;
        const u32 body = joint(-1, {0, y, 0});
        CreatureRig::Neck& n = neck(body, {0, y + (mantis ? 0.2f : 0.02f), -0.18f}, normalize(Vec3{0, mantis ? 1.0f : 0.2f, -0.6f}), mantis ? 0.36f : 0.16f, 1);
        n.mouth = {0, -0.03f, -0.14f};
        const u32 h = n.joints.back();
        chain(rig.tails, body, {0, y + 0.02f, 0.13f}, {0, 0.05f, 1}, 0.4f, 3);
        legsAround(body, 3, -0.12f, 0.14f, 0.07f, y, 0.42f, 0.22f, 1.7f);
        if (hornet || look.wings) wingsOf(body, {0.05f, y + 0.12f, 0.0f}, 0.72f);
        if (mantis) for (u32 side = 0; side < 2; ++side) chain(rig.arms, body, {mirrored(side) * 0.1f, y + 0.25f, -0.24f}, normalize(Vec3{mirrored(side) * 0.2f, 0.3f, -1}), 0.5f, 3, static_cast<f32>(side));
        rig.height = mantis ? 1.05f : 0.6f, rig.radius = 0.32f, rig.reach = 0.8f, rig.stride = 0.36f, rig.lies = 0.15f, rig.hover = hornet ? 0.75f : 0.0f;
        middle = y, around = 0.14f;
        done();
        Layer& skin = coat(0.013f);
        skin.egg(body, {}, {0.12f, 0.115f, 0.17f}), skin.egg(h, {}, {0.105f, 0.09f, 0.1f}, 0.02f);
        if (mantis) skin.cone(body, {0, 0.03f, -0.08f}, 0.08f, at[h] - at[body], 0.045f, 0.04f);
        const u32 a = rig.tails[0].joints[0];
        if (beetle) {
            Layer& shell = layer(look.shell ? CreaturePart::Shell : CreaturePart::Coat, 0.0145f);
            shell.egg(body, {0, 0.06f, 0.2f}, {0.25f, 0.2f, 0.34f}), shell.cone(body, {0, 0.27f, -0.1f}, 0.008f, {0, 0.24f, 0.5f}, 0.008f, -0.01f), shell.cut(body, {0, -0.02f, 0}, {0, -1, 0}), shell.rigid = static_cast<i32>(body);
            Layer& horn = layer(CreaturePart::Horns, 0.0095f);
            const Vec3 way[] = {{0, 0.06f, -0.07f}, {0, 0.15f, -0.22f}, {0, 0.27f, -0.27f}};
            horn.curve(h, way, 0.03f, 0.008f), horn.rigid = static_cast<i32>(h);
        } else skin.egg(a, {0, 0, 0.2f}, {0.15f, 0.14f, mantis ? 0.36f : 0.27f}, 0.02f), skin.cone(a, {0, 0, 0.4f}, 0.06f, {0, -0.03f, 0.52f}, 0.01f, 0.03f);
        for (u32 side = 0; side < 2; ++side) eye(h, {mirrored(side) * 0.078f, 0.025f, -0.045f}, 0.036f);
        Layer& more = layer(CreaturePart::Dark, 0.0065f);
        for (u32 side = 0; side < 2; ++side) {
            const f32 m = mirrored(side);
            const Vec3 way[] = {{m * 0.03f, 0.07f, -0.05f}, {m * 0.08f, 0.2f, -0.13f}, {m * 0.13f, 0.22f, -0.27f}};
            more.curve(h, way, 0.009f, 0.005f), more.cone(h, {m * 0.04f, -0.04f, -0.08f}, 0.018f, {m * 0.012f, -0.055f, -0.17f}, 0.005f);
        }
        more.rigid = static_cast<i32>(h);
        growLegs(CreaturePart::Coat, 0.02f, 0.0095f);
        for (const CreatureRig::Chain& arm : rig.arms) {
            skin.cone(arm.joints[0], {}, 0.035f, at[arm.joints[1]] - at[arm.joints[0]], 0.04f), skin.cone(arm.joints[1], {}, 0.036f, at[arm.joints[2]] - at[arm.joints[1]], 0.02f);
            Layer& blade = layer(CreaturePart::Claws, 0.0085f);
            blade.cone(arm.joints[2], {}, 0.02f, {0, -0.27f, -0.09f}, 0.005f);
        }
        if (!rig.wings.empty()) growWings(0.72f, 0.2f, false);
    }

    void centipede() {
        CreatureRig& rig = kit.rig;
        const u32 body = joint(-1, {0, 0.16f, 0});
        CreatureRig::Neck& n = neck(body, {0, 0.16f, -0.12f}, {0, 0.3f, -1}, 0.45f, 3);
        n.mouth = {0, 0, -0.14f};
        chain(rig.tails, body, {0, 0.16f, 0.14f}, {0, 0, 1}, 1.5f, 9);
        rig.height = 0.5f, rig.radius = 0.32f, rig.reach = 0.95f, rig.stride = 0.5f, rig.lies = 0.12f, rig.slithers = true;
        done();
        Layer& skin = coat(0.0145f);
        Layer& legs = layer(CreaturePart::Accent, 0.0095f);
        const auto part = [&](u32 j, f32 r) {
            skin.egg(j, {}, {r, r * 0.72f, 0.11f}, 0.015f);
            for (u32 side = 0; side < 2; ++side) legs.cone(j, {mirrored(side) * r * 0.8f, 0, 0}, 0.018f, {mirrored(side) * (r + 0.13f), 0.04f, 0.02f}, 0.014f, 0.01f), legs.cone(j, {mirrored(side) * (r + 0.13f), 0.04f, 0.02f}, 0.014f, {mirrored(side) * (r + 0.2f), -0.14f, 0.03f}, 0.005f, 0.01f);
        };
        part(body, 0.14f);
        for (u32 i = 0; i + 1 < n.joints.size(); ++i) part(n.joints[i], 0.135f);
        for (u32 i = 0; i < rig.tails[0].joints.size(); ++i) part(rig.tails[0].joints[i], 0.14f - 0.008f * static_cast<f32>(i));
        const u32 h = n.joints.back();
        Layer& face = layer(CreaturePart::Light, 0.012f);
        face.egg(h, {}, {0.12f, 0.085f, 0.12f});
        Layer& jaws = layer(CreaturePart::Claws, 0.0085f);
        for (u32 side = 0; side < 2; ++side) {
            const f32 m = mirrored(side);
            eye(h, {m * 0.065f, 0.045f, -0.07f}, 0.022f);
            const Vec3 way[] = {{m * 0.08f, -0.02f, -0.07f}, {m * 0.12f, -0.03f, -0.17f}, {m * 0.02f, -0.03f, -0.24f}}, feel[] = {{m * 0.04f, 0.05f, -0.09f}, {m * 0.14f, 0.15f, -0.22f}, {m * 0.24f, 0.12f, -0.4f}};
            jaws.curve(h, way, 0.026f, 0.005f), jaws.curve(h, feel, 0.01f, 0.005f);
        }
        jaws.rigid = static_cast<i32>(h);
    }

    void serpent() {
        CreatureRig& rig = kit.rig;
        const bool worm = look.plan == Look::Plan::Worm, slug = look.plan == Look::Plan::Slug;
        const f32 thick = worm ? 0.2f : slug ? 0.24f : 0.13f, y = thick;
        const u32 body = joint(-1, {0, y, 0});
        const u32 count = look.heads;
        for (u32 i = 0; i < count; ++i) {
            const f32 spread = count > 1 ? (static_cast<f32>(i) / static_cast<f32>(count - 1) - 0.5f) * min(0.36f * static_cast<f32>(count), 2.0f) : 0.0f, up = (slug ? 0.35f : 1.05f) + 0.22f * static_cast<f32>(i % 2);
            CreatureRig::Neck& n = neck(body, {sin(spread) * thick * 0.8f, y + thick * 0.2f, -thick * 0.4f}, normalize(Quat::fromAxisAngle({0, 1, 0}, -spread).rotate({0, sin(up), -cos(up)})), worm ? 1.05f : slug ? 0.3f : 0.72f, slug ? 2 : 4);
            n.aside = spread;
            const Vec3 top = at[n.joints.back()];
            if (!worm && !slug) n.jaw = static_cast<i32>(joint(static_cast<i32>(n.joints.back()), top + Vec3{0, -0.05f, -0.02f}));
            n.mouth = {0, 0, -0.22f};
        }
        chain(rig.tails, body, {0, y, 0.1f}, {0, 0, 1}, slug ? 0.7f : 1.9f, slug ? 4 : 10);
        if (look.wings) wingsOf(body, {0.06f, y + 0.25f, 0.0f}, 1.0f);
        rig.height = slug ? 0.65f : worm ? 1.25f : 0.95f, rig.radius = 0.34f, rig.reach = slug ? 0.7f : 0.95f, rig.stride = 0.7f, rig.lies = thick * 0.9f, rig.slithers = true;
        middle = y, around = thick;
        done();
        Layer& skin = coat(clamp(thick * 0.085f, 0.0125f, 0.02f));
        skin.ball(body, {}, thick * 1.05f);
        const CreatureRig::Chain& c = rig.tails[0];
        skin.cone(body, {}, thick * 1.05f, at[c.joints[0]] - at[body], thick * 1.05f, 0.05f);
        for (u32 i = 0; i + 1 < c.joints.size(); ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(c.joints.size() - 1), u = static_cast<f32>(i + 1) / static_cast<f32>(c.joints.size() - 1);
            skin.cone(c.joints[i], {}, thick * (1.05f - 0.9f * t * t), at[c.joints[i + 1]] - at[c.joints[i]], thick * (1.05f - 0.9f * u * u), 0.04f);
        }
        Breed b = breedOf(Look::Head::Lizard);
        b.skull = count > 3 ? 0.085f : 0.11f, b.muzzle = 0.14f, b.wide = b.skull * 0.72f, b.tip = b.skull * 0.42f;
        for (const CreatureRig::Neck& n : rig.necks) {
            const f32 slim = count > 1 ? 0.62f : 0.95f;
            for (u32 i = 0; i + 1 < n.joints.size(); ++i) {
                const f32 t = static_cast<f32>(i) / static_cast<f32>(n.joints.size() - 1);
                skin.cone(n.joints[i], {}, thick * slim * (1.0f - 0.18f * t), at[n.joints[i + 1]] - at[n.joints[i]], thick * slim * (0.94f - 0.18f * t), 0.04f);
            }
            const u32 h = n.joints.back();
            if (!worm && !slug) {
                head(n, b, Look::Head::Lizard, skin);
                continue;
            }
            skin.egg(h, {0, 0, -0.02f}, {thick * 0.95f, thick * 0.92f, thick * 1.05f}, 0.05f);
            if (worm) { // a round mouth full of teeth
                Layer& mouth = layer(CreaturePart::Mouth, 0.014f);
                mouth.egg(h, {0, 0, -thick * 0.85f}, {thick * 0.66f, thick * 0.66f, thick * 0.3f}), mouth.rigid = static_cast<i32>(h);
                Layer& teeth = layer(CreaturePart::Claws, 0.0085f);
                for (u32 i = 0; i < 12; ++i) {
                    const f32 a = kTwoPi * static_cast<f32>(i) / 12.0f;
                    teeth.cone(h, {sin(a) * thick * 0.62f, cos(a) * thick * 0.62f, -thick * 0.95f}, 0.02f, {sin(a) * thick * 0.3f, cos(a) * thick * 0.3f, -thick * 1.35f}, 0.004f, 0.0f);
                }
                teeth.rigid = static_cast<i32>(h);
            } else for (u32 side = 0; side < 2; ++side) {
                const Vec3 end{mirrored(side) * 0.13f, thick * 1.7f, -0.12f};
                skin.cone(h, {mirrored(side) * 0.08f, thick * 0.6f, -0.08f}, 0.03f, end, 0.02f, 0.03f), eye(h, end, 0.034f);
            }
        }
        if (slug && look.shell) {
            Layer& shell = layer(CreaturePart::Shell, 0.017f);
            for (u32 i = 0; i < 22; ++i) {
                const f32 t = static_cast<f32>(i) / 21.0f, a = t * 11.0f, r = 0.27f * (1.0f - 0.82f * t);
                shell.ball(body, {0.13f * t, 0.36f + sin(a) * r, 0.2f + cos(a) * r}, 0.17f * (1.0f - 0.55f * t), 0.015f);
            }
            shell.rigid = static_cast<i32>(body);
        }
        if (look.spines) {
            Layer& s = layer(CreaturePart::Horns, 0.0115f);
            for (u32 i = 0; i + 2 < c.joints.size(); ++i) s.cone(c.joints[i], {0, thick * 0.75f, 0.05f}, 0.03f, {0, thick * 1.65f, 0.12f}, 0.005f);
        }
        if (look.wings) growWings(1.0f, 0.55f, false);
    }

    void kraken() {
        CreatureRig& rig = kit.rig;
        const bool jelly = look.plan == Look::Plan::Jelly;
        const f32 y = jelly ? 0.7f : 0.42f;
        const u32 body = joint(-1, {0, y, 0});
        CreatureRig::Neck& n = neck(body, {0, y + 0.1f, -0.05f}, {0, 1, 0.15f}, 0.36f, 1);
        n.mouth = {0, -0.3f, -0.4f};
        const u32 h = n.joints.back(), count = 8;
        for (u32 i = 0; i < count; ++i) {
            const f32 a = kTwoPi * (static_cast<f32>(i) + 0.5f) / static_cast<f32>(count);
            if (jelly) chain(rig.arms, body, {sin(a) * 0.2f, y - 0.08f, cos(a) * 0.2f}, normalize(Vec3{sin(a) * 0.15f, -1, cos(a) * 0.15f}), 0.6f, 4, static_cast<f32>(i) * 0.8f);
            else chain(rig.arms, body, {sin(a) * 0.24f, y - 0.16f, cos(a) * 0.24f}, normalize(Vec3{sin(a), -0.05f, cos(a)}), 1.05f, 6, static_cast<f32>(i) * 0.8f, 0.12f);
        }
        rig.height = jelly ? 1.1f : 1.25f, rig.radius = 0.45f, rig.reach = 1.25f, rig.stride = 0.6f, rig.lies = 0.3f, rig.hover = jelly ? 0.35f : 0.0f, rig.upright = true;
        middle = y, around = 0.3f;
        done();
        Layer& skin = coat(0.018f);
        if (jelly) skin.egg(body, {0, 0.1f, 0}, {0.36f, 0.3f, 0.36f}), skin.egg(body, {0, -0.16f, 0}, {0.3f, 0.2f, 0.3f}, -0.03f);
        else skin.egg(body, {}, {0.3f, 0.27f, 0.3f}), skin.egg(h, {0, 0.1f, 0.06f}, {0.27f, 0.4f, 0.32f}, 0.08f);
        for (const CreatureRig::Chain& arm : rig.arms) {
            const f32 thick = jelly ? 0.025f : 0.095f;
            for (u32 i = 0; i + 1 < arm.joints.size(); ++i) {
                const f32 t = static_cast<f32>(i) / static_cast<f32>(arm.joints.size() - 1), u = static_cast<f32>(i + 1) / static_cast<f32>(arm.joints.size() - 1);
                skin.cone(arm.joints[i], {}, thick * (1.0f - 0.8f * t), at[arm.joints[i + 1]] - at[arm.joints[i]], thick * (1.0f - 0.8f * u), jelly ? 0.01f : 0.03f);
            }
        }
        for (u32 side = 0; side < 2; ++side) eye(jelly ? body : h, {mirrored(side) * (jelly ? 0.12f : 0.17f), jelly ? 0.1f : -0.16f, jelly ? -0.34f : -0.22f}, jelly ? 0.035f : 0.062f);
        if (!jelly) {
            Layer& beak = layer(CreaturePart::Dark, 0.012f);
            beak.cone(body, {0, -0.02f, -0.27f}, 0.06f, {0, -0.09f, -0.38f}, 0.01f), beak.rigid = static_cast<i32>(body);
        }
    }

    void bloom() {
        CreatureRig& rig = kit.rig;
        const u32 body = joint(-1, {0, 0.15f, 0});
        CreatureRig::Neck& n = neck(body, {0, 0.18f, 0}, normalize(Vec3{0, 1, -0.12f}), 0.85f, 4);
        n.jaw = static_cast<i32>(joint(static_cast<i32>(n.joints.back()), at[n.joints.back()] + Vec3{0, -0.03f, -0.02f}));
        n.mouth = {0, 0, -0.25f};
        const u32 h = n.joints.back();
        for (u32 i = 0; i < 6; ++i) chain(rig.arms, body, {sin(static_cast<f32>(i) * 1.047f) * 0.1f, 0.13f, cos(static_cast<f32>(i) * 1.047f) * 0.1f}, normalize(Vec3{sin(static_cast<f32>(i) * 1.047f), 0.35f, cos(static_cast<f32>(i) * 1.047f)}), 0.6f, 4, static_cast<f32>(i), 0.2f);
        rig.height = 1.35f, rig.radius = 0.35f, rig.reach = 1.0f, rig.stride = 0.4f, rig.lies = 0.2f;
        done();
        Layer& stem = layer(CreaturePart::Accent, 0.013f);
        stem.egg(body, {0, -0.04f, 0}, {0.2f, 0.13f, 0.2f});
        for (u32 i = 0; i + 1 < n.joints.size(); ++i) stem.cone(n.joints[i], {}, 0.062f, at[n.joints[i + 1]] - at[n.joints[i]], 0.055f, 0.02f);
        for (const CreatureRig::Chain& leaf : rig.arms) {
            for (u32 i = 0; i + 1 < leaf.joints.size(); ++i) stem.egg(leaf.joints[i], (at[leaf.joints[i + 1]] - at[leaf.joints[i]]) * 0.5f, {0.09f - 0.02f * static_cast<f32>(i), 0.02f, 0.16f}, 0.03f, Quat::fromTo({0, 0, 1}, normalize(at[leaf.joints[i + 1]] - at[leaf.joints[i]])));
        }
        Layer& petals = coat(0.0135f);
        petals.egg(h, {0, 0.05f, -0.06f}, {0.2f, 0.12f, 0.23f}), petals.egg(static_cast<u32>(n.jaw), {0, -0.03f, -0.06f}, {0.18f, 0.09f, 0.21f}, 0.0f);
        for (u32 i = 0; i < 9; ++i) {
            const f32 a = kTwoPi * static_cast<f32>(i) / 9.0f;
            petals.egg(h, {sin(a) * 0.24f, cos(a) * 0.24f, 0.09f}, {0.09f, 0.15f, 0.024f}, 0.02f, Quat::fromAxisAngle({0, 0, 1}, -a));
        }
        Layer& teeth = layer(CreaturePart::Claws, 0.0075f);
        for (u32 i = 0; i < 9; ++i) {
            const f32 a = -1.2f + 0.3f * static_cast<f32>(i);
            teeth.cone(h, {sin(a) * 0.16f, 0.0f, -0.06f - cos(a) * 0.18f}, 0.015f, {sin(a) * 0.15f, -0.075f, -0.06f - cos(a) * 0.17f}, 0.004f);
        }
        teeth.rigid = static_cast<i32>(h);
        for (u32 side = 0; side < 2; ++side) eye(h, {mirrored(side) * 0.09f, 0.13f, -0.16f}, 0.03f);
    }

    void bird() {
        CreatureRig& rig = kit.rig;
        const bool bat = look.form == Look::Form::Bat;
        const f32 y = 0.42f;
        const u32 body = joint(-1, {0, y, 0});
        Breed b = breedOf(look.head == Look::Head::Owl ? Look::Head::Owl : bat ? Look::Head::Fox : look.head == Look::Head::Lion || look.head == Look::Head::Man ? look.head : Look::Head::Eagle);
        b.skull = look.head == Look::Head::Owl ? 0.13f : 0.092f, b.muzzle *= 0.8f, b.wide *= 0.75f;
        for (u32 i = 0; i < look.heads; ++i) {
            const f32 spread = look.heads > 1 ? (static_cast<f32>(i) / static_cast<f32>(look.heads - 1) - 0.5f) * 1.3f : 0.0f;
            CreatureRig::Neck& n = neck(body, {sin(spread) * 0.07f, y + 0.08f, -0.17f}, normalize(Vec3{sin(spread), 0.9f, -0.75f}), look.longNeck ? 0.42f : 0.16f, 2);
            n.aside = spread, n.mouth = {0, -0.03f, -0.2f};
            if (bat) n.jaw = static_cast<i32>(joint(static_cast<i32>(n.joints.back()), at[n.joints.back()] + Vec3{0, -0.03f, -0.01f}));
        }
        for (u32 side = 0; side < 2; ++side) leg(body, {mirrored(side) * 0.08f, y - 0.06f, 0.03f}, {mirrored(side) * 0.09f, 0.02f, 0.0f}, {mirrored(side) * 0.085f, y * 0.5f, 0.08f}, 0.5f * static_cast<f32>(side), false, mirrored(side), 0.09f);
        chain(rig.tails, body, {0, y + 0.02f, 0.22f}, {0, -0.15f, 1}, look.tail == Look::Tail::Serpent ? 0.8f : 0.24f, look.tail == Look::Tail::Serpent ? 6 : 2);
        const bool walks = !look.flies;
        wingsOf(body, {0.08f, y + 0.08f, -0.06f}, walks ? 0.55f : 1.0f);
        if (look.tucks) for (CreatureRig::Wing& wing : rig.wings) wing.tucked = static_cast<i32>(joint(static_cast<i32>(body), at[wing.inner]));
        rig.height = walks ? 0.85f : 0.8f, rig.radius = 0.3f, rig.reach = 0.6f, rig.stride = 0.42f, rig.lies = 0.14f, rig.hover = walks ? 0.0f : 0.7f;
        middle = y, around = 0.15f;
        done();
        Layer& skin = coat(0.0125f);
        skin.egg(body, {0, 0, -0.02f}, {0.14f, 0.145f, 0.24f}), skin.egg(body, {0, 0.03f, -0.12f}, {0.13f, 0.14f, 0.13f}, 0.05f);
        for (const CreatureRig::Neck& n : rig.necks) {
            for (u32 i = 0; i + 1 < n.joints.size(); ++i) skin.cone(n.joints[i], {}, 0.085f - 0.015f * static_cast<f32>(i), at[n.joints[i + 1]] - at[n.joints[i]], 0.07f - 0.01f * static_cast<f32>(i), 0.04f);
            head(n, b, bat ? Look::Head::Fox : look.head == Look::Head::Owl || look.head == Look::Head::Lion || look.head == Look::Head::Man ? look.head : Look::Head::Eagle, skin);
        }
        Layer& legs = layer(CreaturePart::Claws, 0.0085f);
        for (const CreatureRig::Leg& l : rig.legs) {
            skin.cone(l.hip, {}, 0.06f, (at[l.knee] - at[l.hip]) * 0.8f, 0.03f, 0.03f);
            legs.cone(l.hip, (at[l.knee] - at[l.hip]) * 0.5f, 0.02f, at[l.knee] - at[l.hip], 0.018f), legs.cone(l.knee, {}, 0.018f, at[l.foot] - at[l.knee], 0.015f, 0.005f);
            for (u32 i = 0; i < 4; ++i) {
                const f32 a = i == 3 ? kPi : (static_cast<f32>(i) - 1.0f) * 0.55f;
                legs.cone(l.foot, {}, 0.015f, {sin(a) * 0.09f, -0.012f, -cos(a) * 0.09f}, 0.005f, 0.006f);
            }
        }
        const CreatureRig::Chain& t = rig.tails[0];
        if (look.tail == Look::Tail::Serpent) tail(t, 0.1f, skin);
        else if (!bat) for (u32 i = 0; i < 5; ++i) skin.egg(t.joints[0], {(static_cast<f32>(i) - 2.0f) * 0.045f, 0.0f, 0.14f}, {0.036f, 0.018f, 0.19f}, 0.012f, Quat::fromAxisAngle({0, 1, 0}, (static_cast<f32>(i) - 2.0f) * 0.16f));
        growWings(walks ? 0.55f : 1.0f, 0.34f, !bat, look.wings ? CreaturePart::Wings : CreaturePart::Coat);
    }

    void swarm() {
        CreatureRig& rig = kit.rig;
        const u32 body = joint(-1, {0, 0.02f, 0});
        const Look::Form f = look.form;
        const bool air = f == Look::Form::Bat || f == Look::Form::Bug || f == Look::Form::Crow || f == Look::Form::Firefly || f == Look::Form::Fish;
        const u32 count = f == Look::Form::Firefly || f == Look::Form::Bug ? 16 : 9;
        for (u32 i = 0; i < count; ++i) {
            const f32 a = static_cast<f32>(i) * 2.4f, r = 0.16f + 0.4f * sqrt(static_cast<f32>(i) / static_cast<f32>(count));
            rig.bits.push(joint(static_cast<i32>(body), {sin(a) * r, air ? 0.45f + 0.75f * modulo(static_cast<f32>(i) * 0.618f, 1.0f) : 0.07f, cos(a) * r}));
        }
        rig.height = air ? 1.3f : 0.4f, rig.radius = 0.4f, rig.reach = 0.7f, rig.stride = 0.3f, rig.lies = 0.05f, rig.upright = true;
        done();
        const f32 s = f == Look::Form::Firefly || f == Look::Form::Bug ? 0.4f : f == Look::Form::Crow || f == Look::Form::Bat ? 1.0f : 0.85f;
        Layer& skin = layer(look.glows || f == Look::Form::Firefly ? CreaturePart::Glow : CreaturePart::Coat, 0.0115f * max(s, 0.6f));
        for (const u32 j : rig.bits) {
            const auto ball = [&](Vec3 p, Vec3 r) { skin.egg(j, p * s, r * s, 0.015f); };
            ball({}, {0.05f, 0.045f, 0.1f}), ball({0, 0.015f, -0.11f}, {0.036f, 0.034f, 0.045f});
            if (f == Look::Form::Rat || f == Look::Form::Weasel) skin.cone(j, Vec3{0, 0, 0.09f} * s, 0.014f * s, Vec3{0.03f, 0.0f, 0.26f} * s, 0.007f * s), ball({0, 0.0f, 0.02f}, {0.058f, 0.055f, 0.08f});
            if (f == Look::Form::Snake) skin.cone(j, Vec3{0, 0, 0.08f} * s, 0.034f * s, Vec3{0.08f, -0.01f, 0.24f} * s, 0.026f * s), skin.cone(j, Vec3{0.08f, -0.01f, 0.24f} * s, 0.026f * s, Vec3{-0.02f, -0.01f, 0.42f} * s, 0.01f * s);
            if (f == Look::Form::Fish) ball({0, 0, 0.15f}, {0.014f, 0.055f, 0.045f});
            if (f == Look::Form::Bat || f == Look::Form::Crow || f == Look::Form::Bug) for (u32 side = 0; side < 2; ++side) skin.egg(j, Vec3{mirrored(side) * 0.13f, 0.03f, 0.0f} * s, Vec3{0.12f, 0.016f, 0.06f} * s, 0.01f, Quat::fromAxisAngle({0, 0, 1}, mirrored(side) * 0.3f));
        }
    }

    void floater() {
        CreatureRig& rig = kit.rig;
        const Look::Form f = look.form;
        const f32 y = 0.55f;
        const u32 body = joint(-1, {0, y, 0});
        for (u32 i = 0; i < 5; ++i) chain(rig.arms, body, {sin(static_cast<f32>(i) * 1.257f) * 0.16f, y + (f == Look::Form::Flame ? 0.05f : -0.1f), cos(static_cast<f32>(i) * 1.257f) * 0.16f}, {0, f == Look::Form::Flame ? 1.0f : -1.0f, 0}, f == Look::Form::Cloud ? 0.15f : 0.42f, 3, static_cast<f32>(i));
        rig.height = 1.15f, rig.radius = 0.36f, rig.reach = 0.7f, rig.stride = 0.6f, rig.lies = 0.2f, rig.hover = f == Look::Form::Wave ? 0.0f : 0.4f, rig.upright = true;
        done();
        const CreaturePart part = look.glows || f == Look::Form::Wisp || f == Look::Form::Flame ? CreaturePart::Glow : CreaturePart::Coat;
        Layer& skin = layer(part, 0.0165f);
        if (f == Look::Form::Cloud) for (u32 i = 0; i < 11; ++i) skin.ball(body, {sin(static_cast<f32>(i) * 2.4f) * 0.25f, 0.1f * sin(static_cast<f32>(i) * 1.7f), cos(static_cast<f32>(i) * 2.4f) * 0.2f}, 0.17f, 0.05f);
        else if (f == Look::Form::Wave) skin.egg(body, {0, -0.25f, 0}, {0.42f, 0.32f, 0.36f}), skin.cone(body, {0, 0, 0}, 0.26f, {0, 0.32f, -0.14f}, 0.12f, 0.1f), skin.cone(body, {0, 0.32f, -0.14f}, 0.12f, {0, 0.26f, -0.34f}, 0.05f, 0.06f);
        else if (f == Look::Form::Bell) skin.egg(body, {0, 0.05f, 0}, {0.26f, 0.3f, 0.26f}), skin.cone(body, {0, -0.05f, 0}, 0.25f, {0, -0.2f, 0}, 0.31f, 0.05f);
        else skin.ball(body, {}, f == Look::Form::Flame ? 0.24f : 0.21f);
        for (const CreatureRig::Chain& arm : rig.arms) {
            for (u32 i = 0; i + 1 < arm.joints.size(); ++i) skin.cone(arm.joints[i], {}, 0.1f - 0.042f * static_cast<f32>(i), at[arm.joints[i + 1]] - at[arm.joints[i]], 0.06f - 0.042f * static_cast<f32>(i), 0.05f);
        }
        for (u32 side = 0; side < 2; ++side) eye(body, {mirrored(side) * 0.085f, 0.06f, f == Look::Form::Wave ? -0.28f : f == Look::Form::Cloud ? -0.36f : f == Look::Form::Bell ? -0.24f : -0.2f}, 0.038f);
    }

    void spook() {
        CreatureRig& rig = kit.rig;
        const f32 y = 1.0f;
        const u32 body = joint(-1, {0, y, 0});
        for (u32 i = 0; i < 7; ++i) {
            const f32 a = kTwoPi * static_cast<f32>(i) / 7.0f;
            chain(rig.tails, body, {sin(a) * 0.14f, y - 0.2f, cos(a) * 0.12f}, normalize(Vec3{sin(a) * 0.22f, -1, cos(a) * 0.22f}), 0.72f, 4, static_cast<f32>(i));
        }
        for (u32 side = 0; side < 2; ++side) chain(rig.arms, body, {mirrored(side) * 0.17f, y + 0.12f, -0.03f}, normalize(Vec3{mirrored(side) * 0.55f, -0.35f, -0.7f}), 0.52f, 3, static_cast<f32>(side));
        CreatureRig::Neck& n = neck(body, {0, y + 0.2f, 0}, {0, 1, 0}, 0.16f, 1);
        n.mouth = {0, 0, -0.14f};
        const u32 h = n.joints.back();
        rig.height = 1.55f, rig.radius = 0.32f, rig.reach = 0.8f, rig.stride = 0.9f, rig.lies = 0.2f, rig.hover = 0.12f, rig.upright = true;
        done();
        Layer& cloth = coat(0.015f);
        if (look.form != Look::Form::Head) {
            cloth.egg(body, {0, 0.03f, 0}, {0.2f, 0.27f, 0.14f});
            for (const CreatureRig::Chain& t : rig.tails) for (u32 i = 0; i + 1 < t.joints.size(); ++i) cloth.cone(t.joints[i], {}, 0.12f - 0.026f * static_cast<f32>(i), at[t.joints[i + 1]] - at[t.joints[i]], 0.094f - 0.026f * static_cast<f32>(i), 0.06f);
            for (const CreatureRig::Chain& a : rig.arms) {
                for (u32 i = 0; i + 1 < a.joints.size(); ++i) cloth.cone(a.joints[i], {}, 0.055f + 0.012f * static_cast<f32>(i), at[a.joints[i + 1]] - at[a.joints[i]], 0.066f + 0.02f * static_cast<f32>(i), 0.03f);
                Layer& hand = layer(CreaturePart::Light, 0.0085f);
                for (u32 i = 0; i < 4; ++i) hand.cone(a.joints.back(), {}, 0.022f, {(static_cast<f32>(i) - 1.5f) * 0.035f, -0.03f, -0.16f}, 0.007f, 0.012f);
            }
        } else rig.arms.clear(), rig.tails.clear();
        if (look.form == Look::Form::Umbrella || look.form == Look::Form::Monk) { // a wide hat
            Layer& hat = layer(CreaturePart::Accent, 0.013f);
            hat.cone(h, {0, 0.08f, 0}, 0.2f, {0, 0.26f, 0}, 0.02f, 0.03f), hat.cut(h, {0, 0.06f, 0}, {0, -1, 0});
            for (u32 i = 0; i < 14; ++i) {
                const f32 a = kTwoPi * static_cast<f32>(i) / 14.0f, c = a + kTwoPi / 14.0f;
                hat.cone(h, {sin(a) * 0.21f, 0.09f, cos(a) * 0.21f}, 0.02f, {sin(c) * 0.21f, 0.09f, cos(c) * 0.21f}, 0.02f, 0.02f);
            }
            hat.rigid = static_cast<i32>(h);
        }
        if (look.form == Look::Form::Lantern) {
            Layer& lamp = layer(CreaturePart::Glow, 0.0125f);
            lamp.egg(h, {}, {0.16f, 0.2f, 0.16f}), lamp.rigid = static_cast<i32>(h);
        } else {
            Layer& face = layer(look.light ? CreaturePart::Light : CreaturePart::Coat, 0.0105f);
            face.egg(h, {0, 0, 0}, {0.112f, 0.14f, 0.122f}), face.egg(h, {0, -0.055f, -0.115f}, {0.034f, 0.046f, 0.03f}, -0.01f), face.rigid = static_cast<i32>(h);
        }
        if (look.mane) {
            Layer& hair = layer(CreaturePart::Mane, 0.013f);
            hair.egg(h, {0, 0.04f, 0.03f}, {0.128f, 0.14f, 0.12f});
            for (u32 i = 0; i < 8; ++i) hair.cone(h, {(static_cast<f32>(i) - 3.5f) * 0.032f, 0.02f, 0.07f}, 0.04f, {(static_cast<f32>(i) - 3.5f) * 0.05f, -0.42f - 0.05f * static_cast<f32>(i % 3), 0.13f}, 0.014f, 0.02f);
            hair.egg(h, {0, -0.02f, -0.13f}, {0.095f, 0.13f, 0.075f}, -0.01f), hair.rigid = static_cast<i32>(h);
        }
        for (u32 side = 0; side < 2; ++side) eye(h, {mirrored(side) * 0.045f, 0.025f, look.form == Look::Form::Lantern ? -0.15f : -0.108f}, 0.021f);
    }

    void fish() {
        CreatureRig& rig = kit.rig;
        const Look::Form f = look.form;
        const f32 y = 0.5f, fat = f == Look::Form::Whale ? 0.34f : f == Look::Form::Angler ? 0.32f : f == Look::Form::Ray ? 0.2f : 0.2f, half = f == Look::Form::Ray ? 0.45f : 0.62f;
        const u32 body = joint(-1, {0, y, 0});
        CreatureRig::Neck& n = neck(body, {0, y, -half * 0.6f}, {0, 0, -1}, half * 0.3f, 1);
        n.jaw = static_cast<i32>(joint(static_cast<i32>(n.joints.back()), at[n.joints.back()] + Vec3{0, -fat * 0.3f, 0}));
        n.mouth = {0, -0.05f, -half * 0.4f};
        chain(rig.tails, body, {0, y, half * 0.35f}, {0, 0, 1}, half * 1.0f, 4);
        wingsOf(body, {fat * 0.7f, y - fat * 0.25f, -half * 0.2f}, f == Look::Form::Ray ? 0.75f : 0.36f);
        rig.height = 1.0f, rig.radius = 0.38f, rig.reach = half * 1.35f, rig.stride = 0.8f, rig.lies = fat * 0.8f, rig.hover = 0.25f;
        middle = y, around = fat;
        done();
        Layer& skin = coat(0.0165f);
        const u32 h = n.joints.back(), j = static_cast<u32>(n.jaw);
        skin.egg(body, {0, 0, 0}, {fat, f == Look::Form::Ray ? fat * 0.5f : fat * 1.1f, half * 0.8f}), skin.egg(h, {0, 0.01f, 0.02f}, {fat * 0.85f, fat * (f == Look::Form::Ray ? 0.45f : 0.85f), half * 0.45f}, 0.08f), skin.egg(j, {0, -0.01f, -half * 0.06f}, {fat * 0.6f, fat * 0.2f, half * 0.34f}, 0.015f);
        const CreatureRig::Chain& t = rig.tails[0];
        for (u32 i = 0; i + 1 < t.joints.size(); ++i) skin.cone(t.joints[i], {}, fat * (0.78f - 0.22f * static_cast<f32>(i)), at[t.joints[i + 1]] - at[t.joints[i]], fat * (0.56f - 0.2f * static_cast<f32>(i)), 0.05f);
        const bool level = f == Look::Form::Whale || f == Look::Form::Dolphin;
        for (u32 side = 0; side < 2; ++side) {
            const f32 m = mirrored(side);
            skin.egg(t.joints.back(), level ? Vec3{m * 0.14f, 0, 0.12f} : Vec3{0, m * 0.14f, 0.12f}, level ? Vec3{0.15f, 0.022f, 0.08f} : Vec3{0.022f, 0.17f, 0.075f}, 0.02f, Quat::fromAxisAngle(level ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, level ? -m * 0.5f : m * 0.6f));
            eye(h, {m * fat * 0.62f, fat * 0.3f, -half * 0.22f}, f == Look::Form::Angler ? 0.05f : 0.03f);
        }
        if (f != Look::Form::Ray && f != Look::Form::Whale) skin.cone(body, {0, fat * 0.9f, -0.02f}, 0.07f, {0, fat * 1.95f, 0.16f}, 0.018f, 0.04f);
        Layer& teeth = layer(CreaturePart::Claws, 0.0085f);
        for (u32 i = 0; i < 9; ++i) {
            const f32 a = -1.1f + 0.275f * static_cast<f32>(i);
            teeth.cone(h, {sin(a) * fat * 0.55f, -fat * 0.12f, -cos(a) * half * 0.36f}, 0.016f, {sin(a) * fat * 0.52f, -fat * 0.12f - 0.06f, -cos(a) * half * 0.35f}, 0.004f);
        }
        teeth.rigid = static_cast<i32>(h);
        if (f == Look::Form::Angler) {
            const Vec3 way[] = {{0, fat * 0.8f, -0.05f}, {0, fat * 1.7f, -0.2f}, {0, fat * 1.5f, -0.42f}};
            skin.curve(h, way, 0.02f, 0.012f);
            Layer& lamp = layer(CreaturePart::Glow, 0.012f);
            lamp.ball(h, way[2], 0.05f), lamp.rigid = static_cast<i32>(h);
        }
        growWings(f == Look::Form::Ray ? 0.75f : 0.36f, f == Look::Form::Ray ? 0.55f : 0.2f, false, look.wings ? CreaturePart::Wings : CreaturePart::Coat);
    }

    void mound() {
        CreatureRig& rig = kit.rig;
        const u32 body = joint(-1, {0, 0.35f, 0});
        CreatureRig::Neck& n = neck(body, {0, 0.6f, -0.1f}, {0, 1, 0}, 0.25f, 1);
        n.mouth = {0, 0.0f, -0.3f};
        for (u32 side = 0; side < 2; ++side) chain(rig.arms, body, {mirrored(side) * 0.36f, 0.5f, -0.1f}, normalize(Vec3{mirrored(side) * 0.75f, -0.1f, -0.7f}), 0.7f, 4, static_cast<f32>(side));
        rig.height = 1.15f, rig.radius = 0.5f, rig.reach = 1.0f, rig.stride = 0.5f, rig.lies = 0.2f, rig.upright = true;
        done();
        const u32 h = n.joints.back();
        Layer& skin = coat(0.021f);
        skin.egg(body, {0, -0.15f, 0}, {0.55f, 0.32f, 0.52f}), skin.egg(body, {0, 0.18f, 0}, {0.42f, 0.42f, 0.4f}, 0.1f), skin.egg(h, {}, {0.27f, 0.24f, 0.25f}, 0.12f);
        for (u32 i = 0; i < 12; ++i) skin.ball(body, {sin(static_cast<f32>(i) * 2.4f) * 0.47f, -0.2f + 0.045f * static_cast<f32>(i), cos(static_cast<f32>(i) * 2.4f) * 0.42f}, 0.12f, 0.06f);
        for (const CreatureRig::Chain& a : rig.arms) for (u32 i = 0; i + 1 < a.joints.size(); ++i) skin.cone(a.joints[i], {}, 0.13f - 0.012f * static_cast<f32>(i), at[a.joints[i + 1]] - at[a.joints[i]], 0.12f, 0.05f);
        skin.egg(h, {0, -0.11f, -0.24f}, {0.13f, 0.055f, 0.08f}, -0.02f);
        for (u32 side = 0; side < 2; ++side) eye(h, {mirrored(side) * 0.1f, 0.05f, -0.225f}, 0.036f);
    }

    void tree() {
        CreatureRig& rig = kit.rig;
        const u32 body = joint(-1, {0, 0.95f, 0});
        CreatureRig::Neck& n = neck(body, {0, 1.15f, 0}, {0, 1, 0}, 0.4f, 1);
        n.mouth = {0, 0, -0.25f};
        for (u32 side = 0; side < 2; ++side) {
            const f32 m = mirrored(side);
            chain(rig.arms, body, {m * 0.22f, 1.4f, 0}, normalize(Vec3{m, -0.35f, -0.45f}), 0.95f, 4, static_cast<f32>(side));
            leg(body, {m * 0.15f, 0.8f, 0}, {m * 0.2f, 0.06f, 0}, {m * 0.2f, 0.45f, -0.07f}, 0.5f * static_cast<f32>(side), false, m, 0.14f);
        }
        rig.height = 2.1f, rig.radius = 0.4f, rig.reach = 1.2f, rig.stride = 0.75f, rig.lies = 0.3f;
        done();
        const u32 h = n.joints.back();
        Layer& bark = layer(CreaturePart::Coat, 0.0185f);
        bark.cone(body, {0, -0.2f, 0}, 0.21f, {0, 0.45f, 0}, 0.23f), bark.cone(body, {0, 0.4f, 0}, 0.23f, at[h] - at[body] + Vec3{0, 0.12f, 0}, 0.2f, 0.05f);
        for (u32 i = 0; i < 9; ++i) { // grooves
            const f32 a = kTwoPi * static_cast<f32>(i) / 9.0f;
            bark.cone(body, {sin(a) * 0.25f, -0.25f, cos(a) * 0.25f}, 0.028f, {sin(a + 0.3f) * 0.26f, 0.5f, cos(a + 0.3f) * 0.26f}, 0.022f, -0.015f);
        }
        for (const CreatureRig::Leg& l : rig.legs) {
            bark.cone(l.hip, {}, 0.14f, at[l.knee] - at[l.hip], 0.105f, 0.06f), bark.cone(l.knee, {}, 0.105f, at[l.foot] - at[l.knee], 0.11f, 0.04f);
            for (u32 i = 0; i < 5; ++i) bark.cone(l.foot, {}, 0.07f, {sin(static_cast<f32>(i) * 1.257f) * 0.24f, -0.04f, cos(static_cast<f32>(i) * 1.257f) * 0.24f}, 0.02f, 0.03f);
        }
        for (const CreatureRig::Chain& a : rig.arms) {
            for (u32 i = 0; i + 1 < a.joints.size(); ++i) bark.cone(a.joints[i], {}, 0.085f - 0.014f * static_cast<f32>(i), at[a.joints[i + 1]] - at[a.joints[i]], 0.075f - 0.014f * static_cast<f32>(i), 0.03f);
            for (u32 i = 0; i < 4; ++i) bark.cone(a.joints.back(), {}, 0.03f, {(static_cast<f32>(i) - 1.5f) * 0.08f, -0.12f, -0.16f}, 0.007f, 0.015f);
        }
        bark.egg(h, {0, -0.09f, -0.21f}, {0.1f, 0.05f, 0.09f}, -0.015f), bark.cone(h, {0, 0.04f, -0.19f}, 0.03f, {0, -0.03f, -0.29f}, 0.02f, 0.03f);
        for (u32 side = 0; side < 2; ++side) eye(h, {mirrored(side) * 0.085f, 0.06f, -0.185f}, 0.033f);
        Layer& leaves = layer(CreaturePart::Light, 0.024f);
        for (u32 i = 0; i < 16; ++i) {
            const f32 a = static_cast<f32>(i) * 2.4f, r = 0.36f * sqrt(static_cast<f32>(i) / 16.0f);
            leaves.ball(h, {sin(a) * r, 0.36f - r * 0.35f + 0.05f * static_cast<f32>(i % 3), cos(a) * r}, 0.16f, 0.03f);
        }
        leaves.rigid = static_cast<i32>(h);
    }
};

} // namespace

namespace {
void breed(const CreatureLook& look, CreatureKit& kit, bool grows) {
    kit.look = look;
    kit.skeleton = {};
    kit.rig = {};
    Breeder breeder{look, kit, {}, {}};
    switch (look.plan) {
    case Look::Plan::Beast: breeder.beast(); break;
    case Look::Plan::Spider: breeder.spider(); break;
    case Look::Plan::Floater: breeder.floater(); break;
    case Look::Plan::Swarm: breeder.swarm(); break;
    case Look::Plan::Serpent:
    case Look::Plan::Worm:
    case Look::Plan::Slug: breeder.serpent(); break;
    case Look::Plan::Kraken:
    case Look::Plan::Jelly: breeder.kraken(); break;
    case Look::Plan::Bloom: breeder.bloom(); break;
    case Look::Plan::Bird: breeder.bird(); break;
    case Look::Plan::Mound: breeder.mound(); break;
    case Look::Plan::Tree: breeder.tree(); break;
    case Look::Plan::Scorpion:
    case Look::Plan::Crab: breeder.scorpion(); break;
    case Look::Plan::Insect: breeder.insect(); break;
    case Look::Plan::Centipede: breeder.centipede(); break;
    case Look::Plan::Fish: breeder.fish(); break;
    case Look::Plan::Spook: breeder.spook(); break;
    }
    if (grows) breeder.sculptor->grow(kit.mesh);
}
} // namespace

void makeCreatureRig(const CreatureLook& look, CreatureKit& kit) { breed(look, kit, false); }
void makeCreatureMesh(const CreatureLook& look, CreatureKit& kit) { breed(look, kit, true); }

void makeCreature(runtime::Engine& engine, const CreatureLook& look, CreatureKit& kit) {
    makeCreatureMesh(look, kit);
    kit.materials.clear();
    if (engine.headless()) return;
    const auto or_ = [](u32 a, u32 b) { return a ? a : b; };
    const struct {
        u32 color;
        f32 roughness;
    } parts[] = {{look.coat, 0.78f}, {or_(look.light, look.coat), 0.75f}, {look.accent, 0.75f}, {look.eyes, 0.2f}, {or_(look.tusks, 0xE6DCC4), 0.45f}, {0x7A2630, 0.4f}, {or_(or_(look.growth, look.mane), look.accent), 0.9f},
                 {or_(look.wings, look.coat), 0.7f}, {or_(or_(look.horns, look.antlers), or_(look.spines, 0xC9A24A)), 0.5f}, {or_(look.shell, look.coat), 0.45f}, {or_(look.saddle, 0x5B3A24), 0.6f}, {look.coat, 0.5f}, {0x17151A, 0.35f}};
    static_assert(sizeof(parts) / sizeof(parts[0]) == static_cast<usize>(CreaturePart::Count));
    for (u32 i = 0; i < static_cast<u32>(CreaturePart::Count); ++i) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(parts[i].color), desc.roughness = parts[i].roughness;
        const bool glows = i == static_cast<u32>(CreaturePart::Glow) || (i == static_cast<u32>(CreaturePart::Eyes) && (look.glowingEyes || look.glows));
        if (glows) desc.emissive = colorFromHex(parts[i].color), desc.emissiveIntensity = i == static_cast<u32>(CreaturePart::Glow) ? 1500.0f : 2600.0f;
        kit.materials.push(engine.scene().addMaterial(desc));
    }
}

} // namespace nt::characters
