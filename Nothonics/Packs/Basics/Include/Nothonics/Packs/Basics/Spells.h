#pragma once

// Magic to look at. A game names the kind of a spell and its color, and gets every part of it: what gathers at the hand,
// what flies, what happens where it lands, and what comes over those it is meant for. Each kind is known at a glance: fire
// burns, frost is a crystal in a cold mist, lightning is there at once, poison lingers.
//
//   SpellShow magic;
//   magic.create(engine);
//   const SpellLook fire{SpellKind::Fire, colorFromHex(0xFF8A3A)};
//   magic.gather(who, fire, hand);                      // every frame while the caster gathers it
//   const SpellShow::Flight shot = magic.fly(fire, hand, target, 18.0f); // move shot.shown and shot.trail along
//   magic.land(fire, where, 3.0f);                      // and it has ended
//
// The effects by themselves (makeSpell...) are for editors and tests, and for games that want only a part.

#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/StringView.h>
#include <Nothonics/Render/Effects.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::packs::basics {

enum class SpellKind : u8 {
    Plain,     // a ball of light with a little flame: for whatever has no kind
    Fire,      // a ball with a tail of flame; bursts, and leaves embers
    Frost,     // a crystal in a cold mist; splinters
    Lightning, // there at once: a jagged line that flickers and forks. With a blast it comes from the sky
    Arcane,    // a bright bolt with rings around it
    Force,     // a clear push: rings of air, and dust
    Acid,      // a glob that is lobbed, splashes, and fumes
    Poison,    // a glob that leaves a cloud
    Radiant,   // a star: rays, and light from above
    Shadow,    // a dark ball with a rim of color, that leaves the dark behind
    Earth,     // a stone; chips and dust
    Wind,      // a gust that is seen by what it carries
    Water,     // a splash
    Heal,      // soft light that rises
    Ward,      // a circle on the ground and a shell of glints
    Boon,      // ribbons that wind upwards
    Count
};
SpellKind spellKindNamed(StringView name); // "fire", "frost" …, as the names above in small letters. Others: Plain
StringView nameOf(SpellKind kind);

struct SpellLook {
    SpellKind kind = SpellKind::Plain;
    LinearColor color{1, 0.43f, 0.08f, 1}; // of its light: each kind makes its own of it
    f32 size = 1.0f;
    f32 nits = 1.0f; // how bright, as a part of what daylight needs. A dark place needs far less. SpellShow sets it
};

// Pictures for the particles, and things to throw. Without them everything is made of soft dots.
struct SpellParts {
    render::EffectTexture ring = render::kSoftDot, star = render::kSoftDot, shard = render::kSoftDot, puff = render::kSoftDot, streak = render::kSoftDot, band = render::kSoftDot;
    render::MeshId stone = render::kInvalidMesh;
    render::MaterialId rock = 0;
};
// White pictures of `size` pixels a side, with what is to be seen in the alpha
asset::Image makeRingPicture(u32 size);   // a thin circle
asset::Image makeStarPicture(u32 size);   // a glint with four rays
asset::Image makeShardPicture(u32 size);  // a splinter, upright
asset::Image makePuffPicture(u32 size);   // a tuft of cloud
asset::Image makeStreakPicture(u32 size); // a line from top to bottom, for lightning
asset::Image makeBandPicture(u32 size);   // a band from left to right, soft at its edges: for ribbons

// --- The parts of a spell
render::EffectDesc makeSpellCharge(const SpellLook& look, const SpellParts& parts = {}); // at the hand; loops until it is stopped
// Goes along with what flies; loops. Its first emitter is a ribbon of one particle that the game puts where the bolt is.
render::EffectDesc makeSpellFlight(const SpellLook& look, const SpellParts& parts = {});
render::EffectDesc makeSpellImpact(const SpellLook& look, f32 blast = 0.0f, const SpellParts& parts = {}); // blast: meters around
render::EffectDesc makeSpellAura(const SpellLook& look, f32 tall = 1.8f, const SpellParts& parts = {});    // at the feet of whom it is for
render::EffectDesc makeSpellWave(const SpellLook& look, f32 reach, const SpellParts& parts = {});          // out along the ground
render::EffectDesc makeSpellBreath(const SpellLook& look, f32 reach, const SpellParts& parts = {});        // a cone along +y
render::EffectDesc makeSpellBeam(const SpellLook& look, const SpellParts& parts = {});                     // empty: see addSpellBeam
// A jagged line with forks, into a beam that plays: it flickers for a quarter of a second. Up to 280 particles.
void addSpellBeam(render::ParticleEffects& effects, render::EffectId beam, Vec3 from, Vec3 to, u32 luck);

struct SpellLight { // that goes with a part: flashes up and dies away
    LinearColor color{1, 1, 1, 1};
    f32 candela = 0.0f; // in a dark room. 0: none
    f32 range = 6.0f;
    f32 seconds = 0.5f;
    f32 flicker = 0.0f; // 0 to 1
};
SpellLight lightOfFlight(const SpellLook& look); // seconds: 0, it lasts as long as the flight
SpellLight lightOfImpact(const SpellLook& look, f32 blast = 0.0f);
SpellLight lightOfAura(const SpellLook& look);
bool spellStrikesAtOnce(SpellKind kind); // lightning: a beam instead of something that flies
f32 spellLob(SpellKind kind);            // m/s^2 that pull it down on its way: globs. 0: it flies straight

// Plays all of it in a world, with lights that move along and die away. One for a game.
class SpellShow {
public:
    void create(runtime::Engine& engine); // needs a GPU. Keeps itself going from then on
    void clear();                         // everything that plays ends. For a new level
    const SpellParts& parts() const { return m_parts; }

    // Somebody gathers a spell: call it every frame with where the hand is. It ends when it is let go, or not called anymore.
    void gather(u32 who, const SpellLook& look, Vec3 at);
    void release(u32 who);
    struct Flight {
        ecs::Entity shown;            // with its light: move it along, and destroy it where the flight ends
        render::EffectId trail = render::kInvalidEffect; // move it along too, and stop it at the end
        Vec3 velocity{};
        f32 gravity = 0.0f;           // m/s^2 down
    };
    Flight fly(const SpellLook& look, Vec3 from, Vec3 to, f32 speed);
    void land(const SpellLook& look, Vec3 at, f32 blast = 0.0f);
    void bless(const SpellLook& look, Vec3 feet, f32 tall = 1.8f); // comes over somebody
    void wave(const SpellLook& look, Vec3 feet, f32 reach);        // out from the caster, all around
    void breathe(const SpellLook& look, Vec3 from, Vec3 way, f32 reach);
    void strike(const SpellLook& look, Vec3 from, Vec3 to);        // a beam, at once

    void update(f32 dt);
    u32 lightCount() const { return m_lights.size(); }
    static constexpr u32 kMostLights = 10; // at a time, of those that flash up; older ones go out for new ones

private:
    struct Light {
        ecs::Entity entity;
        f32 age = 0.0f, seconds = 0.5f, candela = 0.0f, flicker = 0.0f;
    };
    struct Gathering {
        u32 who = 0;
        render::EffectId effect = render::kInvalidEffect;
        ecs::Entity light;
        f32 age = 0.0f, candela = 0.0f;
        u32 unseen = 0;   // frames
        bool gone = false; // let go: nothing more until the caster has stopped
    };
    struct Flying {
        ecs::Entity shown;
        render::EffectId trail = render::kInvalidEffect;
        f32 candela = 0.0f, flicker = 0.0f;
    };
    SpellLook lit(const SpellLook& look) const;
    void flash(const SpellLight& light, Vec3 at);
    render::MaterialId glowing(LinearColor color, f32 nits);

    runtime::Engine* m_engine = nullptr;
    SpellParts m_parts;
    render::MeshId m_ball = render::kInvalidMesh, m_crystal = render::kInvalidMesh;
    render::MaterialId m_dark = 0;
    struct Glow {
        LinearColor color;
        f32 nits;
        render::MaterialId material;
    };
    Array<Glow> m_glows;
    Array<Light> m_lights;
    Array<Gathering> m_gathering;
    Array<Flying> m_flying;
    f32 m_time = 0.0f;
    u32 m_luck = 1;
};

} // namespace nt::packs::basics
