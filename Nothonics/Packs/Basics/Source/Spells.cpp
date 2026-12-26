#include <Nothonics/Packs/Basics/Spells.h>

#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Noise.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Transform.h>
#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::packs::basics {

using namespace render;
using Colors = LifeCurve<LinearColor>::Key;
using Sizes = LifeCurve<f32>::Key;

namespace {
constexpr f32 kDay = 26000.0f;      // nits of what glows, to be seen in daylight
constexpr f32 kBody = 0.28f;        // the part of that for what has a color: brighter, and the picture makes it pale
constexpr f32 kFlame = 9000.0f;     // of flames that a shader makes
constexpr f32 kBeamStretch = 20.0f; // seconds: pieces of a beam are streaks that nearly stand still
constexpr LinearColor kWhite{1, 1, 1, 1};
constexpr const char* kNames[] = {"plain", "fire", "frost", "lightning", "arcane", "force", "acid", "poison", "radiant", "shadow", "earth", "wind", "water", "heal", "ward", "boon"};
static_assert(sizeof(kNames) / sizeof(kNames[0]) == static_cast<u32>(SpellKind::Count), "A name for each kind");

// Of mist, fumes and air, which shine a little to be seen by day: in the dark that would be a lamp, so they dim faster than what glows
f32 dim(f32 nits) { return nits * pow(max(nits / kDay, 0.0f), 0.6f); }
LinearColor faded(LinearColor c, f32 a) { return {c.r, c.g, c.b, a}; }
LinearColor toward(LinearColor a, LinearColor b, f32 t) { return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t), 1.0f}; }
LinearColor darker(LinearColor c, f32 part) { return {c.r * part, c.g * part, c.b * part, 1.0f}; }
// With less white in it: pale colors are lost in front of a bright day
LinearColor vivid(LinearColor c, f32 much = 0.6f) {
    const f32 least = min(c.r, min(c.g, c.b)) * much, most = max(max(c.r, max(c.g, c.b)) - least, 1e-3f);
    return {(c.r - least) / most, (c.g - least) / most, (c.b - least) / most, 1.0f};
}

// The colors of a kind: its core, its body, and what is left of it
struct Stuff {
    LinearColor hot, mid, deep;
};
Stuff stuffOf(const SpellLook& look) {
    const LinearColor c = faded(look.color, 1.0f);
    switch (look.kind) {
    case SpellKind::Fire: return {toward(c, {1, 0.85f, 0.5f, 1}, 0.7f), c, {c.r * 0.8f, c.g * 0.22f, c.b * 0.1f, 1}};
    case SpellKind::Lightning: return {toward(c, kWhite, 0.85f), toward(c, {0.55f, 0.7f, 1, 1}, 0.45f), toward(c, {0.3f, 0.4f, 1, 1}, 0.7f)};
    case SpellKind::Shadow: return {toward(c, kWhite, 0.35f), vivid(c), darker(vivid(c), 0.25f)};
    case SpellKind::Acid:
    case SpellKind::Poison: return {toward(c, {0.9f, 1, 0.5f, 1}, 0.5f), vivid(c, 0.8f), darker(vivid(c, 0.8f), 0.35f)};
    default: return {toward(c, kWhite, 0.7f), vivid(c), darker(toward(vivid(c), {0.3f, 0.4f, 1, 1}, 0.25f), 0.55f)};
    }
}

// What a kind fills the air with, where it covers ground
struct Gas {
    bool glows = true;        // burning or shining
    LinearColor from{}, body{}, to{}; // of that: as it comes, most of its time, and as it goes
    f32 bright = 1.0f;
    LinearColor haze{};       // what hangs there after it: smoke, mist, dust
    f32 opacity = 0.0f;       // 0: none
    bool lit = true;          // by the day. Else it is as dark as its color
    f32 shine = 0.0f;         // it glows by itself, this much of what bodies do: cold mist and fumes, which are magic too
    f32 rise = 0.5f;          // m/s^2
    f32 lasts = 1.0f;         // the haze, as a factor
};
Gas gasOf(const SpellLook& look) {
    const Stuff m = stuffOf(look);
    Gas gas;
    gas.from = m.hot, gas.body = m.mid, gas.to = m.deep;
    switch (look.kind) {
    case SpellKind::Fire: gas.haze = {0.06f, 0.055f, 0.05f, 1}, gas.opacity = 0.32f, gas.rise = 1.4f; break;
    case SpellKind::Frost: gas.from = toward(m.hot, kWhite, 0.5f), gas.body = m.hot, gas.to = toward(m.hot, m.mid, 0.5f), gas.haze = {0.72f, 0.88f, 1, 1}, gas.opacity = 0.5f, gas.shine = 0.9f, gas.rise = -0.25f, gas.lasts = 1.5f; break;
    case SpellKind::Force: gas.glows = false, gas.haze = {0.62f, 0.58f, 0.5f, 1}, gas.opacity = 0.3f, gas.rise = 0.2f; break;
    case SpellKind::Acid: gas.haze = toward(m.mid, {0.75f, 0.8f, 0.2f, 1}, 0.4f), gas.opacity = 0.5f, gas.shine = 0.6f, gas.rise = 0.4f, gas.lasts = 1.6f; break;
    case SpellKind::Poison: gas.glows = false, gas.haze = toward(m.mid, {0.25f, 0.5f, 0.1f, 1}, 0.4f), gas.opacity = 0.58f, gas.shine = 0.45f, gas.rise = 0.1f, gas.lasts = 2.4f; break;
    case SpellKind::Shadow: gas.bright = 0.7f, gas.from = m.mid, gas.haze = {0.004f, 0.002f, 0.008f, 1}, gas.opacity = 0.78f, gas.lit = false, gas.rise = 0.3f, gas.lasts = 1.2f; break;
    case SpellKind::Earth: gas.glows = false, gas.haze = {0.5f, 0.4f, 0.27f, 1}, gas.opacity = 0.78f, gas.rise = 0.15f, gas.lasts = 1.3f; break;
    case SpellKind::Wind: gas.glows = false, gas.haze = {0.9f, 0.95f, 0.94f, 1}, gas.opacity = 0.4f, gas.shine = 1.5f, gas.rise = 0.3f; break; // air has no color: it has to shine a little to be seen
    case SpellKind::Water: gas.glows = false, gas.haze = {0.8f, 0.88f, 0.94f, 1}, gas.opacity = 0.45f, gas.rise = -0.6f; break;
    default: break;
    }
    return gas;
}

// --- Emitters that many spells are made of

// Whose particles stay where they are born
EffectEmitter& still(EffectDesc& effect) {
    EffectEmitter& e = effect.emitters.emplace();
    e.gravity = {}, e.speed = 0.0f, e.shape = EffectShape::Sphere, e.extent = {};
    return e;
}

void comesAndGoes(EffectEmitter& e, LinearColor from, LinearColor to, f32 most = 1.0f) {
    const Colors keys[] = {{0, faded(from, 0)}, {0.14f, faded(from, most)}, {0.6f, faded(toward(from, to, 0.6f), most * 0.8f)}, {1, faded(to, 0)}};
    e.color.set(keys);
}

// A light in the middle that goes along
EffectEmitter& heart(EffectDesc& effect, LinearColor color, f32 size, f32 nits, EffectTexture picture = kSoftDot) {
    EffectEmitter& e = still(effect);
    e.attached = true, e.rate = 40.0f, e.duration = 1.0f, e.capacity = 8, e.lifetime = {0.08f, 0.13f}, e.size = size, e.scale = {0.85f, 1.15f}, e.texture = picture, e.intensity = nits, e.softness = 0.1f;
    const Colors keys[] = {{0, faded(color, 0)}, {0.35f, color}, {1, faded(color, 0)}};
    e.color.set(keys);
    return e;
}

EffectEmitter& flashOf(EffectDesc& effect, LinearColor color, f32 size, f32 nits, f32 seconds = 0.12f) {
    EffectEmitter& e = still(effect);
    e.bursts.push({0.0f, 1}), e.capacity = 2, e.lifetime = seconds, e.size = {size * 0.45f, size}, e.color = {color, faded(color, 0)}, e.intensity = nits;
    return e;
}

EffectEmitter& sparksOf(EffectDesc& effect, LinearColor from, LinearColor to, u32 count, f32 speed, f32 seconds, f32 nits) {
    EffectEmitter& e = effect.emitters.emplace();
    e.bursts.push({0.0f, count}), e.capacity = count, e.shape = EffectShape::Sphere, e.extent = {0.05f, 0, 0}, e.speed = {speed * 0.25f, speed}, e.lifetime = {seconds * 0.35f, seconds}, e.size = {0.024f, 0.007f}, e.drag = 0.8f;
    e.draw = EffectDraw::Streaks, e.stretch = 0.035f, e.color = {from, faded(to, 0)}, e.intensity = nits;
    return e;
}

// Small lights that drift, and go out one by one
EffectEmitter& motesOf(EffectDesc& effect, LinearColor from, LinearColor to, u32 count, f32 wide, f32 seconds, f32 nits) {
    EffectEmitter& e = effect.emitters.emplace();
    e.bursts.push({0.0f, count}), e.capacity = count, e.shape = EffectShape::Sphere, e.extent = {wide, 0, 0}, e.speed = {0.1f, 0.9f}, e.lifetime = {seconds * 0.45f, seconds}, e.size = {0.04f, 0.012f}, e.drag = 1.2f;
    e.gravity = {0, 0.5f, 0}, e.turbulence = 3.0f, e.turbulenceScale = 0.6f, e.intensity = nits * kBody, e.additive = false;
    comesAndGoes(e, from, to);
    return e;
}

// Glints that flash up here and there for a while
EffectEmitter& glintsOf(EffectDesc& effect, LinearColor color, f32 perSecond, f32 seconds, f32 wide, f32 size, f32 nits, const SpellParts& parts) {
    EffectEmitter& e = still(effect);
    e.rate = perSecond, e.duration = seconds, e.capacity = static_cast<u32>(perSecond * 0.5f) + 4, e.extent = {wide, 0, 0}, e.lifetime = {0.12f, 0.4f}, e.texture = parts.star, e.intensity = nits, e.spin = {-1.5f, 1.5f};
    const Sizes sizes[] = {{0, size * 0.2f}, {0.3f, size}, {1, 0.0f}};
    e.size.set(sizes), e.scale = {0.5f, 1.3f};
    e.color = {color, faded(color, 0.6f)};
    return e;
}

// Circles that widen, one after the other
EffectEmitter& ringsOf(EffectDesc& effect, LinearColor from, LinearColor to, u32 count, f32 first, f32 last, f32 seconds, f32 nits, const SpellParts& parts) {
    EffectEmitter& e = still(effect);
    for (u32 i = 0; i < min(count, 6u); ++i) e.bursts.push({0.07f * static_cast<f32>(i), 1});
    e.capacity = 8, e.lifetime = seconds, e.texture = parts.ring, e.rotation = {0.0f, kTwoPi}, e.intensity = nits * kBody, e.additive = false, e.softness = 0.05f;
    const Sizes sizes[] = {{0, first}, {0.5f, lerp(first, last, 0.8f)}, {1, last}};
    e.size.set(sizes);
    const Colors keys[] = {{0, faded(from, 0)}, {0.1f, from}, {1, faded(to, 0)}};
    e.color.set(keys);
    return e;
}

// Ribbons that wander
EffectEmitter& wispsOf(EffectDesc& effect, LinearColor from, LinearColor to, u32 count, f32 speed, f32 seconds, f32 wild, f32 nits, const SpellParts& parts) {
    EffectEmitter& e = effect.emitters.emplace();
    e.bursts.push({0.0f, count}), e.capacity = count, e.shape = EffectShape::Sphere, e.extent = {0.08f, 0, 0}, e.speed = {speed * 0.4f, speed}, e.lifetime = {seconds * 0.5f, seconds}, e.drag = 2.2f, e.gravity = {};
    e.turbulence = wild, e.turbulenceScale = 0.5f, e.draw = EffectDraw::Trails, e.trailTime = 0.3f, e.texture = parts.band, e.size = {0.13f, 0.04f}, e.color = {from, faded(to, 0.2f)}, e.intensity = nits * kBody, e.additive = false;
    return e;
}

// Solid bits that the day lights: chips of stone, drops, leaves
EffectEmitter& bitsOf(EffectDesc& effect, LinearColor color, u32 count, f32 size, f32 speed, f32 seconds) {
    EffectEmitter& e = effect.emitters.emplace();
    e.bursts.push({0.0f, count}), e.capacity = count, e.shape = EffectShape::Sphere, e.extent = {0.08f, 0, 0}, e.speed = {speed * 0.2f, speed}, e.lifetime = {seconds * 0.4f, seconds}, e.size = {size, size * 0.6f}, e.scale = {0.4f, 1.4f};
    e.draw = EffectDraw::Streaks, e.stretch = 0.014f, e.additive = false, e.lit = true, e.color = {color, faded(color, 0)};
    e.collision = EffectCollision::World, e.bounce = 0.3f, e.friction = 0.5f;
    return e;
}

// Haze that the day lights: mist, dust, fumes. Not lit: as dark as its color
EffectEmitter& hazeOf(EffectDesc& effect, LinearColor color, f32 opacity, u32 count, f32 size, f32 wide, f32 seconds, bool lit, const SpellParts& parts, f32 glow = 0.0f) {
    EffectEmitter& e = effect.emitters.emplace();
    e.bursts.push({0.0f, count}), e.capacity = count, e.shape = EffectShape::Sphere, e.extent = {wide, 0, 0}, e.speed = {0.2f, 1.1f}, e.lifetime = {seconds * 0.55f, seconds}, e.drag = 2.0f, e.gravity = {0, 0.1f, 0}, e.spin = {-0.7f, 0.7f};
    const Sizes sizes[] = {{0, size * 0.45f}, {0.25f, size * 0.8f}, {1, size * 1.5f}};
    e.size.set(sizes), e.texture = parts.puff;
    const Colors keys[] = {{0, faded(color, 0)}, {0.12f, faded(color, opacity)}, {0.5f, faded(color, opacity * 0.7f)}, {1, faded(color, 0)}};
    e.color.set(keys), e.additive = false, e.lit = lit && glow <= 0.0f, e.intensity = glow > 0.0f ? glow : 1.0f, e.turbulence = 0.8f;
    return e;
}

// The same crowd twice: once as what glows, once as the haze after it. `shaped` says where and when they are born and how fast
void addGas(EffectDesc& effect, const Gas& gas, const EffectEmitter& shaped, f32 size, f32 nits, const SpellParts& parts) {
    if (gas.glows) {
        EffectEmitter& e = effect.emitters.push(shaped);
        const Sizes sizes[] = {{0, size * 0.35f}, {0.35f, size}, {1, size * 0.45f}};
        e.size.set(sizes), e.texture = parts.puff, e.spin = {-2.0f, 2.0f}, e.gravity = {0, gas.rise, 0}, e.turbulence = 2.5f, e.intensity = (gas.shine > 0.0f ? dim(nits) : nits) * kBody * 1.5f * gas.bright, e.additive = false; // cold and fumes are no lamps
        const Colors keys[] = {{0, faded(gas.from, 0)}, {0.1f, faded(gas.from, 0.92f)}, {0.45f, faded(gas.body, 0.88f)}, {0.8f, faded(gas.to, 0.55f)}, {1, faded(gas.to, 0)}};
        e.color.set(keys);
    }
    if (gas.opacity <= 0.0f) return;
    EffectEmitter& e = effect.emitters.push(shaped);
    e.delay += 0.05f;
    if (gas.glows) { // half as many as of what glows
        e.rate *= 0.5f;
        for (EffectBurst& burst : e.bursts) burst.count = (burst.count + 1) / 2;
    }
    e.lifetime = {e.lifetime.low * 1.5f * gas.lasts, e.lifetime.high * 2.2f * gas.lasts};
    const Sizes sizes[] = {{0, size * 0.5f}, {0.3f, size * 1.1f}, {1, size * 2.0f}};
    e.size.set(sizes), e.texture = parts.puff, e.spin = {-0.7f, 0.7f}, e.gravity = {0, gas.rise * 0.5f, 0}, e.turbulence = 0.8f;
    const Colors keys[] = {{0, faded(gas.haze, 0)}, {0.15f, faded(gas.haze, gas.opacity)}, {0.5f, faded(gas.haze, gas.opacity * 0.7f)}, {1, faded(gas.haze, 0)}};
    e.color.set(keys), e.additive = false, e.lit = gas.lit && gas.shine <= 0.0f, e.intensity = gas.shine > 0.0f ? dim(nits) * kBody * gas.shine : 1.0f;
}

// Tongues of fire on this much ground, for a moment
EffectEmitter& flamesOf(EffectDesc& effect, u32 count, f32 wide, f32 high, f32 seconds, f32 nits) {
    constexpr Colors kFlames[] = {{0, {1, 0.24f, 0.002f, 0}}, {0.25f, {1, 0.24f, 0.002f, 1}}, {0.6f, {1, 0.24f, 0.002f, 1}}, {1, {1, 0.24f, 0.002f, 0}}};
    EffectEmitter& e = effect.emitters.emplace();
    e.draw = EffectDraw::Flames, e.additive = false, e.bursts.push({0.0f, count}), e.capacity = count + 2, e.shape = EffectShape::Cone, e.extent = {wide, 0, 0}, e.speed = 0.0f, e.gravity = {};
    e.lifetime = {seconds * 0.6f, seconds}, e.size = high, e.scale = {0.6f, 1.1f}, e.flameWidth = 0.6f, e.color.set(kFlames), e.intensity = nits, e.softness = 0.06f;
    return e;
}

// The ribbon behind what flies: the first emitter. Nothing for kinds that have none
EffectEmitter& ribbonOf(EffectDesc& effect, LinearColor color, f32 wide, f32 seconds, f32 nits, const SpellParts& parts) {
    EffectEmitter& e = still(effect);
    e.draw = EffectDraw::Trails, e.bursts.push({0.0f, 1}), e.capacity = seconds > 0.0f ? 1 : 0, e.lifetime = 8.0f, e.trailTime = max(seconds, 0.05f), e.size = wide * 2.2f, e.texture = parts.band, e.color = color, e.intensity = nits * kBody, e.additive = false; // the picture is soft at its edges
    return e;
}

// For those that loop: something new all the time, behind what flies
EffectEmitter& behind(EffectDesc& effect, f32 perSecond, f32 seconds, f32 wide) {
    EffectEmitter& e = effect.emitters.emplace();
    e.rate = perSecond, e.duration = 1.0f, e.capacity = static_cast<u32>(perSecond * seconds) + 4, e.shape = EffectShape::Sphere, e.extent = {wide, 0, 0}, e.lifetime = {seconds * 0.6f, seconds}, e.speed = {0.1f, 0.6f}, e.gravity = {};
    return e;
}

u8 toByte(f32 value) { return static_cast<u8>(saturate(value) * 255.0f + 0.5f); }
template <typename Alpha>
asset::Image picture(u32 size, Alpha&& alpha) { // of x and y from -1 to 1
    asset::Image out;
    out.width = out.height = size;
    out.pixels.resize(size * size * 4);
    for (u32 y = 0; y < size; ++y) {
        for (u32 x = 0; x < size; ++x) {
            u8* const p = out.at(x, y);
            p[0] = p[1] = p[2] = 255;
            p[3] = toByte(alpha((static_cast<f32>(x) + 0.5f) / static_cast<f32>(size) * 2.0f - 1.0f, (static_cast<f32>(y) + 0.5f) / static_cast<f32>(size) * 2.0f - 1.0f));
        }
    }
    return out;
}
} // namespace

// --- Names and pictures -------------------------------------------------------------------------------------------------------------

SpellKind spellKindNamed(StringView name) {
    for (u32 i = 0; i < static_cast<u32>(SpellKind::Count); ++i) {
        if (name == kNames[i]) return static_cast<SpellKind>(i);
    }
    return SpellKind::Plain;
}
StringView nameOf(SpellKind kind) { return kNames[min(static_cast<u32>(kind), static_cast<u32>(SpellKind::Count) - 1)]; }

asset::Image makeRingPicture(u32 size) {
    return picture(size, [](f32 x, f32 y) {
        const f32 off = (sqrt(x * x + y * y) - 0.82f) / 0.07f;
        return exp(-off * off) + 0.25f * exp(-off * off * 0.12f);
    });
}
asset::Image makeStarPicture(u32 size) {
    return picture(size, [](f32 x, f32 y) {
        const f32 r = sqrt(x * x + y * y), edge = saturate(1.0f - r);
        const f32 rays = exp(-abs(x) * 26.0f) * exp(-abs(y) * 2.6f) + exp(-abs(y) * 26.0f) * exp(-abs(x) * 2.6f);
        return (exp(-r * r * 30.0f) + rays * 0.85f + 0.2f * exp(-r * r * 5.0f)) * edge;
    });
}
asset::Image makeShardPicture(u32 size) {
    return picture(size, [](f32 x, f32 y) {
        const f32 in = 1.0f - (abs(x) * 2.4f + abs(y) * 1.02f); // a diamond, tall and narrow
        return saturate(in * 9.0f) * (0.55f + 0.45f * saturate(1.0f - in * 3.0f)); // brighter along its edges
    });
}
asset::Image makePuffPicture(u32 size) {
    const Noise noise(11);
    return picture(size, [&](f32 x, f32 y) {
        const Vec2 p{x, y};
        const f32 lumps = 0.55f * noise.simplex(p * 1.7f) + 0.3f * noise.simplex(p * 3.6f + Vec2{9, 4}) + 0.15f * noise.simplex(p * 7.5f + Vec2{2, 17});
        const f32 r = sqrt(x * x + y * y) * (1.0f + 0.38f * lumps);
        return smoothstep(1.0f, 0.3f, r + 0.16f) * (0.8f + 0.2f * lumps);
    });
}
asset::Image makeBandPicture(u32 size) {
    // Soft at its edges, and towards its right end, which is the head of a ribbon: that does not begin with a cut
    return picture(size, [](f32 x, f32 y) { return saturate(1.0f - y * y) * saturate(1.0f - y * y) * smoothstep(1.0f, 0.6f, x); });
}
asset::Image makeStreakPicture(u32 size) {
    return picture(size, [](f32 x, f32 y) { return (exp(-x * x * 26.0f) + 0.3f * exp(-x * x * 3.0f) * saturate(1.0f - abs(x))) * smoothstep(1.0f, 0.86f, abs(y)); });
}

bool spellStrikesAtOnce(SpellKind kind) { return kind == SpellKind::Lightning; }
f32 spellLob(SpellKind kind) { return kind == SpellKind::Acid || kind == SpellKind::Poison ? 5.0f : kind == SpellKind::Earth ? 3.0f : 0.0f; }

// --- At the hand --------------------------------------------------------------------------------------------------------------------

EffectDesc makeSpellCharge(const SpellLook& look, const SpellParts& parts) {
    EffectDesc effect;
    effect.loops = true;
    const Stuff m = stuffOf(look);
    const f32 s = look.size, n = kDay * look.nits, round = 0.6f; // seconds, until it begins anew
    const bool dark = look.kind == SpellKind::Shadow, solid = look.kind == SpellKind::Earth || look.kind == SpellKind::Wind || look.kind == SpellKind::Water;
    // A light that grows in the hand
    EffectEmitter& grows = still(effect);
    grows.attached = true, grows.bursts.push({0.0f, 1}), grows.capacity = 1, grows.lifetime = round, grows.intensity = n * (solid ? 0.25f : dark ? 0.7f : 1.0f), grows.softness = 0.08f;
    const Sizes swelling[] = {{0, 0.05f * s}, {0.7f, (dark ? 0.44f : 0.3f) * s}, {1, 0.24f * s}};
    grows.size.set(swelling);
    const Colors lights[] = {{0, faded(dark ? m.mid : m.hot, 0)}, {0.12f, faded(dark ? m.mid : m.hot, 0.9f)}, {1, faded(m.mid, 0.75f)}};
    grows.color.set(lights);
    // And what is drawn into it
    EffectEmitter& drawn = effect.emitters.emplace();
    drawn.attached = true, drawn.rate = 70.0f, drawn.duration = round, drawn.capacity = 48, drawn.shape = EffectShape::Sphere, drawn.extent = {0.4f * s, 0, 0}, drawn.speed = {-1.5f, -0.7f}, drawn.lifetime = {0.2f, 0.32f}, drawn.gravity = {};
    drawn.draw = EffectDraw::Streaks, drawn.stretch = 0.05f, drawn.size = {0.03f * s, 0.012f * s}, drawn.intensity = n * 1.5f;
    const Colors coming[] = {{0, faded(m.mid, 0)}, {0.3f, m.mid}, {1, m.hot}};
    drawn.color.set(coming);
    switch (look.kind) {
    case SpellKind::Fire: {
        EffectEmitter& flame = flamesOf(effect, 0, 0.03f * s, 0.34f * s, 0.5f, kFlame * look.nits);
        flame.attached = true, flame.bursts.clear(), flame.rate = 9.0f, flame.duration = round, flame.capacity = 6, flame.flameWidth = 0.5f;
        EffectEmitter& sparks = behind(effect, 26.0f, 0.6f, 0.05f * s);
        sparks.shape = EffectShape::Cone, sparks.spread = 0.6f, sparks.speed = {0.5f, 1.6f}, sparks.gravity = {0, 1.0f, 0}, sparks.turbulence = 4.0f, sparks.size = {0.018f, 0.005f}, sparks.color = {m.mid, faded(m.deep, 0)}, sparks.intensity = n * 2.0f, sparks.duration = round;
        break;
    }
    case SpellKind::Frost: {
        EffectEmitter& mist = behind(effect, 16.0f, 0.9f, 0.1f * s);
        const Sizes sizes[] = {{0, 0.12f * s}, {1, 0.42f * s}};
        mist.size.set(sizes), mist.texture = parts.puff, mist.gravity = {0, -0.7f, 0}, mist.additive = false, mist.intensity = dim(n) * kBody * 0.9f, mist.duration = round;
        const Colors keys[] = {{0, {0.72f, 0.88f, 1, 0}}, {0.2f, {0.72f, 0.88f, 1, 0.45f}}, {1, {0.72f, 0.88f, 1, 0}}};
        mist.color.set(keys);
        glintsOf(effect, m.hot, 22.0f, round, 0.26f * s, 0.16f * s, n * 2.0f, parts).attached = true;
        break;
    }
    case SpellKind::Lightning: {
        EffectEmitter& crackle = effect.emitters.emplace();
        crackle.attached = true, crackle.rate = 90.0f, crackle.duration = round, crackle.capacity = 16, crackle.shape = EffectShape::Sphere, crackle.extent = {0.03f, 0, 0}, crackle.speed = {3.0f, 9.0f}, crackle.lifetime = {0.03f, 0.07f}, crackle.gravity = {};
        crackle.draw = EffectDraw::Streaks, crackle.stretch = 0.04f, crackle.size = 0.022f * s, crackle.color = {m.hot, faded(m.mid, 0)}, crackle.intensity = n * 4.0f;
        heart(effect, m.hot, 0.5f * s, n * 2.0f, parts.star).scale = {0.4f, 1.4f};
        break;
    }
    case SpellKind::Arcane:
    case SpellKind::Force:
    case SpellKind::Ward: {
        // Circles that close in on the hand, or open from it
        const bool opens = look.kind == SpellKind::Ward;
        EffectEmitter& rings = still(effect);
        rings.attached = true, rings.rate = look.kind == SpellKind::Force ? 9.0f : 6.0f, rings.duration = round, rings.capacity = 6, rings.lifetime = 0.34f, rings.texture = parts.ring, rings.intensity = n * kBody * 2.6f, rings.additive = look.kind == SpellKind::Force, rings.softness = 0.05f;
        rings.size = opens ? LifeCurve<f32>{0.1f * s, 0.7f * s} : LifeCurve<f32>{0.72f * s, 0.1f * s};
        const Colors keys[] = {{0, faded(m.mid, 0)}, {0.3f, faded(m.mid, 0.9f)}, {1, faded(m.hot, opens ? 0.0f : 0.9f)}};
        rings.color.set(keys);
        break;
    }
    case SpellKind::Acid:
    case SpellKind::Poison: {
        EffectEmitter& drips = behind(effect, 20.0f, 0.4f, 0.05f * s);
        drips.speed = {0.0f, 0.4f}, drips.gravity = {0, -6.0f, 0}, drips.draw = EffectDraw::Streaks, drips.stretch = 0.03f, drips.size = {0.04f * s, 0.015f * s}, drips.color = {m.mid, faded(m.mid, 0.3f)}, drips.intensity = n * kBody * 1.5f, drips.additive = false, drips.duration = round;
        EffectEmitter& fumes = behind(effect, 12.0f, 0.8f, 0.08f * s);
        const Sizes sizes[] = {{0, 0.1f * s}, {1, 0.38f * s}};
        fumes.size.set(sizes), fumes.texture = parts.puff, fumes.gravity = {0, 0.6f, 0}, fumes.additive = false, fumes.intensity = dim(n) * kBody * gasOf(look).shine, fumes.duration = round;
        const LinearColor fume = gasOf(look).haze;
        const Colors keys[] = {{0, faded(fume, 0)}, {0.2f, faded(fume, 0.4f)}, {1, faded(fume, 0)}};
        fumes.color.set(keys);
        break;
    }
    case SpellKind::Radiant:
    case SpellKind::Heal:
    case SpellKind::Boon: {
        EffectEmitter& star = heart(effect, m.hot, 0.62f * s, n * 1.6f, parts.star);
        star.rotation = look.kind == SpellKind::Radiant ? EffectRange{0.0f} : EffectRange{0.0f, kTwoPi};
        EffectEmitter& rising = behind(effect, 26.0f, 0.7f, 0.2f * s);
        rising.gravity = {0, 1.6f, 0}, rising.size = {0.04f * s, 0.012f * s}, rising.intensity = n * kBody * 2.0f, rising.additive = false, rising.duration = round;
        comesAndGoes(rising, m.hot, m.mid);
        break;
    }
    case SpellKind::Shadow: {
        // The dark in front of its own light
        EffectEmitter& murk = behind(effect, 26.0f, 0.4f, 0.16f * s);
        murk.attached = true, murk.speed = {-0.5f, -0.1f}, murk.texture = parts.puff, murk.additive = false, murk.spin = {-2.0f, 2.0f}, murk.duration = round;
        const Sizes sizes[] = {{0, 0.3f * s}, {1, 0.12f * s}};
        murk.size.set(sizes);
        const Colors keys[] = {{0, {0, 0, 0, 0}}, {0.3f, {0, 0, 0, 0.8f}}, {1, {0, 0, 0, 0.6f}}};
        murk.color.set(keys);
        break;
    }
    case SpellKind::Earth:
    case SpellKind::Water: {
        const bool wet = look.kind == SpellKind::Water;
        EffectEmitter& bits = behind(effect, 34.0f, 0.3f, 0.42f * s);
        bits.attached = true, bits.speed = {-1.7f, -0.9f}, bits.draw = EffectDraw::Streaks, bits.stretch = 0.02f, bits.size = {0.045f * s, 0.03f * s}, bits.additive = false, bits.lit = true, bits.duration = round;
        const LinearColor bit = wet ? LinearColor{0.75f, 0.86f, 0.95f, 1} : LinearColor{0.34f, 0.29f, 0.23f, 1};
        bits.color = {faded(bit, 0.0f), bit};
        EffectEmitter& dust = behind(effect, 10.0f, 0.7f, 0.12f * s);
        const Sizes sizes[] = {{0, 0.12f * s}, {1, 0.4f * s}};
        dust.size.set(sizes), dust.texture = parts.puff, dust.additive = false, dust.lit = true, dust.duration = round;
        const LinearColor haze = gasOf(look).haze;
        const Colors keys[] = {{0, faded(haze, 0)}, {0.2f, faded(haze, 0.4f)}, {1, faded(haze, 0)}};
        dust.color.set(keys);
        break;
    }
    case SpellKind::Wind: {
        EffectEmitter& wisps = behind(effect, 16.0f, 0.45f, 0.2f * s);
        wisps.speed = {1.0f, 2.2f}, wisps.turbulence = 34.0f, wisps.turbulenceScale = 0.3f, wisps.draw = EffectDraw::Trails, wisps.trailTime = 0.25f, wisps.texture = parts.band, wisps.size = {0.14f * s, 0.05f * s}, wisps.additive = false, wisps.intensity = n * kBody * 2.0f, wisps.duration = round;
        wisps.color = {LinearColor{0.94f, 0.97f, 0.96f, 0.85f}, LinearColor{0.94f, 0.97f, 0.96f, 0}};
        break;
    }
    default: break;
    }
    return effect;
}

// --- On its way ---------------------------------------------------------------------------------------------------------------------

EffectDesc makeSpellFlight(const SpellLook& look, const SpellParts& parts) {
    EffectDesc effect;
    effect.loops = true;
    const Stuff m = stuffOf(look);
    const f32 s = look.size, n = kDay * look.nits;
    switch (look.kind) {
    case SpellKind::Plain: { // as bolts have always been: a little fire that goes along
        ribbonOf(effect, m.mid, 0.0f, 0.0f, 0.0f, parts);
        const EffectDesc flames = makeFlames();
        for (const EffectEmitter& e : flames.emitters) effect.emitters.push(e);
        break;
    }
    case SpellKind::Fire: {
        ribbonOf(effect, faded(m.mid, 0.9f), 0.34f * s, 0.16f, n * 1.2f, parts);
        // The smoke first, so that the fire is in front of it
        EffectEmitter& smoke = behind(effect, 24.0f, 1.0f, 0.1f * s);
        const Sizes rolling[] = {{0, 0.2f * s}, {1, 0.75f * s}};
        smoke.delay = 0.05f, smoke.size.set(rolling), smoke.texture = parts.puff, smoke.spin = {-1.0f, 1.0f}, smoke.gravity = {0, 0.5f, 0}, smoke.additive = false, smoke.lit = true;
        const Colors sooty[] = {{0, {0.05f, 0.045f, 0.04f, 0}}, {0.3f, {0.05f, 0.045f, 0.04f, 0.3f}}, {1, {0.1f, 0.1f, 0.1f, 0}}};
        smoke.color.set(sooty);
        EffectEmitter& tail = behind(effect, 110.0f, 0.44f, 0.07f * s);
        const Sizes sizes[] = {{0, 0.4f * s}, {0.3f, 0.52f * s}, {1, 0.1f * s}};
        tail.size.set(sizes), tail.texture = parts.puff, tail.spin = {-3.0f, 3.0f}, tail.gravity = {0, 0.9f, 0}, tail.turbulence = 4.0f, tail.speed = {0.2f, 1.0f}, tail.intensity = n * kBody * 1.5f, tail.additive = false;
        const Colors burning[] = {{0, faded(m.hot, 0.95f)}, {0.2f, faded(m.mid, 0.9f)}, {0.65f, faded(m.deep, 0.6f)}, {1, {0.25f, 0.01f, 0, 0}}};
        tail.color.set(burning);
        EffectEmitter& sparks = behind(effect, 44.0f, 0.7f, 0.1f * s);
        sparks.speed = {0.5f, 2.6f}, sparks.gravity = {0, -3.0f, 0}, sparks.draw = EffectDraw::Streaks, sparks.stretch = 0.03f, sparks.size = {0.022f, 0.006f}, sparks.color = {m.mid, faded(m.deep, 0)}, sparks.intensity = n * 2.5f;
        heart(effect, m.mid, 0.62f * s, n * kBody * 2.0f).additive = false; // a ball of fire, with a white heart
        heart(effect, m.hot, 0.34f * s, n * 1.5f);
        break;
    }
    case SpellKind::Frost: {
        ribbonOf(effect, faded(toward(m.mid, m.hot, 0.4f), 0.9f), 0.16f * s, 0.25f, n * 1.8f, parts);
        EffectEmitter& mist = behind(effect, 70.0f, 0.9f, 0.06f * s);
        const Sizes sizes[] = {{0, 0.22f * s}, {1, 0.7f * s}};
        mist.size.set(sizes), mist.texture = parts.puff, mist.spin = {-0.8f, 0.8f}, mist.gravity = {0, -0.35f, 0}, mist.additive = false, mist.intensity = dim(n) * kBody * 0.9f;
        const Colors keys[] = {{0, {0.72f, 0.88f, 1, 0}}, {0.12f, {0.72f, 0.88f, 1, 0.5f}}, {1, {0.8f, 0.92f, 1, 0}}};
        mist.color.set(keys);
        EffectEmitter& dust = behind(effect, 56.0f, 0.6f, 0.12f * s);
        const Sizes glinting[] = {{0, 0.02f}, {0.3f, 0.09f * s}, {1, 0.0f}};
        dust.size.set(glinting), dust.texture = parts.star, dust.gravity = {0, -2.0f, 0}, dust.spin = {-3.0f, 3.0f}, dust.color = {m.hot, faded(m.mid, 0.5f)}, dust.intensity = n * 2.2f;
        heart(effect, m.mid, 0.66f * s, n * kBody * 2.0f).additive = false; // the cold around the crystal
        heart(effect, m.hot, 0.8f * s, n * 1.2f, parts.star).rotation = 0.0f;
        break;
    }
    case SpellKind::Lightning: {
        ribbonOf(effect, m.hot, 0.0f, 0.0f, 0.0f, parts);
        EffectEmitter& crackle = behind(effect, 90.0f, 0.07f, 0.03f);
        crackle.speed = {3.0f, 9.0f}, crackle.draw = EffectDraw::Streaks, crackle.stretch = 0.04f, crackle.size = 0.024f * s, crackle.color = {m.hot, faded(m.mid, 0)}, crackle.intensity = n * 4.0f;
        heart(effect, m.hot, 0.5f * s, n * 2.0f, parts.star).scale = {0.4f, 1.4f};
        break;
    }
    case SpellKind::Arcane:
    case SpellKind::Force:
    case SpellKind::Ward: {
        const bool force = look.kind == SpellKind::Force;
        ribbonOf(effect, faded(force ? m.hot : m.mid, force ? 0.5f : 0.95f), (force ? 0.34f : 0.2f) * s, force ? 0.22f : 0.34f, n * 1.8f, parts).additive = force; // a push has no color: it is air that shines
        // Hoops that it leaves behind, and that widen
        EffectEmitter& hoops = still(effect);
        hoops.rate = force ? 13.0f : 10.0f, hoops.duration = 1.0f, hoops.capacity = 8, hoops.lifetime = force ? 0.3f : 0.42f, hoops.texture = parts.ring, hoops.intensity = n * kBody * (force ? 2.0f : 3.0f), hoops.additive = force, hoops.softness = 0.05f;
        hoops.size = force ? LifeCurve<f32>{0.25f * s, 1.15f * s} : LifeCurve<f32>{0.18f * s, 0.8f * s};
        const Colors keys[] = {{0, faded(m.mid, 0)}, {0.15f, faded(force ? m.hot : m.mid, force ? 0.7f : 1.0f)}, {1, faded(m.deep, 0)}};
        hoops.color.set(keys);
        if (!force) {
            EffectEmitter& motes = behind(effect, 60.0f, 0.5f, 0.1f * s);
            motes.speed = {0.3f, 1.4f}, motes.turbulence = 12.0f, motes.turbulenceScale = 0.4f, motes.size = {0.08f * s, 0.02f * s}, motes.color = {m.mid, faded(m.deep, 0)}, motes.intensity = n * kBody * 2.6f, motes.additive = false;
            heart(effect, m.mid, 0.56f * s, n * kBody * 2.0f).additive = false;
        }
        heart(effect, m.hot, (force ? 0.42f : 0.36f) * s, n * (force ? 1.0f : 1.4f));
        break;
    }
    case SpellKind::Acid:
    case SpellKind::Poison: {
        const LinearColor fume = gasOf(look).haze;
        const bool cloud = look.kind == SpellKind::Poison;
        ribbonOf(effect, faded(m.mid, 0.85f), 0.2f * s, 0.16f, n * 1.5f, parts);
        EffectEmitter& fumes = behind(effect, cloud ? 44.0f : 24.0f, cloud ? 1.2f : 0.8f, 0.06f * s);
        const Sizes sizes[] = {{0, 0.2f * s}, {1, (cloud ? 0.8f : 0.5f) * s}};
        fumes.size.set(sizes), fumes.texture = parts.puff, fumes.spin = {-1.0f, 1.0f}, fumes.gravity = {0, 0.3f, 0}, fumes.turbulence = 1.5f, fumes.additive = false, fumes.intensity = dim(n) * kBody * gasOf(look).shine;
        const Colors keys[] = {{0, faded(fume, 0)}, {0.15f, faded(fume, cloud ? 0.5f : 0.36f)}, {1, faded(fume, 0)}};
        fumes.color.set(keys);
        EffectEmitter& drips = behind(effect, 44.0f, 0.45f, 0.06f * s);
        drips.speed = {0.0f, 0.9f}, drips.gravity = {0, -7.0f, 0}, drips.draw = EffectDraw::Streaks, drips.stretch = 0.03f, drips.size = {0.06f * s, 0.02f * s}, drips.color = {m.mid, faded(m.mid, 0.2f)}, drips.intensity = n * kBody * 1.6f, drips.additive = false;
        heart(effect, m.mid, 0.56f * s, n * kBody * 2.0f).additive = false;
        break;
    }
    case SpellKind::Radiant:
    case SpellKind::Heal:
    case SpellKind::Boon: {
        ribbonOf(effect, faded(toward(m.mid, m.hot, 0.5f), 0.9f), 0.18f * s, 0.3f, n * 2.0f, parts);
        EffectEmitter& rays = effect.emitters.emplace();
        rays.attached = true, rays.rate = 40.0f, rays.duration = 1.0f, rays.capacity = 16, rays.shape = EffectShape::Sphere, rays.extent = {0.02f, 0, 0}, rays.speed = {1.0f, 2.6f}, rays.lifetime = {0.14f, 0.24f}, rays.gravity = {};
        rays.draw = EffectDraw::Streaks, rays.stretch = 0.2f, rays.size = 0.03f * s, rays.color = {m.hot, faded(m.mid, 0)}, rays.intensity = n * 1.6f;
        EffectEmitter& motes = behind(effect, 60.0f, 0.8f, 0.1f * s);
        motes.speed = {0.2f, 1.0f}, motes.gravity = {0, -1.2f, 0}, motes.size = {0.05f * s, 0.012f * s}, motes.color = {m.mid, faded(m.mid, 0)}, motes.intensity = n * kBody * 2.4f, motes.additive = false;
        heart(effect, m.mid, 0.5f * s, n * kBody * 2.4f).additive = false;
        heart(effect, m.hot, 0.9f * s, n * 1.6f, parts.star).rotation = 0.0f;
        break;
    }
    case SpellKind::Shadow: {
        ribbonOf(effect, faded(m.mid, 0.9f), 0.14f * s, 0.34f, n * 1.8f, parts);
        heart(effect, m.mid, 0.7f * s, n * kBody * 2.2f).additive = false; // the rim: the dark ball is in front of its middle
        EffectEmitter& murk = behind(effect, 90.0f, 0.8f, 0.05f * s);
        const Sizes sizes[] = {{0, 0.32f * s}, {0.4f, 0.5f * s}, {1, 0.2f * s}};
        murk.size.set(sizes), murk.texture = parts.puff, murk.spin = {-2.0f, 2.0f}, murk.turbulence = 2.0f, murk.additive = false;
        const Colors keys[] = {{0, {0, 0, 0, 0.75f}}, {0.5f, {0.004f, 0, 0.01f, 0.55f}}, {1, {0.01f, 0, 0.02f, 0}}};
        murk.color.set(keys);
        EffectEmitter& motes = behind(effect, 40.0f, 0.6f, 0.2f * s);
        motes.speed = {0.2f, 1.0f}, motes.turbulence = 8.0f, motes.turbulenceScale = 0.4f, motes.size = {0.055f * s, 0.012f * s}, motes.color = {m.hot, faded(m.mid, 0)}, motes.intensity = n * kBody * 2.2f, motes.additive = false;
        break;
    }
    case SpellKind::Earth:
    case SpellKind::Water: {
        const bool wet = look.kind == SpellKind::Water;
        const LinearColor haze = gasOf(look).haze;
        ribbonOf(effect, faded(toward(m.mid, m.hot, 0.5f), 0.8f), 0.24f * s, wet ? 0.2f : 0.0f, n * 1.6f, parts);
        EffectEmitter& dust = behind(effect, 60.0f, 0.9f, 0.08f * s);
        const Sizes sizes[] = {{0, 0.3f * s}, {1, 0.85f * s}};
        dust.size.set(sizes), dust.texture = parts.puff, dust.spin = {-1.0f, 1.0f}, dust.gravity = {0, wet ? -0.8f : 0.1f, 0}, dust.additive = false, dust.lit = true;
        const Colors keys[] = {{0, faded(haze, 0)}, {0.15f, faded(haze, 0.6f)}, {1, faded(haze, 0)}};
        dust.color.set(keys);
        EffectEmitter& bits = behind(effect, 44.0f, 0.6f, 0.1f * s);
        bits.speed = {0.2f, 1.4f}, bits.gravity = {0, -8.0f, 0}, bits.draw = EffectDraw::Streaks, bits.stretch = 0.02f, bits.size = {0.05f * s, 0.03f * s}, bits.additive = false, bits.lit = true;
        const LinearColor bit = wet ? LinearColor{0.78f, 0.88f, 0.96f, 1} : LinearColor{0.3f, 0.26f, 0.2f, 1};
        bits.color = {bit, faded(bit, 0)};
        if (wet) heart(effect, toward(m.mid, m.hot, 0.4f), 0.56f * s, n * kBody * 1.8f).additive = false;
        else heart(effect, m.mid, 0.3f * s, n * 0.12f); // so that it is seen at night
        break;
    }
    case SpellKind::Wind: {
        // Air has no color. What is seen of it: pale streamers that curl, a breath of haze, and what it has picked up
        ribbonOf(effect, LinearColor{0.94f, 0.97f, 0.96f, 0.7f}, 0.22f * s, 0.3f, n * 2.0f, parts);
        EffectEmitter& air = behind(effect, 44.0f, 0.7f, 0.15f * s);
        const Sizes sizes[] = {{0, 0.4f * s}, {1, 1.1f * s}};
        air.size.set(sizes), air.texture = parts.puff, air.spin = {-2.0f, 2.0f}, air.additive = false, air.intensity = dim(n) * kBody * 1.5f;
        const Colors keys[] = {{0, {0.9f, 0.95f, 0.94f, 0}}, {0.2f, {0.9f, 0.95f, 0.94f, 0.4f}}, {1, {0.9f, 0.95f, 0.94f, 0}}};
        air.color.set(keys);
        EffectEmitter& wisps = behind(effect, 34.0f, 0.55f, 0.25f * s);
        wisps.speed = {1.0f, 3.0f}, wisps.turbulence = 44.0f, wisps.turbulenceScale = 0.4f, wisps.draw = EffectDraw::Trails, wisps.trailTime = 0.3f, wisps.texture = parts.band, wisps.size = {0.2f * s, 0.06f * s}, wisps.additive = false, wisps.intensity = n * kBody * 2.0f;
        wisps.color = {LinearColor{0.95f, 0.98f, 0.97f, 0.9f}, LinearColor{0.95f, 0.98f, 0.97f, 0}};
        EffectEmitter& bits = behind(effect, 44.0f, 0.7f, 0.3f * s);
        bits.speed = {0.5f, 2.0f}, bits.turbulence = 20.0f, bits.turbulenceScale = 0.5f, bits.draw = EffectDraw::Streaks, bits.stretch = 0.03f, bits.size = {0.06f * s, 0.03f * s}, bits.additive = false, bits.lit = true;
        bits.color = {LinearColor{0.36f, 0.42f, 0.16f, 1}, LinearColor{0.4f, 0.32f, 0.14f, 0}}; // leaves
        break;
    }
    default: break;
    }
    return effect;
}

// --- Where it lands -----------------------------------------------------------------------------------------------------------------

EffectDesc makeSpellImpact(const SpellLook& look, f32 blast, const SpellParts& parts) {
    if (look.kind == SpellKind::Plain) return makeSparkBurst();
    EffectDesc effect;
    const Stuff m = stuffOf(look);
    const Gas gas = gasOf(look);
    const f32 n = kDay * look.nits, wide = max(blast, 0.0f);
    const f32 g = (wide > 0.0f ? clamp(wide / 2.5f, 1.25f, 2.6f) : 1.0f) * look.size; // how large its middle is
    const u32 crowd = static_cast<u32>(26.0f * g);
    // What all that cover ground have: it rolls out along it
    const auto rollsOut = [&](f32 size) {
        if (wide <= 0.0f) return;
        EffectEmitter shaped;
        shaped.bursts.push({0.0f, min(static_cast<u32>(26.0f + 10.0f * wide), 80u)}), shaped.capacity = 80, shaped.shape = EffectShape::Ring, shaped.extent = {0.3f, 0, 0}, shaped.offset = {0, 0.2f, 0};
        shaped.speed = {wide * 3.6f, wide * 4.6f}, shaped.drag = 4.5f, shaped.lifetime = {0.4f, 0.75f}, shaped.softness = 0.12f;
        addGas(effect, gas, shaped, size, n, parts);
    };
    switch (look.kind) {
    case SpellKind::Fire: {
        flashOf(effect, m.hot, 2.6f * g, n * 2.5f, 0.11f);
        EffectEmitter shaped;
        shaped.bursts.push({0.0f, crowd}), shaped.capacity = crowd, shaped.shape = EffectShape::Sphere, shaped.extent = {0.25f * g, 0, 0}, shaped.speed = {1.0f, 5.0f * g}, shaped.drag = 3.0f, shaped.lifetime = {0.35f, 0.8f};
        addGas(effect, gas, shaped, 1.0f * g, n, parts);
        rollsOut(0.8f);
        EffectEmitter& sparks = sparksOf(effect, m.hot, m.deep, static_cast<u32>(60.0f * g), 9.0f, 1.3f, n * 3.0f);
        sparks.gravity = {0, -7.0f, 0}, sparks.collision = EffectCollision::World, sparks.bounce = 0.45f;
        // What is left of it: embers that drift, and for a blast a few flames on the ground
        EffectEmitter& embers = motesOf(effect, m.mid, m.deep, static_cast<u32>(24.0f * g), max(0.6f * g, wide * 0.6f), 2.2f, n * 2.0f);
        embers.size = {0.035f, 0.01f};
        flamesOf(effect, wide > 0.0f ? min(5u + static_cast<u32>(wide * 2.0f), 12u) : 3u, max(wide * 0.6f, 0.15f), wide > 0.0f ? 0.9f : 1.1f * g, wide > 0.0f ? 1.6f : 0.7f, kFlame * look.nits);
        break;
    }
    case SpellKind::Frost: {
        flashOf(effect, m.hot, 2.0f * g, n * 1.8f, 0.12f);
        // Splinters of ice, bright ones and solid ones
        EffectEmitter& shards = sparksOf(effect, m.hot, m.mid, static_cast<u32>(34.0f * g), 8.0f, 0.7f, n * 2.5f);
        shards.texture = parts.shard, shards.size = {0.09f, 0.04f}, shards.stretch = 0.02f, shards.gravity = {0, -6.0f, 0}, shards.drag = 1.6f;
        EffectEmitter& ice = bitsOf(effect, {0.86f, 0.94f, 1, 1}, static_cast<u32>(26.0f * g), 0.07f, 7.0f, 1.1f);
        ice.texture = parts.shard, ice.stretch = 0.02f;
        hazeOf(effect, gas.haze, gas.opacity, static_cast<u32>(14.0f * g), 1.0f * g, 0.4f * g, 2.4f, true, parts, dim(n) * kBody * gas.shine).gravity = {0, -0.15f, 0};
        rollsOut(0.9f);
        glintsOf(effect, m.hot, 30.0f, 1.2f, max(0.7f * g, wide * 0.7f), 0.2f, n * 2.5f, parts);
        break;
    }
    case SpellKind::Lightning: {
        flashOf(effect, m.hot, 3.4f * g, n * 4.0f, 0.08f);
        flashOf(effect, m.mid, 2.2f * g, n * 2.5f, 0.1f).delay = 0.1f;
        EffectEmitter& star = flashOf(effect, m.hot, 3.0f * g, n * 3.0f, 0.16f);
        star.texture = parts.star;
        EffectEmitter& sparks = sparksOf(effect, m.hot, m.mid, static_cast<u32>(64.0f * g), 14.0f, 0.36f, n * 5.0f);
        sparks.drag = 3.0f, sparks.gravity = {0, -4.0f, 0};
        hazeOf(effect, {0.2f, 0.2f, 0.22f, 1}, 0.25f, 6, 0.7f * g, 0.2f, 1.4f, true, parts).gravity = {0, 0.6f, 0};
        rollsOut(0.6f);
        break;
    }
    case SpellKind::Arcane:
    case SpellKind::Ward: {
        flashOf(effect, m.hot, 2.0f * g, n * 2.0f, 0.12f);
        ringsOf(effect, m.hot, m.mid, 3, 0.25f * g, 2.6f * g, 0.45f, n * 2.0f, parts);
        wispsOf(effect, m.mid, m.deep, static_cast<u32>(12.0f * g), 7.0f, 0.8f, 26.0f, n * 2.2f, parts);
        glintsOf(effect, m.hot, 34.0f, 0.9f, max(0.7f * g, wide * 0.7f), 0.16f, n * 2.0f, parts);
        rollsOut(0.7f);
        break;
    }
    case SpellKind::Force: {
        flashOf(effect, m.hot, 1.6f * g, n * 1.2f, 0.09f);
        ringsOf(effect, m.hot, m.mid, 3, 0.3f * g, 3.6f * g, 0.32f, n * 3.0f, parts).additive = true;
        hazeOf(effect, gas.haze, gas.opacity * 1.4f, static_cast<u32>(16.0f * g), 1.0f * g, 0.3f * g, 1.4f, true, parts).speed = {1.0f, 4.0f};
        sparksOf(effect, m.hot, m.mid, static_cast<u32>(20.0f * g), 10.0f, 0.3f, n * 1.5f).drag = 4.0f;
        rollsOut(0.8f);
        break;
    }
    case SpellKind::Acid:
    case SpellKind::Poison: {
        const bool cloud = look.kind == SpellKind::Poison;
        const f32 pool = max(wide * 0.7f, 0.5f * g);
        flashOf(effect, m.mid, 1.7f * g, n * kBody * 2.0f, 0.14f).additive = false;
        // It bursts, and splashes
        EffectEmitter burst;
        burst.bursts.push({0.0f, static_cast<u32>(14.0f * g)}), burst.capacity = 40, burst.shape = EffectShape::Sphere, burst.extent = {0.2f * g, 0, 0}, burst.speed = {0.8f, 3.6f * g}, burst.drag = 3.0f, burst.lifetime = {0.4f, 0.8f};
        Gas liquid;
        liquid.from = m.hot, liquid.body = m.mid, liquid.to = m.mid, liquid.rise = -1.0f;
        addGas(effect, liquid, burst, 0.9f * g, n * 1.8f, parts);
        EffectEmitter& drops = sparksOf(effect, m.hot, m.mid, static_cast<u32>((cloud ? 20.0f : 44.0f) * g), 6.5f, 1.0f, n * kBody * 1.8f);
        drops.additive = false, drops.shape = EffectShape::Cone, drops.spread = 1.25f, drops.gravity = {0, -9.8f, 0}, drops.size = {0.06f, 0.025f}, drops.collision = EffectCollision::World, drops.bounce = 0.15f, drops.friction = 0.8f;
        // And what hangs there, for much longer
        EffectEmitter& fumes = hazeOf(effect, gas.haze, gas.opacity, static_cast<u32>((cloud ? 26.0f : 14.0f) * g), (cloud ? 1.3f : 0.9f) * g, pool, cloud ? 4.0f : 2.8f, true, parts, dim(n) * kBody * gas.shine);
        fumes.gravity = {0, cloud ? 0.05f : 0.35f, 0}, fumes.turbulence = 1.2f;
        EffectEmitter& more = hazeOf(effect, gas.haze, gas.opacity * 0.8f, 0, 1.0f * g, pool, cloud ? 3.0f : 2.0f, true, parts, dim(n) * kBody * gas.shine);
        more.bursts.clear(), more.rate = cloud ? 9.0f : 5.0f, more.duration = 1.6f, more.capacity = 24, more.offset = {0, 0.2f, 0};
        // Bubbles that burst, or spores that glow in the cloud
        EffectEmitter& seethes = still(effect);
        seethes.rate = 30.0f, seethes.duration = cloud ? 2.4f : 1.6f, seethes.capacity = 24, seethes.shape = EffectShape::Cone, seethes.extent = {pool, 0, 0}, seethes.spread = 0.5f, seethes.speed = {0.2f, 0.9f}, seethes.lifetime = {0.25f, 0.6f};
        seethes.size = {0.07f, 0.0f}, seethes.color = {m.hot, faded(m.mid, 0.4f)}, seethes.intensity = n * kBody * 2.0f, seethes.additive = false, seethes.offset = {0, cloud ? 0.5f : 0.05f, 0};
        break;
    }
    case SpellKind::Radiant:
    case SpellKind::Heal:
    case SpellKind::Boon: {
        flashOf(effect, m.hot, 2.4f * g, n * 2.6f, 0.12f);
        EffectEmitter& star = flashOf(effect, m.hot, 3.6f * g, n * 2.4f, 0.26f);
        star.texture = parts.star, star.rotation = 0.0f;
        EffectEmitter& rays = sparksOf(effect, m.hot, m.mid, static_cast<u32>(26.0f * g), 13.0f, 0.3f, n * 2.4f);
        rays.stretch = 0.12f, rays.size = {0.045f, 0.01f}, rays.gravity = {}, rays.drag = 2.0f;
        // Light from above
        EffectEmitter& column = effect.emitters.emplace();
        column.bursts.push({0.0f, 16}), column.capacity = 16, column.shape = EffectShape::Cone, column.extent = {0.3f * g, 0, 0}, column.spread = 0.04f, column.speed = {7.0f, 15.0f}, column.lifetime = {0.25f, 0.5f}, column.gravity = {}, column.drag = 1.5f;
        column.draw = EffectDraw::Streaks, column.stretch = 0.22f, column.size = 0.09f, column.color = {faded(m.hot, 0.8f), faded(m.mid, 0)}, column.intensity = n * 1.4f;
        motesOf(effect, m.hot, m.mid, static_cast<u32>(30.0f * g), max(0.6f * g, wide * 0.6f), 1.6f, n * 1.8f).gravity = {0, 1.0f, 0};
        rollsOut(0.7f);
        break;
    }
    case SpellKind::Shadow: {
        ringsOf(effect, m.hot, m.mid, 2, 0.3f * g, 2.8f * g, 0.42f, n * 1.6f, parts);
        flashOf(effect, m.mid, 2.2f * g, n * kBody * 2.0f, 0.18f).additive = false;
        hazeOf(effect, gas.haze, gas.opacity, static_cast<u32>(18.0f * g), 1.1f * g, 0.3f * g, 1.6f, false, parts, dim(n) * kBody * gas.shine).speed = {0.5f, 2.5f};
        wispsOf(effect, m.mid, m.mid, static_cast<u32>(12.0f * g), 6.0f, 0.9f, 22.0f, n * 2.0f, parts);
        motesOf(effect, m.hot, m.mid, static_cast<u32>(20.0f * g), max(0.6f * g, wide * 0.6f), 1.8f, n * 1.5f);
        rollsOut(0.9f);
        break;
    }
    case SpellKind::Earth: {
        EffectEmitter& chips = bitsOf(effect, {0.33f, 0.29f, 0.23f, 1}, static_cast<u32>(60.0f * g), 0.09f, 8.0f, 1.2f);
        chips.gravity = {0, -9.8f, 0};
        if (parts.stone != kInvalidMesh) {
            EffectEmitter& stones = effect.emitters.emplace();
            stones.bursts.push({0.0f, static_cast<u32>(7.0f * g)}), stones.capacity = 16, stones.shape = EffectShape::Cone, stones.spread = 1.1f, stones.extent = {0.2f * g, 0, 0}, stones.speed = {3.0f, 7.5f}, stones.lifetime = {1.3f, 2.2f}, stones.spin = {-9.0f, 9.0f};
            const Sizes sizes[] = {{0, 0.16f}, {0.8f, 0.16f}, {1, 0.0f}};
            stones.size.set(sizes), stones.scale = {0.5f, 1.3f}, stones.draw = EffectDraw::Meshes, stones.mesh = parts.stone, stones.material = parts.rock, stones.castShadows = false;
            stones.collision = EffectCollision::World, stones.bounce = 0.35f, stones.friction = 0.5f;
        }
        hazeOf(effect, gas.haze, gas.opacity, static_cast<u32>(24.0f * g), 1.5f * g, 0.4f * g, 2.2f, true, parts, dim(n) * kBody * gas.shine).speed = {0.5f, 3.0f};
        rollsOut(1.0f);
        break;
    }
    case SpellKind::Wind: {
        EffectEmitter& bits = bitsOf(effect, {0.8f, 0.82f, 0.74f, 1}, static_cast<u32>(50.0f * g), 0.035f, 10.0f, 0.7f);
        bits.stretch = 0.04f, bits.drag = 2.0f, bits.gravity = {0, -1.0f, 0}, bits.turbulence = 20.0f;
        wispsOf(effect, {0.94f, 0.97f, 0.96f, 0.85f}, {0.94f, 0.97f, 0.96f, 0}, static_cast<u32>(20.0f * g), 9.0f, 0.8f, 30.0f, n * 2.0f, parts).size = {0.24f, 0.06f};
        hazeOf(effect, gas.haze, gas.opacity, static_cast<u32>(12.0f * g), 1.0f * g, 0.4f * g, 1.2f, true, parts, dim(n) * kBody * gas.shine).speed = {1.0f, 4.0f};
        rollsOut(0.9f);
        break;
    }
    case SpellKind::Water: {
        effect = makeSplash(0.85f * g);
        rollsOut(0.8f);
        break;
    }
    default: break;
    }
    return effect;
}

// --- On those it is for --------------------------------------------------------------------------------------------------------------

EffectDesc makeSpellAura(const SpellLook& look, f32 tall, const SpellParts& parts) {
    EffectDesc effect;
    const Stuff m = stuffOf(look);
    const f32 n = kDay * look.nits, s = look.size;
    // A circle on the ground
    const auto circle = [&](f32 radius, u32 count, f32 seconds) -> EffectEmitter& {
        EffectEmitter& e = still(effect);
        e.bursts.push({0.0f, count}), e.capacity = count, e.shape = EffectShape::Ring, e.extent = {radius * s, 0, 0}, e.offset = {0, 0.06f, 0}, e.speed = {-0.04f, 0.04f}, e.gravity = {0, 0.2f, 0}, e.lifetime = {seconds * 0.7f, seconds};
        e.size = {0.15f, 0.05f}, e.intensity = n * kBody * 2.6f, e.additive = false, e.softness = 0.03f;
        comesAndGoes(e, m.mid, m.hot);
        return e;
    };
    // A soft light around the whole body
    const auto glow = [&](f32 most, f32 seconds) {
        EffectEmitter& e = still(effect);
        e.bursts.push({0.0f, 1}), e.capacity = 1, e.offset = {0, tall * 0.5f, 0}, e.lifetime = seconds, e.size = {tall * 1.0f, tall * 1.5f}, e.intensity = n * kBody * 1.6f, e.additive = false;
        const Colors keys[] = {{0, faded(m.mid, 0)}, {0.25f, faded(m.mid, most * 1.3f)}, {1, faded(m.mid, 0)}};
        e.color.set(keys);
    };
    switch (look.kind) {
    case SpellKind::Ward: {
        circle(0.85f, 80, 1.5f);
        circle(0.6f, 50, 1.3f);
        // A shell around the body: its outline, and glints all over it
        EffectEmitter& shell = still(effect);
        shell.bursts.push({0.0f, 1}), shell.bursts.push({0.25f, 1}), shell.capacity = 2, shell.offset = {0, tall * 0.5f, 0}, shell.lifetime = 1.0f, shell.texture = parts.ring, shell.rotation = 0.0f, shell.intensity = n * kBody * 2.0f, shell.additive = false, shell.softness = 0.05f;
        const Sizes sizes[] = {{0, tall * 0.9f}, {0.3f, tall * 1.3f}, {1, tall * 1.42f}};
        shell.size.set(sizes);
        const Colors keys[] = {{0, faded(m.mid, 0)}, {0.2f, faded(m.hot, 0.8f)}, {1, faded(m.mid, 0)}};
        shell.color.set(keys);
        EffectEmitter& glints = glintsOf(effect, m.hot, 40.0f, 1.0f, tall * 0.55f, 0.3f, n * 2.0f, parts);
        glints.offset = {0, tall * 0.5f, 0};
        glow(0.3f, 1.1f);
        break;
    }
    case SpellKind::Boon: {
        circle(0.5f, 40, 0.9f);
        // Ribbons that wind upwards around the body
        EffectEmitter& ribbons = effect.emitters.emplace();
        ribbons.bursts.push({0.0f, 8}), ribbons.bursts.push({0.2f, 6}), ribbons.capacity = 14, ribbons.shape = EffectShape::Ring, ribbons.extent = {0.45f * s, 0, 0}, ribbons.offset = {0, 0.1f, 0}, ribbons.speed = {-0.4f, 0.1f}, ribbons.lifetime = {0.8f, 1.1f};
        ribbons.gravity = {0, 3.6f, 0}, ribbons.turbulence = 16.0f, ribbons.turbulenceScale = 0.45f, ribbons.drag = 1.2f, ribbons.draw = EffectDraw::Trails, ribbons.trailTime = 0.7f, ribbons.texture = parts.band, ribbons.size = {0.34f, 0.12f};
        ribbons.color = {toward(m.mid, m.hot, 0.3f), faded(m.mid, 0.5f)}, ribbons.intensity = n * kBody * 3.2f, ribbons.additive = false;
        EffectEmitter& rising = effect.emitters.emplace();
        rising.rate = 60.0f, rising.duration = 0.8f, rising.capacity = 56, rising.shape = EffectShape::Cone, rising.extent = {0.45f * s, 0, 0}, rising.spread = 0.05f, rising.speed = {1.0f, 2.4f}, rising.lifetime = {0.5f, 0.9f}, rising.gravity = {};
        rising.size = {0.09f, 0.02f}, rising.intensity = n * kBody * 2.6f, rising.additive = false;
        comesAndGoes(rising, m.mid, m.hot, 0.9f);
        EffectEmitter& glints = glintsOf(effect, m.hot, 40.0f, 1.0f, 0.55f, 0.32f, n * 2.0f, parts);
        glints.offset = {0, tall * 0.75f, 0};
        glow(0.3f, 1.0f);
        break;
    }
    case SpellKind::Radiant: {
        // A star over the head, and what falls from it
        EffectEmitter& star = still(effect);
        star.bursts.push({0.0f, 1}), star.capacity = 1, star.offset = {0, tall + 0.35f, 0}, star.lifetime = 1.3f, star.texture = parts.star, star.rotation = 0.0f, star.intensity = n * 2.0f;
        const Sizes sizes[] = {{0, 0.1f}, {0.2f, 1.9f * s}, {0.8f, 1.3f * s}, {1, 0.0f}};
        star.size.set(sizes), star.color = {m.hot, faded(m.hot, 0.7f)};
        EffectEmitter& falls = effect.emitters.emplace();
        falls.rate = 50.0f, falls.duration = 1.0f, falls.capacity = 60, falls.shape = EffectShape::Sphere, falls.extent = {0.3f, 0, 0}, falls.offset = {0, tall + 0.3f, 0}, falls.speed = {0.2f, 0.9f}, falls.lifetime = {0.6f, 1.1f}, falls.gravity = {0, -1.6f, 0};
        falls.size = {0.08f, 0.02f}, falls.color = {m.mid, faded(m.mid, 0)}, falls.intensity = n * kBody * 2.4f, falls.additive = false;
        circle(0.6f, 40, 1.2f);
        glow(0.2f, 1.2f);
        break;
    }
    default: { // healing, and whatever else is kind: light that rises around them
        circle(0.55f, 50, 1.3f);
        EffectEmitter& column = effect.emitters.emplace();
        column.rate = 70.0f, column.duration = 0.8f, column.capacity = 64, column.shape = EffectShape::Cone, column.extent = {0.42f * s, 0, 0}, column.spread = 0.03f, column.speed = {1.4f, 3.0f}, column.lifetime = {0.5f, 0.85f}, column.gravity = {};
        column.draw = EffectDraw::Streaks, column.stretch = 0.16f, column.size = 0.09f, column.intensity = n * kBody * 2.4f, column.additive = false;
        comesAndGoes(column, m.mid, m.hot, 0.85f);
        EffectEmitter& glints = glintsOf(effect, m.hot, 40.0f, 1.1f, 0.55f, 0.32f, n * 2.0f, parts);
        glints.offset = {0, tall * 0.55f, 0}, glints.gravity = {0, 0.8f, 0};
        glow(0.3f, 1.2f);
        break;
    }
    }
    return effect;
}

// --- Out along the ground, and forward ----------------------------------------------------------------------------------------------

EffectDesc makeSpellWave(const SpellLook& look, f32 reach, const SpellParts& parts) {
    EffectDesc effect;
    const Stuff m = stuffOf(look);
    const Gas gas = gasOf(look);
    const f32 n = kDay * look.nits, far = clamp(reach, 1.0f, 14.0f);
    const bool kind = look.kind == SpellKind::Heal || look.kind == SpellKind::Boon || look.kind == SpellKind::Ward;
    EffectEmitter shaped;
    shaped.bursts.push({0.0f, min(static_cast<u32>(34.0f + 12.0f * far), 130u)}), shaped.capacity = 130, shaped.shape = EffectShape::Ring, shaped.extent = {0.5f, 0, 0}, shaped.offset = {0, 0.25f, 0};
    shaped.speed = {far * 4.2f, far * 4.8f}, shaped.drag = 4.5f, shaped.lifetime = {0.5f, 0.8f}, shaped.softness = 0.12f;
    if (kind) { // what is meant well goes softly, and leaves lights that rise where it has been
        EffectEmitter& ring = effect.emitters.push(shaped);
        ring.size = {0.18f, 0.05f}, ring.intensity = n * kBody * 2.4f, ring.additive = false, ring.gravity = {0, 0.4f, 0};
        comesAndGoes(ring, m.hot, m.mid);
        EffectEmitter& rising = effect.emitters.emplace();
        rising.delay = 0.15f, rising.bursts.push({0.0f, min(static_cast<u32>(20.0f + 8.0f * far), 80u)}), rising.capacity = 80, rising.shape = EffectShape::Cone, rising.extent = {far, 0, 0}, rising.spread = 0.1f, rising.speed = {0.4f, 1.4f}, rising.lifetime = {0.8f, 1.6f}, rising.gravity = {0, 0.6f, 0};
        rising.size = {0.06f, 0.015f}, rising.intensity = n * kBody * 2.4f, rising.additive = false;
        comesAndGoes(rising, m.hot, m.mid);
        glintsOf(effect, m.hot, 30.0f, 1.0f, far * 0.6f, 0.2f, n * 2.0f, parts).offset = {0, 0.9f, 0};
    } else {
        if (gas.glows) flashOf(effect, m.hot, 2.2f, n * 1.6f, 0.12f).offset = {0, 1.0f, 0};
        addGas(effect, gas, shaped, 0.9f, n, parts);
        // Sparks ahead of it, or stones that jump where it passes
        EffectEmitter& front = effect.emitters.push(shaped);
        front.speed = {far * 4.8f, far * 5.4f}, front.draw = EffectDraw::Streaks, front.stretch = 0.03f, front.size = {0.03f, 0.01f}, front.lifetime = {0.3f, 0.6f};
        if (gas.glows) front.color = {m.hot, faded(m.mid, 0)}, front.intensity = n * 2.5f;
        else front.color = {faded(gas.haze, 1.0f), faded(gas.haze, 0)}, front.additive = false, front.lit = true, front.size = {0.05f, 0.03f}, front.gravity = {0, -3.0f, 0};
        if (look.kind == SpellKind::Earth) {
            EffectEmitter& jump = bitsOf(effect, {0.33f, 0.29f, 0.23f, 1}, min(static_cast<u32>(20.0f + 8.0f * far), 80u), 0.08f, 5.0f, 1.2f);
            jump.shape = EffectShape::Cone, jump.extent = {far, 0, 0}, jump.spread = 0.3f, jump.gravity = {0, -9.8f, 0}, jump.delay = 0.1f;
        }
    }
    return effect;
}

EffectDesc makeSpellBreath(const SpellLook& look, f32 reach, const SpellParts& parts) {
    EffectDesc effect;
    const Stuff m = stuffOf(look);
    const Gas gas = gasOf(look);
    const f32 n = kDay * look.nits, far = clamp(reach, 2.0f, 20.0f);
    EffectEmitter shaped;
    shaped.rate = 150.0f, shaped.duration = 0.45f, shaped.capacity = 90, shaped.shape = EffectShape::Cone, shaped.extent = {0.1f, 0, 0}, shaped.spread = 0.2f;
    shaped.speed = {far * 2.3f, far * 3.3f}, shaped.drag = 2.6f, shaped.lifetime = {0.5f, 0.85f};
    addGas(effect, gas, shaped, 0.45f + far * 0.09f, n, parts);
    EffectEmitter& front = effect.emitters.push(shaped);
    front.rate = 110.0f, front.capacity = 70, front.spread = 0.26f, front.speed = {far * 2.8f, far * 3.8f}, front.draw = EffectDraw::Streaks, front.stretch = 0.03f, front.size = {0.035f, 0.01f}, front.lifetime = {0.35f, 0.7f};
    if (gas.glows) front.color = {m.hot, faded(m.mid, 0)}, front.intensity = n * 2.5f;
    else front.color = {faded(gas.haze, 1.0f), faded(gas.haze, 0)}, front.additive = false, front.lit = true, front.size = {0.05f, 0.03f}, front.gravity = {0, -2.0f, 0};
    if (look.kind == SpellKind::Frost) {
        front.texture = parts.shard, front.size = {0.09f, 0.04f}, front.stretch = 0.02f;
    }
    return effect;
}

// --- Lightning ----------------------------------------------------------------------------------------------------------------------

EffectDesc makeSpellBeam(const SpellLook& look, const SpellParts& parts) {
    EffectDesc effect;
    const Stuff m = stuffOf(look);
    const f32 n = kDay * look.nits;
    for (u32 i = 0; i < 2; ++i) { // the line itself, and the glow around it
        EffectEmitter& e = still(effect);
        e.capacity = 140, e.lifetime = i ? 0.09f : 0.07f, e.draw = EffectDraw::Streaks, e.stretch = kBeamStretch, e.texture = i ? kSoftDot : parts.streak, e.softness = 0.05f;
        e.size = (i ? 0.7f : 0.16f) * look.size, e.intensity = n * (i ? 1.2f : 8.0f);
        const LinearColor color = i ? m.mid : m.hot;
        const Colors keys[] = {{0, faded(color, 0)}, {0.02f, faded(color, i ? 0.5f : 1.0f)}, {0.6f, faded(color, i ? 0.4f : 1.0f)}, {1, faded(color, 0)}};
        e.color.set(keys);
    }
    return effect;
}

void addSpellBeam(ParticleEffects& effects, EffectId beam, Vec3 from, Vec3 to, u32 luck) {
    Pcg32 random(luck * 0x9E3779B97F4A7C15ull + 7);
    const Vec3 whole = to - from;
    const f32 far = length(whole);
    if (far < 0.05f) return;
    const Vec3 along = whole / far, up = abs(along.y) > 0.9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}, side = normalize(cross(along, up)), over = cross(side, along);
    const auto piece = [&](Vec3 a, Vec3 b, f32 wait, f32 thick) {
        const Vec3 velocity = (b - a) * (1.0f / kBeamStretch);
        for (u32 e = 0; e < 2; ++e) {
            if (EffectParticle* const p = effects.spawn(beam, e, (a + b) * 0.5f, velocity)) p->age = -wait, p->scale = thick;
        }
    };
    const auto wander = [&](f32 much) { return side * random.nextFloat(-much, much) + over * random.nextFloat(-much, much); };
    const u32 pieces = clamp(static_cast<u32>(far / 0.8f), 4u, 18u);
    for (u32 time = 0; time < 4; ++time) { // it jumps to a new way four times
        const f32 wait = 0.055f * static_cast<f32>(time), wild = min(0.14f + far * 0.035f, 0.55f);
        Vec3 before = from;
        const u32 forkAt = 1 + random.nextU32() % (pieces - 1), forkToo = 1 + random.nextU32() % (pieces - 1);
        for (u32 i = 1; i <= pieces; ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(pieces);
            const Vec3 here = i == pieces ? to : from + whole * t + wander(wild * sin(t * kPi) + 0.06f);
            piece(before, here, wait, 1.0f);
            if ((i == forkAt || i == forkToo) && time < 3) { // a fork that goes its own way, and thins out
                Vec3 at = here, way = normalize(along + wander(0.9f));
                for (u32 k = 0; k < 3; ++k) {
                    const Vec3 next = at + way * random.nextFloat(0.3f, 0.7f) * min(far * 0.2f, 1.6f) + wander(0.12f);
                    piece(at, next, wait, 0.6f - 0.15f * static_cast<f32>(k));
                    at = next, way = normalize(way + wander(0.5f));
                }
            }
            before = here;
        }
    }
}

// --- Lights -------------------------------------------------------------------------------------------------------------------------

SpellLight lightOfFlight(const SpellLook& look) {
    const Stuff m = stuffOf(look);
    SpellLight light;
    light.color = m.mid, light.candela = 320.0f, light.range = 7.0f, light.seconds = 0.0f;
    switch (look.kind) {
    case SpellKind::Fire: light.candela = 420.0f, light.flicker = 0.35f, light.range = 8.0f; break;
    case SpellKind::Lightning: light.color = m.hot, light.candela = 900.0f, light.flicker = 0.9f, light.range = 10.0f; break;
    case SpellKind::Shadow: light.candela = 110.0f, light.range = 5.0f; break;
    case SpellKind::Earth:
    case SpellKind::Wind:
    case SpellKind::Water: light.candela = 0.0f; break;
    case SpellKind::Acid:
    case SpellKind::Poison: light.candela = 200.0f; break;
    default: break;
    }
    return light;
}

SpellLight lightOfImpact(const SpellLook& look, f32 blast) {
    const Stuff m = stuffOf(look);
    SpellLight light;
    light.color = m.mid, light.candela = 1100.0f + 320.0f * max(blast, 0.0f), light.range = 8.0f + max(blast, 0.0f), light.seconds = 0.6f;
    switch (look.kind) {
    case SpellKind::Fire: light.seconds = 1.5f, light.flicker = 0.3f, light.candela *= 1.4f; break; // the embers glow on
    case SpellKind::Lightning: light.color = m.hot, light.candela *= 2.4f, light.seconds = 0.3f, light.flicker = 0.9f; break;
    case SpellKind::Radiant: light.color = m.hot, light.candela *= 1.6f, light.seconds = 0.9f; break;
    case SpellKind::Shadow: light.candela *= 0.3f, light.seconds = 0.8f; break;
    case SpellKind::Acid:
    case SpellKind::Poison: light.candela *= 0.4f, light.seconds = 1.6f; break;
    case SpellKind::Earth:
    case SpellKind::Wind:
    case SpellKind::Water: light.candela = 0.0f; break;
    default: break;
    }
    return light;
}

SpellLight lightOfAura(const SpellLook& look) {
    SpellLight light;
    light.color = stuffOf(look).mid, light.candela = 420.0f, light.range = 6.0f, light.seconds = 1.3f;
    return light;
}

// --- The show -----------------------------------------------------------------------------------------------------------------------

void SpellShow::create(runtime::Engine& engine) {
    m_engine = &engine;
    if (engine.headless()) return;
    ParticleEffects& effects = engine.effects();
    m_parts.ring = effects.addTexture(makeRingPicture(128)), m_parts.star = effects.addTexture(makeStarPicture(128)), m_parts.shard = effects.addTexture(makeShardPicture(64));
    m_parts.puff = effects.addTexture(makePuffPicture(128)), m_parts.streak = effects.addTexture(makeStreakPicture(64)), m_parts.band = effects.addTexture(makeBandPicture(32));
    Scene& scene = engine.scene();
    m_ball = scene.addMesh(geometry::makeUvSphere(0.5f, 20, 10).toMesh());
    m_crystal = scene.addMesh(geometry::makeUvSphere(0.5f, 6, 2).toMesh(0.3f)); // six sides and two points
    // A stone: a ball with dents, in flat faces
    geometry::EditableMesh stone = geometry::makeIcoSphere(0.5f, 1);
    Pcg32 random(5);
    for (u32 i = 0; i < stone.vertexCount(); ++i) stone.setPosition(i, stone.position(i) * Vec3{random.nextFloat(0.75f, 1.2f), random.nextFloat(0.6f, 1.0f), random.nextFloat(0.75f, 1.25f)});
    m_parts.stone = scene.addMesh(stone.toMesh(0.3f));
    MaterialDesc rock;
    rock.baseColor = {0.2f, 0.18f, 0.15f, 1}, rock.roughness = 0.92f;
    m_parts.rock = scene.addMaterial(rock);
    MaterialDesc dark;
    dark.baseColor = {0.002f, 0.001f, 0.004f, 1}, dark.roughness = 1.0f;
    m_dark = scene.addMaterial(dark);
    engine.lateSystems.add(ecs::SystemDesc("spells", [](ecs::SystemContext& s) { static_cast<SpellShow*>(s.user)->update(static_cast<f32>(s.deltaSeconds)); }, this).setExclusive().onMainThread());
}

void SpellShow::clear() {
    if (!m_engine || m_engine->headless()) return;
    ecs::World& world = m_engine->world();
    for (const Light& light : m_lights) {
        if (world.alive(light.entity)) world.destroy(light.entity);
    }
    for (const Gathering& g : m_gathering) {
        m_engine->effects().remove(g.effect);
        if (world.alive(g.light)) world.destroy(g.light);
    }
    m_lights.clear(), m_gathering.clear(), m_flying.clear();
}

// By day a spell has to outshine the sun, and its light is lost in it; in the dark a little is a lot
SpellLook SpellShow::lit(const SpellLook& look) const {
    SpellLook out = look;
    const f32 lux = m_engine->renderer().settings.autoExposure ? m_engine->scene().sun.illuminance : 0.0f;
    out.nits *= clamp(pow(lux / 90000.0f, 0.6f), 0.04f, 1.0f); // a night of 900 lux: a sixteenth, which is still six times as bright against it
    return out;
}

render::MaterialId SpellShow::glowing(LinearColor color, f32 nits) {
    for (const Glow& glow : m_glows) {
        if (glow.color.r == color.r && glow.color.g == color.g && glow.color.b == color.b && glow.nits == nits) return glow.material;
    }
    MaterialDesc desc;
    desc.baseColor = {0, 0, 0, 1}, desc.emissive = faded(color, 1.0f), desc.emissiveIntensity = nits;
    if (m_glows.size() >= 48) { // the oldest one becomes this one
        const MaterialId material = m_glows[0].material;
        m_glows.removeAt(0);
        m_engine->scene().setMaterial(material, desc);
        return m_glows.push(Glow{color, nits, material}).material;
    }
    return m_glows.push(Glow{color, nits, m_engine->scene().addMaterial(desc)}).material;
}

void SpellShow::flash(const SpellLight& light, Vec3 at) {
    if (light.candela <= 0.0f || !m_engine || m_engine->headless()) return;
    ecs::World& world = m_engine->world();
    if (m_lights.size() >= kMostLights) {
        if (world.alive(m_lights[0].entity)) world.destroy(m_lights[0].entity);
        m_lights.removeAt(0);
    }
    const f32 lux = m_engine->renderer().settings.autoExposure ? m_engine->scene().sun.illuminance : 0.0f;
    runtime::LightSource source;
    source.light.color = light.color, source.light.range = light.range, source.light.intensity = 0.0f, source.light.castShadows = false;
    Light made;
    made.entity = world.create(runtime::LocalTransform{Transform::fromTranslation(at)}, source);
    made.seconds = max(light.seconds, 0.05f), made.candela = light.candela * clamp(lux / 50.0f, 1.0f, 60.0f), made.flicker = light.flicker;
    m_lights.push(made);
}

void SpellShow::gather(u32 who, const SpellLook& look, Vec3 at) {
    if (!m_engine || m_engine->headless()) return;
    ecs::World& world = m_engine->world();
    for (Gathering& g : m_gathering) {
        if (g.who != who) continue;
        g.unseen = 0;
        if (g.gone) return;
        m_engine->effects().move(g.effect, Mat4::translation(at));
        if (world.alive(g.light)) world.getMut<runtime::LocalTransform>(g.light)->value.translation = at;
        return;
    }
    const SpellLook shown = lit(look);
    Gathering g;
    g.who = who, g.effect = m_engine->effects().play(makeSpellCharge(shown, m_parts), at);
    if (const SpellLight light = lightOfFlight(look); light.candela > 0.0f) {
        const f32 lux = m_engine->renderer().settings.autoExposure ? m_engine->scene().sun.illuminance : 0.0f;
        runtime::LightSource source;
        source.light.color = light.color, source.light.range = light.range, source.light.intensity = 0.0f, source.light.castShadows = false;
        g.light = world.create(runtime::LocalTransform{Transform::fromTranslation(at)}, source);
        g.candela = light.candela * 0.8f * clamp(lux / 50.0f, 1.0f, 60.0f);
    }
    m_gathering.push(g);
}

void SpellShow::release(u32 who) {
    if (!m_engine || m_engine->headless()) return;
    for (Gathering& g : m_gathering) {
        if (g.who != who || g.gone) continue;
        m_engine->effects().remove(g.effect); // not left hanging in the air where the hand was
        if (m_engine->world().alive(g.light)) m_engine->world().destroy(g.light);
        g.gone = true, g.light = {};
    }
}

SpellShow::Flight SpellShow::fly(const SpellLook& look, Vec3 from, Vec3 to, f32 speed) {
    Flight out;
    const Vec3 off = to - from;
    const f32 far = max(length(off), 0.1f);
    if (spellStrikesAtOnce(look.kind)) speed = max(speed, far / 0.08f);
    out.gravity = spellLob(look.kind);
    out.velocity = off * (speed / far);
    out.velocity.y += 0.5f * out.gravity * far / speed;
    if (!m_engine || m_engine->headless()) return out;
    const SpellLook shown = lit(look);
    const SpellLight light = lightOfFlight(look);
    const f32 lux = m_engine->renderer().settings.autoExposure ? m_engine->scene().sun.illuminance : 0.0f;
    ecs::World& world = m_engine->world();
    runtime::LightSource source;
    source.light.color = light.color, source.light.range = light.range, source.light.castShadows = false;
    source.light.intensity = light.candela * clamp(lux / 50.0f, 1.0f, 60.0f);
    Transform place = Transform::fromTranslation(from);
    place.rotation = Quat::lookRotation(off / far, abs(off.y) > 0.98f * far ? Vec3{1, 0, 0} : Vec3{0, 1, 0});
    out.shown = world.create(runtime::LocalTransform{place}, source);
    // Some are a thing with a shape, in the middle of their lights
    const f32 s = look.size, nits = kDay * shown.nits;
    const Stuff m = stuffOf(look);
    const auto thing = [&](MeshId mesh, MaterialId material, Vec3 size) {
        world.getMut<runtime::LocalTransform>(out.shown)->value.scale = size * s;
        runtime::MeshRenderer renderer(mesh, material);
        renderer.castShadows = false;
        world.add(out.shown, move(renderer));
    };
    switch (look.kind) {
    case SpellKind::Plain: thing(m_ball, glowing(look.color, 5200.0f * shown.nits / max(look.nits, 1e-3f)), Vec3{0.26f}); break;
    case SpellKind::Frost: thing(m_crystal, glowing(toward(m.mid, {0.3f, 0.6f, 1, 1}, 0.3f), nits * kBody * 1.6f), {0.26f, 0.26f, 0.95f}); break;
    case SpellKind::Shadow: thing(m_ball, m_dark, Vec3{0.34f}); break;
    case SpellKind::Earth: thing(m_parts.stone, m_parts.rock, Vec3{0.58f}); break;
    case SpellKind::Acid:
    case SpellKind::Poison: thing(m_ball, glowing(m.mid, nits * kBody), Vec3{0.3f}); break;
    case SpellKind::Water: thing(m_ball, glowing(m.mid, nits * kBody), Vec3{0.32f}); break;
    default: break;
    }
    out.trail = m_engine->effects().play(makeSpellFlight(shown, m_parts), from);
    Flying flying;
    flying.shown = out.shown, flying.trail = out.trail, flying.candela = source.light.intensity, flying.flicker = light.flicker;
    m_flying.push(flying);
    if (spellStrikesAtOnce(look.kind)) strike(look, from, to);
    return out;
}

void SpellShow::land(const SpellLook& look, Vec3 at, f32 blast) {
    if (!m_engine || m_engine->headless()) return;
    const SpellLook shown = lit(look);
    m_engine->effects().play(makeSpellImpact(shown, blast, m_parts), at);
    flash(lightOfImpact(look, blast), at + Vec3{0, 0.3f, 0});
    if (look.kind != SpellKind::Lightning) return;
    // Lightning jumps on from where it hits. One that covers ground comes down from the sky
    Pcg32 random(++m_luck * 77u);
    const EffectId arcs = m_engine->effects().play(makeSpellBeam(shown, m_parts), Vec3{});
    for (u32 i = 0; i < 3; ++i) {
        const f32 angle = random.nextFloat(0.0f, kTwoPi), far = random.nextFloat(0.9f, 1.7f) * (1.0f + blast * 0.3f);
        addSpellBeam(m_engine->effects(), arcs, at, at + Vec3{cos(angle) * far, random.nextFloat(-0.7f, 0.3f), sin(angle) * far}, ++m_luck);
    }
    if (blast > 0.0f) strike(look, at + Vec3{random.nextFloat(-4.0f, 4.0f), 26.0f, random.nextFloat(-4.0f, 4.0f)}, at);
}

void SpellShow::bless(const SpellLook& look, Vec3 feet, f32 tall) {
    if (!m_engine || m_engine->headless()) return;
    m_engine->effects().play(makeSpellAura(lit(look), tall, m_parts), feet);
    flash(lightOfAura(look), feet + Vec3{0, tall * 0.6f, 0});
}

void SpellShow::wave(const SpellLook& look, Vec3 feet, f32 reach) {
    if (!m_engine || m_engine->headless()) return;
    const SpellLook shown = lit(look);
    m_engine->effects().play(makeSpellWave(shown, reach, m_parts), feet);
    flash(lightOfImpact(look, reach), feet + Vec3{0, 1.0f, 0});
    if (look.kind != SpellKind::Lightning) return;
    const EffectId arcs = m_engine->effects().play(makeSpellBeam(shown, m_parts), Vec3{});
    for (u32 i = 0; i < 5; ++i) {
        const f32 angle = kTwoPi * (static_cast<f32>(i) + 0.5f) / 5.0f;
        addSpellBeam(m_engine->effects(), arcs, feet + Vec3{0, 1.0f, 0}, feet + Vec3{cos(angle) * reach, 0.2f, sin(angle) * reach}, ++m_luck);
    }
}

void SpellShow::breathe(const SpellLook& look, Vec3 from, Vec3 way, f32 reach) {
    if (!m_engine || m_engine->headless()) return;
    const Vec3 ahead = normalize(way);
    if (look.kind == SpellKind::Lightning) return strike(look, from, from + ahead * reach);
    m_engine->effects().play(makeSpellBreath(lit(look), reach, m_parts), Transform{from, Quat::fromTo({0, 1, 0}, ahead), Vec3{1.0f}}.toMat4());
    flash(lightOfImpact(look, reach * 0.5f), from + ahead * (reach * 0.4f));
}

void SpellShow::strike(const SpellLook& look, Vec3 from, Vec3 to) {
    if (!m_engine || m_engine->headless()) return;
    const Vec3 off = to - from;
    const f32 far = length(off);
    if (far > 60.0f) to = from + off * (60.0f / far);
    const EffectId beam = m_engine->effects().play(makeSpellBeam(lit(look), m_parts), Vec3{});
    addSpellBeam(m_engine->effects(), beam, from, to, ++m_luck);
    SpellLight light = lightOfImpact(look, 0.0f);
    light.candela *= 0.6f;
    flash(light, (from + to) * 0.5f + Vec3{0, 0.4f, 0});
}

void SpellShow::update(f32 dt) {
    if (!m_engine || m_engine->headless()) return;
    ecs::World& world = m_engine->world();
    ParticleEffects& effects = m_engine->effects();
    m_time += dt;
    const auto flickers = [&](f32 much, u32 which) { return 1.0f - much * (0.5f + 0.5f * sin(m_time * 47.0f + static_cast<f32>(which) * 2.4f) * sin(m_time * 31.0f + static_cast<f32>(which))); };
    for (u32 i = 0; i < m_lights.size();) {
        Light& light = m_lights[i];
        light.age += dt;
        const f32 left = 1.0f - light.age / light.seconds;
        if (left <= 0.0f || !world.alive(light.entity)) {
            if (world.alive(light.entity)) world.destroy(light.entity);
            m_lights.removeAt(i);
            continue;
        }
        world.getMut<runtime::LightSource>(light.entity)->light.intensity = light.candela * left * left * flickers(light.flicker, i);
        ++i;
    }
    for (u32 i = 0; i < m_gathering.size();) {
        Gathering& g = m_gathering[i];
        g.age += dt;
        if (++g.unseen > 3) { // the caster does something else
            effects.stop(g.effect);
            if (world.alive(g.light)) world.destroy(g.light);
            m_gathering.removeAtSwap(i);
            continue;
        }
        if (world.alive(g.light)) world.getMut<runtime::LightSource>(g.light)->light.intensity = g.candela * saturate(g.age / 0.4f);
        ++i;
    }
    for (u32 i = 0; i < m_flying.size();) {
        Flying& f = m_flying[i];
        const Span<EffectParticle> ribbon = effects.particles(f.trail, 0);
        if (!world.alive(f.shown)) { // it has landed: the ribbon thins out where it is
            for (EffectParticle& p : ribbon) p.age = max(p.age, p.lifetime);
            m_flying.removeAtSwap(i);
            continue;
        }
        const Vec3 at = world.get<runtime::LocalTransform>(f.shown)->value.translation;
        for (EffectParticle& p : ribbon) p.position = at, p.velocity = {};
        if (f.flicker > 0.0f) world.getMut<runtime::LightSource>(f.shown)->light.intensity = f.candela * flickers(f.flicker, i);
        ++i;
    }
}

} // namespace nt::packs::basics
