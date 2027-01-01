#include "BeastKit.h"

// Auras, elements, energy and what comes out of eyes: particle effects for the kit (Characters/Auras.h). Few and soft: about sixty
// particles for somebody who has all of it at once would be many already, so each of them does with ten to twenty.
namespace nt::packs::models::beast {

using namespace render;
using characters::Aura;
using Colors = LifeCurve<LinearColor>::Key;
using Sizes = LifeCurve<f32>::Key;

namespace {

LinearColor with(Vec3 color, f32 alpha) { return {color.x, color.y, color.z, alpha}; }
Vec3 light(Vec3 c, f32 much) { return lerp(c, Vec3{1.0f}, much); }

struct Glow {
    const Making& making;
    f32 strong, size; // of the whole effect: 0 to 1, and a factor

    Aura& aura(u32 joint, Vec3 at) const {
        Aura& one = making.kit.auras.emplace();
        one.joint = joint, one.at = at, one.effect.loops = true;
        return one;
    }
    // What most have in common: some of them all the time, coming and going softly
    EffectEmitter& emit(Aura& aura, f32 rate, f32 seconds, Vec3 box) const {
        EffectEmitter& e = aura.effect.emitters.emplace();
        e.rate = rate, e.duration = 4.0f, e.capacity = min(static_cast<u32>(rate * seconds * 1.3f) + 2u, 40u), e.shape = EffectShape::Box, e.extent = box, e.spread = 0.5f, e.lifetime = {seconds * 0.7f, seconds * 1.2f}, e.gravity = {}, e.speed = 0.0f, e.softness = 0.08f, e.castShadows = false;
        return e;
    }
    static void fade(EffectEmitter& e, Vec3 first, Vec3 last, f32 alpha) {
        const Colors keys[] = {{0.0f, with(first, 0.0f)}, {0.25f, with(first, alpha)}, {0.7f, with(lerp(first, last, 0.6f), alpha * 0.8f)}, {1.0f, with(last, 0.0f)}};
        e.color.set(keys);
    }
    // Soft clouds: lit by the day, or dark ones that take light away
    EffectEmitter& cloud(Aura& aura, f32 rate, f32 seconds, Vec3 box, f32 small, f32 large, Vec3 color, f32 alpha, bool lit) const {
        EffectEmitter& e = emit(aura, rate, seconds, box);
        e.size = {small, large}, e.spin = {-0.5f, 0.5f}, e.additive = false, e.lit = lit, e.turbulence = 0.25f, e.softness = 0.25f;
        fade(e, color, color, alpha);
        return e;
    }
    // Points of light
    EffectEmitter& motes(Aura& aura, f32 rate, f32 seconds, Vec3 box, f32 large, Vec3 color, f32 nits) const {
        EffectEmitter& e = emit(aura, rate, seconds, box);
        e.size = {large, large * 0.3f}, e.scale = {0.5f, 1.3f}, e.intensity = nits, fade(e, light(color, 0.2f), color, 1.0f);
        return e;
    }
    EffectEmitter& flame(Aura& aura, f32 rate, f32 wide, f32 high, Vec3 color, f32 nits) const {
        EffectEmitter& e = aura.effect.emitters.emplace();
        const Colors keys[] = {{0.0f, with(color, 0.0f)}, {0.3f, with(color, 0.85f)}, {0.6f, with(color, 0.8f)}, {1.0f, with(color, 0.0f)}};
        e.draw = EffectDraw::Flames, e.additive = false, e.attached = true, e.lifetime = {0.7f, 1.3f}, e.rate = rate, e.duration = 4.0f, e.capacity = 10, e.extent = {wide * 0.6f, 0, 0}, e.speed = 0.0f, e.gravity = {};
        e.size = high, e.scale = {0.7f, 1.15f}, e.flameWidth = 0.62f, e.flameWildness = 0.8f, e.intensity = nits, e.softness = 0.05f, e.color.set(keys), e.castShadows = false;
        return e;
    }
    // So many, evenly around, each once around in so many seconds
    EffectEmitter& orbit(Aura& aura, u32 count, f32 seconds) const {
        EffectEmitter& e = emit(aura, static_cast<f32>(count) / seconds, seconds, {});
        e.bursts.push({0.0f, count}), e.attached = true, e.lifetime = seconds, e.duration = 1e6f, e.capacity = count + 2;
        return e;
    }
    // Jumping lights between two places of the body
    void arcs(Aura& aura, u32 count, f32 rate, Vec3 color, f32 nits, f32 thick) const {
        aura.led = Aura::Led::Arcs, aura.count = count, aura.many = 2, aura.often = rate;
        for (u32 i = 0; i < count; ++i) {
            EffectEmitter& e = emit(aura, 0.0f, 0.20f, {});
            e.draw = EffectDraw::Trails, e.trailTime = 0.16f, e.capacity = 5, e.size = thick, e.intensity = nits;
            const Colors keys[] = {{0.0f, with(light(color, 0.5f), 1.0f)}, {1.0f, with(color, 0.7f)}};
            e.color.set(keys);
        }
    }
};

// A mesh of its own for particles that are things: leaves, pebbles, signs. It goes with the clothes of the person
MeshId own(const Making& making, const Grown& grown) {
    if (making.engine.headless() || grown.mesh.positions.empty()) return kInvalidMesh;
    geometry::Mesh mesh = grown.mesh;
    mesh.joints.clear(), mesh.weights.clear();
    const MeshId id = making.engine.scene().meshes().add(mesh, "Beast");
    making.own.meshes.push(id);
    return id;
}
MaterialId glowing(const Making& making, Vec3 color, f32 nits) {
    if (making.engine.headless()) return {};
    MaterialDesc desc;
    desc.baseColor = with(color, 1.0f), desc.emissive = with(color, 1.0f), desc.emissiveIntensity = nits, desc.roughness = 0.6f, desc.doubleSided = true;
    making.own.materials.push(making.engine.scene().addMaterial(desc));
    return making.own.materials.back();
}
MaterialId plain(const Making& making, Vec3 color, f32 rough_, bool leaf = false) {
    if (making.engine.headless()) return {};
    MaterialDesc desc;
    desc.baseColor = with(color, 1.0f), desc.roughness = rough_, desc.doubleSided = true, desc.leaf = leaf;
    making.own.materials.push(making.engine.scene().addMaterial(desc));
    return making.own.materials.back();
}

// A sign of three to five strokes, as large as 1, standing upright and looking along z
MeshId sign(const Making& making, u32 which) {
    struct Stroke {
        f32 ax, ay, bx, by;
    };
    constexpr Stroke kSigns[6][5] = {
        {{-0.25f, -0.5f, -0.25f, 0.5f}, {-0.25f, 0.5f, 0.25f, 0.2f}, {-0.25f, 0.1f, 0.25f, -0.2f}, {}, {}},
        {{0.0f, -0.5f, 0.0f, 0.5f}, {-0.3f, 0.2f, 0.0f, 0.5f}, {0.0f, 0.5f, 0.3f, 0.2f}, {-0.2f, -0.25f, 0.2f, -0.25f}, {}},
        {{-0.3f, -0.5f, -0.3f, 0.5f}, {0.3f, -0.5f, 0.3f, 0.5f}, {-0.3f, 0.2f, 0.3f, -0.2f}, {}, {}},
        {{0.0f, 0.5f, 0.3f, 0.0f}, {0.3f, 0.0f, 0.0f, -0.5f}, {0.0f, -0.5f, -0.3f, 0.0f}, {-0.3f, 0.0f, 0.0f, 0.5f}, {-0.12f, 0.0f, 0.12f, 0.0f}},
        {{-0.25f, 0.5f, 0.25f, 0.15f}, {0.25f, 0.15f, -0.25f, -0.15f}, {-0.25f, -0.15f, 0.25f, -0.5f}, {}, {}},
        {{-0.3f, 0.5f, 0.3f, 0.5f}, {0.0f, 0.5f, 0.0f, -0.5f}, {-0.3f, -0.1f, 0.0f, -0.5f}, {0.3f, -0.1f, 0.0f, -0.5f}, {}},
    };
    Grown grown;
    {
        Shaper shaper(grown);
        shaper.use({});
        for (const Stroke& s : kSigns[which % 6]) {
            if (s.ax == s.bx && s.ay == s.by) continue;
            const Vec3 a{s.ax, s.ay, 0}, b{s.bx, s.by, 0}, way = normalize(b - a) * 0.035f;
            shaper.cone(a - way, b + way, 0.055f, 0.055f, Vec3{1.0f}, tied(0), 5);
        }
    }
    return own(making, grown);
}
MeshId leaf(const Making& making) {
    Grown grown;
    {
        Shaper shaper(grown);
        shaper.use({});
        Shaper::Plume f;
        f.at = {0, -0.5f, 0}, f.along = {0, 1, 0}, f.above = {0, 0, 1}, f.length = 1.0f, f.width = 0.55f, f.bend = 0.5f, f.point = 0.8f, f.color = Vec3{0.8f}, f.tip = Vec3{1.0f}, f.fine = true;
        shaper.feather(f);
    }
    return own(making, grown);
}
MeshId pebble(const Making& making, bool crystal) {
    Grown grown;
    {
        Shaper shaper(grown);
        shaper.use({});
        Array<Ring> rings;
        for (u32 i = 0; i <= 6; ++i) {
            const f32 t = static_cast<f32>(i) / 6.0f;
            Ring ring;
            ring.at = {0, t - 0.5f, 0}, ring.along = {0, 1, 0}, ring.side = {0, 0, 1}, ring.up = {1, 0, 0};
            ring.wide = ring.high = crystal ? (t < 0.25f ? t * 0.9f : (1.0f - t) * 0.3f) : 0.5f * sqrt(max(1.0f - square(2.0f * t - 1.0f), 0.0f)), rings.push(ring);
        }
        shaper.tube(rings.span(), crystal ? 5 : 8, [&](u32 r, f32 angle, Vec3& color) {
            const f32 n = crystal ? 0.0f : rough({cos(angle) * 1.3f, static_cast<f32>(r) * 0.4f, sin(angle) * 1.3f});
            color = Vec3{0.85f + 0.3f * n};
            return 1.0f + 0.35f * n;
        });
    }
    return own(making, grown);
}

void things(EffectEmitter& e, MeshId mesh, MaterialId material, f32 size, f32 spin) {
    const Sizes keys[] = {{0.0f, 0.0f}, {0.15f, size}, {0.85f, size}, {1.0f, 0.0f}};
    e.draw = EffectDraw::Meshes, e.mesh = mesh, e.material = material, e.size.set(keys), e.spin = {-spin, spin}, e.castShadows = false;
}

void aura(const Glow& glow, const custom::Traits& traits) {
    using namespace characters;
    const StringView id = traits.choice("species.aura");
    if (id.empty() || id == "none") return;
    // Nobody chose a color: that which one thinks of
    constexpr struct {
        const char* id;
        u32 color;
    } kUsual[] = {{"shimmer", 0xFFD88A}, {"flames", 0xFF7A2A}, {"embers", 0xFF7A3A}, {"frost", 0x8AC8FF}, {"lightning", 0x7AB0FF}, {"shadow", 0x6A4A9A}, {"mist", 0xB8C8D8}, {"light", 0xFFE8A0}, {"nature", 0x8AE05A}, {"blood", 0xC01818}, {"stars", 0xC8B8FF}};
    u32 chosen = traits.color("species.auraColor");
    for (const auto& usual : kUsual) {
        if (!traits.changed("species.auraColor") && id == usual.id) chosen = usual.color;
    }
    const Vec3 color = colorOf(chosen);
    const f32 much = 0.4f + 1.2f * glow.strong, s = glow.size;
    const Vec3 around{0.34f * s, 0.75f, 0.30f * s};
    if (id == "shimmer") {
        Aura& a = glow.aura(kHips, {0, 0.05f, 0});
        EffectEmitter& e = glow.motes(a, 24.0f * much, 1.1f, around, 0.030f, color, 1600.0f * much);
        e.speed = {0.02f, 0.12f}, e.turbulence = 0.4f;
    } else if (id == "flames") {
        // Out of the shoulders and up the back, and low around the feet
        for (const u32 joint : few(static_cast<u32>(kShoulderL), static_cast<u32>(kShoulderR))) glow.flame(glow.aura(joint, {0, 0.02f, 0.02f}), 3.0f * much, 0.05f * s, 0.27f * s * (0.7f + 0.6f * glow.strong), color, 620.0f);
        Aura& back = glow.aura(kChest, {0, -0.12f, 0.13f});
        glow.flame(back, 4.5f * much, 0.20f * s, 0.62f * s * (0.7f + 0.6f * glow.strong), color, 620.0f);
        Aura& feet = glow.aura(kHips, {0, -0.92f, 0.02f});
        EffectEmitter& low = glow.flame(feet, 9.0f * much, 0.30f * s, 0.30f * s, color, 560.0f);
        low.capacity = 14, low.shape = EffectShape::Ring, low.extent = {0.26f * s, 0, 0};
        EffectEmitter& sparks = glow.motes(back, 5.0f * much, 1.0f, {0.18f * s, 0.1f, 0.05f}, 0.012f, color, 2400.0f);
        sparks.speed = {0.4f, 1.0f}, sparks.turbulence = 2.0f;
    } else if (id == "embers") {
        Aura& a = glow.aura(kHips, {0, -0.3f, 0});
        EffectEmitter& e = glow.motes(a, 20.0f * much, 1.5f, {0.30f * s, 0.55f, 0.26f * s}, 0.024f, color, 4200.0f);
        e.speed = {0.15f, 0.55f}, e.gravity = {0, 0.35f, 0}, e.turbulence = 2.2f, e.turbulenceScale = 0.5f, e.draw = EffectDraw::Streaks, e.stretch = 0.025f;
    } else if (id == "frost") {
        Aura& a = glow.aura(kHips, {0, -0.88f, 0});
        glow.cloud(a, 5.0f * much, 2.4f, {0.32f * s, 0.05f, 0.32f * s}, 0.22f * s, 0.62f * s, light(color, 0.6f), 0.22f * much, true);
        Aura& high = glow.aura(kChest, {0, 0.1f, 0});
        EffectEmitter& snow = glow.motes(high, 12.0f * much, 1.8f, {0.32f * s, 0.35f, 0.30f * s}, 0.017f, light(color, 0.6f), 2200.0f);
        snow.gravity = {0, -0.22f, 0}, snow.turbulence = 0.7f, snow.drag = 0.8f;
    } else if (id == "lightning") {
        Aura& a = glow.aura(kHips, {});
        a.wide = 0.30f * s, a.from = 0.15f, a.to = 1.65f;
        glow.arcs(a, 4, 4.5f * much, color, 6500.0f, 0.022f);
        EffectEmitter& e = glow.motes(a, 6.0f * much, 0.35f, {0.24f, 0.7f, 0.22f}, 0.016f, light(color, 0.4f), 4200.0f);
        e.speed = {0.2f, 0.9f}, e.turbulence = 5.0f;
    } else if (id == "shadow") {
        Aura& a = glow.aura(kChest, {0, -0.25f, 0.10f});
        EffectEmitter& e = glow.cloud(a, 13.0f * much, 1.7f, {0.24f * s, 0.40f, 0.10f}, 0.18f * s, 0.55f * s, color * 0.04f + Vec3{0.004f}, 0.42f * much, false);
        e.speed = {0.05f, 0.25f}, e.gravity = {0, 0.22f, 0.05f}, e.turbulence = 0.8f;
        Aura& feet = glow.aura(kHips, {0, -0.90f, 0});
        glow.cloud(feet, 7.0f * much, 1.8f, {0.32f * s, 0.03f, 0.32f * s}, 0.22f * s, 0.62f * s, color * 0.04f + Vec3{0.004f}, 0.38f * much, false);
    } else if (id == "mist") {
        Aura& a = glow.aura(kHips, {0, -0.80f, 0});
        EffectEmitter& e = glow.cloud(a, 7.0f * much, 3.0f, {0.36f * s, 0.10f, 0.36f * s}, 0.26f * s, 0.80f * s, light(color, 0.4f), 0.17f * much, true);
        e.speed = {0.02f, 0.10f}, e.turbulence = 0.3f;
        Aura& high = glow.aura(kChest, {0, 0.05f, 0.08f});
        glow.cloud(high, 3.0f * much, 2.4f, {0.24f * s, 0.25f, 0.10f}, 0.22f * s, 0.55f * s, light(color, 0.4f), 0.11f * much, true);
    } else if (id == "light") {
        // A soft disk of light behind the head and the shoulders, and slow motes
        Aura& a = glow.aura(kHead, {0, 0.05f, 0.16f});
        EffectEmitter& halo = glow.emit(a, 0.9f, 3.0f, {0.01f, 0.01f, 0.0f});
        halo.attached = true, halo.capacity = 5, halo.size = 0.95f * s, halo.scale = {0.9f, 1.1f}, halo.intensity = 420.0f * much, halo.softness = 0.02f, Glow::fade(halo, light(color, 0.2f), color, 0.42f);
        Aura& body = glow.aura(kHips, {});
        EffectEmitter& e = glow.motes(body, 7.0f * much, 2.4f, around, 0.028f, light(color, 0.2f), 2200.0f);
        e.speed = {0.03f, 0.10f};
    } else if (id == "nature") {
        Aura& a = glow.aura(kHips, {0, 0.15f, 0});
        const MeshId shape = leaf(glow.making);
        const u32 count = 3;
        a.led = Aura::Led::Orbit, a.count = count, a.wide = 0.46f * s, a.high = 0.30f;
        for (u32 i = 0; i < count; ++i) {
            const f32 seconds = 5.5f + 1.3f * static_cast<f32>(i);
            EffectEmitter& e = glow.orbit(a, 2 + static_cast<u32>(glow.strong * 3.0f), seconds);
            things(e, shape, plain(glow.making, lerp(color, Vec3{0.10f, 0.30f, 0.04f}, 0.35f + 0.25f * static_cast<f32>(i)), 0.7f, true), 0.075f, 0.0f);
        }
        EffectEmitter& spores = glow.motes(a, 9.0f * much, 2.2f, around, 0.022f, light(color, 0.2f), 2200.0f);
        spores.gravity = {0, 0.05f, 0}, spores.turbulence = 0.5f;
    } else if (id == "blood") {
        Aura& a = glow.aura(kHips, {0, -0.35f, 0});
        const Vec3 red = lerp(color, Vec3{0.30f, 0.002f, 0.004f}, 0.7f);
        glow.cloud(a, 6.0f * much, 2.0f, {0.28f * s, 0.45f, 0.24f * s}, 0.18f * s, 0.48f * s, red, 0.20f * much, true);
        EffectEmitter& e = glow.emit(a, 14.0f * much, 1.4f, {0.30f * s, 0.55f, 0.26f * s});
        e.size = {0.024f, 0.010f}, e.scale = {0.5f, 1.5f}, e.additive = false, e.lit = true, e.gravity = {0, 0.22f, 0}, e.turbulence = 0.6f, Glow::fade(e, red * 0.8f, red * 0.5f, 0.95f);
    } else if (id == "stars") {
        Aura& a = glow.aura(kHips, {0, 0.25f, 0});
        a.led = Aura::Led::Orbit, a.count = 3, a.wide = 0.50f * s, a.high = 0.42f;
        for (u32 i = 0; i < 3; ++i) {
            EffectEmitter& e = glow.orbit(a, 6, 7.0f + static_cast<f32>(i));
            e.size = 0.044f - 0.010f * static_cast<f32>(i), e.scale = {0.6f, 1.3f}, e.intensity = 2600.0f * much, Glow::fade(e, light(color, 0.6f), light(color, 0.2f), 1.0f);
        }
        EffectEmitter& dust = glow.motes(a, 10.0f * much, 0.9f, {0.42f * s, 0.65f, 0.40f * s}, 0.012f, light(color, 0.5f), 2200.0f);
        dust.speed = 0.0f;
    }
}

void element(const Glow& glow, const custom::Traits& traits) {
    using namespace characters;
    const StringView id = traits.choice("species.element"), where = traits.choice("species.elementPlace");
    if (id.empty() || id == "none") return;
    struct Place {
        u32 joint;
        Vec3 at;
        bool turns;
        f32 size;
    };
    Array<Place> places;
    if (where == "head") places.push(Place{kHead, {0, 0.20f, 0.01f}, false, 1.5f});
    else if (where == "shoulders") places.push(Place{kShoulderL, {0, 0.05f, 0}, false, 1.0f}), places.push(Place{kShoulderR, {0, 0.05f, 0}, false, 1.0f});
    else if (where == "feet") places.push(Place{kAnkleL, {0, -0.07f, -0.03f}, false, 1.0f}), places.push(Place{kAnkleR, {0, -0.07f, -0.03f}, false, 1.0f});
    else if (where == "weapon") places.push(Place{kElbowL, {0, -0.14f, 0}, true, 1.0f}), places.push(Place{kElbowR, {0, -0.14f, 0}, true, 1.0f});
    else places.push(Place{kWristL, {0, -0.08f, 0}, true, 0.85f}), places.push(Place{kWristR, {0, -0.08f, 0}, true, 0.85f});
    const f32 much = 0.45f + 1.1f * glow.strong;
    const MeshId stone = id == "earth" ? pebble(glow.making, false) : id == "ice" ? pebble(glow.making, true) : kInvalidMesh;
    const MaterialId made = id == "earth" ? plain(glow.making, {0.20f, 0.15f, 0.10f}, 0.95f) : id == "ice" ? glowing(glow.making, {0.45f, 0.75f, 1.0f}, 260.0f) : MaterialId{};
    for (const Place& place : places) {
        Aura& a = glow.aura(place.joint, place.at);
        a.turns = place.turns;
        const f32 s = place.size * (0.8f + 0.4f * glow.strong);
        const Vec3 box{0.05f * s, 0.06f * s, 0.05f * s};
        if (id == "fire") {
            const Vec3 fire{1.0f, 0.24f, 0.002f};
            glow.flame(a, 4.5f * much, 0.06f * s, 0.30f * s, fire, 700.0f).offset = {0, -0.04f, 0};
            EffectEmitter& e = glow.motes(a, 5.0f * much, 0.8f, box, 0.011f, {1.0f, 0.35f, 0.06f}, 3000.0f);
            e.speed = {0.3f, 0.8f}, e.turbulence = 2.0f;
        } else if (id == "ice") {
            a.led = Aura::Led::Orbit, a.count = 1, a.wide = 0.105f * s, a.high = 0.03f;
            EffectEmitter& shards = glow.orbit(a, 5, 2.8f);
            things(shards, stone, made, 0.075f * s, 0.0f);
            EffectEmitter& cold = glow.cloud(a, 5.0f * much, 1.3f, box, 0.09f * s, 0.30f * s, {0.60f, 0.82f, 1.0f}, 0.24f, true);
            cold.gravity = {0, -0.30f, 0};
            EffectEmitter& glint = glow.motes(a, 6.0f * much, 0.8f, box * 1.6f, 0.009f, {0.6f, 0.85f, 1.0f}, 1500.0f);
            glint.gravity = {0, -0.15f, 0};
        } else if (id == "storm") {
            EffectEmitter& e = glow.emit(a, 9.0f * much, 0.22f, box * 1.3f);
            e.draw = EffectDraw::Trails, e.trailTime = 0.10f, e.size = 0.0120f, e.speed = {0.6f, 1.6f}, e.shape = EffectShape::Sphere, e.extent = {0.06f * s, 0, 0}, e.turbulence = 90.0f, e.turbulenceScale = 0.07f, e.intensity = 5200.0f, e.attached = false, Glow::fade(e, {0.65f, 0.80f, 1.0f}, {0.25f, 0.45f, 1.0f}, 1.0f);
            EffectEmitter& core = glow.emit(a, 3.0f, 0.5f, box * 0.3f);
            core.attached = true, core.size = 0.20f * s, core.intensity = 420.0f * much, Glow::fade(core, {0.35f, 0.55f, 1.0f}, {0.2f, 0.35f, 1.0f}, 0.6f);
        } else if (id == "earth") {
            a.led = Aura::Led::Orbit, a.count = 2, a.wide = 0.115f * s, a.high = 0.045f;
            for (u32 i = 0; i < 2; ++i) {
                EffectEmitter& rocks = glow.orbit(a, 4, 3.4f + static_cast<f32>(i));
                rocks.scale = {0.55f, 1.25f}, things(rocks, stone, made, (0.044f - 0.016f * static_cast<f32>(i)) * s, 0.0f);
            }
            EffectEmitter& dust = glow.cloud(a, 4.0f * much, 1.2f, box * 1.4f, 0.07f * s, 0.26f * s, {0.34f, 0.26f, 0.17f}, 0.30f, true);
            dust.gravity = {0, -0.15f, 0};
        } else if (id == "water") {
            EffectEmitter& drops = glow.emit(a, 18.0f * much, 0.75f, box * 1.2f);
            drops.size = {0.028f, 0.014f}, drops.scale = {0.5f, 1.4f}, drops.additive = false, drops.lit = true, drops.speed = {0.25f, 0.7f}, drops.gravity = {0, -1.9f, 0}, drops.draw = EffectDraw::Streaks, drops.stretch = 0.03f, Glow::fade(drops, {0.42f, 0.70f, 0.92f}, {0.30f, 0.55f, 0.85f}, 0.9f);
            EffectEmitter& ring = glow.cloud(a, 4.0f, 0.9f, box * 0.6f, 0.10f * s, 0.24f * s, {0.25f, 0.55f, 0.85f}, 0.34f, true);
            ring.attached = true;
            EffectEmitter& glint = glow.motes(a, 4.0f * much, 0.5f, box * 1.4f, 0.010f, {0.7f, 0.9f, 1.0f}, 1200.0f);
            glint.speed = 0.0f;
        } else if (id == "poison") {
            EffectEmitter& vapor = glow.cloud(a, 6.0f * much, 1.5f, box, 0.07f * s, 0.26f * s, {0.20f, 0.62f, 0.08f}, 0.30f, true);
            vapor.gravity = {0, 0.16f, 0};
            EffectEmitter& bubbles = glow.emit(a, 7.0f * much, 0.9f, box * 1.3f);
            bubbles.size = {0.010f, 0.034f}, bubbles.scale = {0.5f, 1.4f}, bubbles.gravity = {0, 0.30f, 0}, bubbles.additive = false, bubbles.intensity = 260.0f, bubbles.turbulence = 0.7f, Glow::fade(bubbles, {0.40f, 0.95f, 0.12f}, {0.25f, 0.70f, 0.08f}, 0.85f);
        }
    }
}

void energy(const Glow& glow, const custom::Traits& traits) {
    using namespace characters;
    const StringView id = traits.choice("species.energy");
    if (id.empty() || id == "none") return;
    const Vec3 color = colorOf(traits.color("species.energyColor"));
    if (id == "arcs") {
        Aura& a = glow.aura(kHips, {});
        a.wide = 0.26f, a.from = 0.3f, a.to = 1.6f;
        glow.arcs(a, 4, 5.0f, color, 6500.0f, 0.018f);
    } else if (id == "orbit") {
        // Lights, each in a soft glow
        Aura& a = glow.aura(kChest, {0, -0.02f, 0});
        a.led = Aura::Led::Orbit, a.count = 2, a.wide = 0.46f, a.high = 0.11f;
        for (u32 i = 0; i < 2; ++i) {
            EffectEmitter& e = glow.orbit(a, 5, 5.0f);
            e.scale = 1.0f, e.size = i ? 0.17f : 0.042f, e.intensity = i ? 900.0f : 4200.0f, Glow::fade(e, i ? color : light(color, 0.6f), i ? color : light(color, 0.6f), i ? 0.5f : 1.0f);
        }
    } else if (id == "runes") {
        Aura& a = glow.aura(kChest, {0, -0.05f, 0});
        constexpr u32 kSigns = 6;
        constexpr f32 kSeconds = 9.0f;
        a.led = Aura::Led::Orbit, a.count = kSigns, a.wide = 0.50f, a.high = 0.05f;
        const MaterialId lit = glowing(glow.making, color, 1500.0f);
        for (u32 i = 0; i < kSigns; ++i) { // one of each sign, evenly behind each other
            EffectEmitter& e = glow.orbit(a, 1, kSeconds);
            e.scale = 1.0f, things(e, sign(glow.making, i + traits.seed()), lit, 0.115f, 0.0f);
        }
    } else if (id == "threads") {
        Aura& a = glow.aura(kHips, {});
        a.led = Aura::Led::Climb, a.many = 5, a.often = 6.0f, a.count = 1, a.wide = 0.34f, a.from = 0.25f, a.to = 1.6f;
        EffectEmitter& e = glow.emit(a, 0.0f, 7.0f, {});
        e.draw = EffectDraw::Trails, e.trailTime = 1.3f, e.capacity = 6, e.lifetime = 7.0f, e.size = 0.020f, e.intensity = 3200.0f, e.duration = 14.0f, Glow::fade(e, light(color, 0.35f), color, 0.9f);
        EffectEmitter& dust = glow.motes(a, 5.0f, 1.4f, {0.3f, 0.6f, 0.28f}, 0.010f, light(color, 0.3f), 1600.0f);
        dust.turbulence = 0.4f;
    }
}

void eyes(const Glow& glow, const custom::Traits& traits) {
    using namespace characters;
    const StringView id = traits.choice("eyes.effect");
    if (seen().head.empty() || (id != "smoke" && id != "embers" && id != "sparks" && id != "flames" && id != "tears")) return;
    // Where they look out, in the shape of the person
    const Vec3 color = light(colorOf(traits.color(traits.on("eyes.glowOwnColor") ? "eyes.glowColor" : "eyes.color")), 0.15f);
    const Vec3 bright = color / max(maxComponent(color), 0.05f);
    const face::Face marks = face::shapedFace(glow.making);
    for (const f32 side : few(-1.0f, 1.0f)) {
        // In front of the ball, where it looks
        Spot eye;
        eye.at = Vec3{marks.eye.x * side, marks.eye.y, marks.eye.z} + Vec3{sin(marks.out) * side, 0, -cos(marks.out)} * (marks.ball + 0.002f), eye.normal = {0, 0, -1}, eye.tie = tied(kHead);
        const Vec3 at = settled(glow.making, eye, true).at - bindPlace(glow.making.kit, kHead);
        Aura& a = glow.aura(kHead, at);
        a.turns = true;
        const Vec3 small{0.008f, 0.004f, 0.003f};
        if (id == "smoke") {
            EffectEmitter& e = glow.cloud(a, 10.0f, 1.1f, small, 0.018f, 0.085f, color * 0.12f, 0.36f, false);
            e.gravity = {0, 0.22f, 0}, e.speed = {0.02f, 0.07f}, e.turbulence = 0.7f, e.softness = 0.01f;
        } else if (id == "embers") {
            EffectEmitter& e = glow.motes(a, 9.0f, 1.0f, small, 0.0060f, lerp(bright, Vec3{1.0f, 0.30f, 0.04f}, 0.6f), 3400.0f);
            e.gravity = {0, 0.35f, 0}, e.turbulence = 1.6f, e.turbulenceScale = 0.25f, e.softness = 0.01f;
        } else if (id == "sparks") {
            EffectEmitter& e = glow.motes(a, 13.0f, 0.30f, small, 0.0040f, light(bright, 0.3f), 6000.0f);
            e.draw = EffectDraw::Streaks, e.stretch = 0.016f, e.speed = {0.25f, 0.7f}, e.shape = EffectShape::Sphere, e.extent = {0.008f, 0, 0}, e.gravity = {0, -1.2f, 0}, e.softness = 0.005f;
        } else if (id == "flames") {
            EffectEmitter& e = glow.flame(a, 6.0f, 0.007f, 0.075f, lerp(bright, Vec3{1.0f, 0.24f, 0.01f}, 0.25f), 900.0f);
            e.softness = 0.006f, e.flameWidth = 0.42f, e.flameWildness = 0.55f, e.offset = {0, -0.006f, 0};
        } else {
            EffectEmitter& e = glow.emit(a, 0.9f, 1.9f, {0.006f, 0.001f, 0.001f});
            e.attached = true, e.offset = {side * 0.002f, -0.010f, 0.0f}, e.size = 0.0085f, e.speed = 0.0f, e.gravity = {0, -0.034f, 0.002f}, e.intensity = 2400.0f, e.capacity = 3, e.softness = 0.001f, Glow::fade(e, light(bright, 0.35f), bright, 1.0f);
            EffectEmitter& gleam = glow.emit(a, 1.2f, 1.2f, small);
            gleam.attached = true, gleam.size = 0.035f, gleam.intensity = 320.0f, gleam.softness = 0.005f, Glow::fade(gleam, bright, bright, 0.5f);
        }
    }
}

} // namespace

void light(const Making& making) {
    making.kit.auras.clear();
    const custom::Traits& traits = making.traits;
    aura(Glow{making, traits.number("species.auraStrength"), 1.0f + 0.38f * traits.share("species.auraSize")}, traits);
    element(Glow{making, traits.number("species.elementStrength"), 1.0f}, traits);
    energy(Glow{making, 0.5f, 1.0f}, traits);
    eyes(Glow{making, 0.5f, 1.0f}, traits);
}

} // namespace nt::packs::models::beast
