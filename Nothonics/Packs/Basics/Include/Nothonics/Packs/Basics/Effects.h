#pragma once

#include <Nothonics/Render/Effects.h>

// Particle effects for all kinds of games. Play them with Engine::effects(), or give them to an EffectPlayer; those that
// loop burn until they are stopped. nits: how bright, to fit the light around them; things in daylight need more.
namespace nt::packs::basics {

// --- Fire
struct FlameLook {
    f32 wide = 0.2f;    // radius of what burns, meters
    f32 high = 0.6f;    // of the flames
    f32 nits = 620.0f;
    bool embers = true; // sparks that rise now and then
};
render::EffectDesc makeFlames(const FlameLook& look = {}); // these go along with what carries them, and always point up
render::EffectDesc makeCandle();
render::EffectDesc makeCampfire();    // with smoke that the sky lights, and sparks that swirl
render::EffectDesc makeBrazierFire(); // a large one for the daylight

// --- Blows
render::EffectDesc makeSparks(u32 count = 26, f32 speed = 5.0f, f32 seconds = 0.45f, bool bounce = false, f32 nits = 9000.0f);
render::EffectDesc makeClash();      // steel on steel in the daylight: sparks and a glint
render::EffectDesc makeHit();        // somebody is hit
render::EffectDesc makeSparkBurst(); // a lot of sparks that bounce around, and a flash
// Something breaks: chips that bounce, and dust. nits: of the light that falls on them, since nothing else lights them.
render::EffectDesc makeSplinters(LinearColor color, u32 count, f32 size, f32 speed, f32 nits = 26.0f);
void addDust(render::EffectDesc& effect, LinearColor color, u32 count, f32 size, f32 wide, f32 seconds, f32 opacity, f32 nits = 9.0f);
render::EffectDesc makeFootDust();   // lit by the sky
// Fog that stands over a square of ground so wide, a few large soft clouds that hardly move: several side by side hide what is
// behind them. Lit by the sky, so it is gray by day and dark at night. parting: what is left of it once it lifts, a few seconds
render::EffectDesc makeFogBank(f32 wide, bool parting = false);
render::EffectDesc makeExplosion(render::MeshId piece, render::MaterialId material); // pieces fly out of it, bounce and spark
render::EffectDesc makeGunBlast(f32 size = 1.0f); // a cannon that fires towards +y: a flash, and smoke that rolls away and hangs there

// --- Water
render::EffectDesc makeSplash(f32 size = 1.0f); // a column of water that falls back; 1: 3 m high
render::EffectDesc makeSpray();      // a wave that breaks against something
render::EffectDesc makeSpill(f32 wide = 0.6f); // what a barrel held, when it breaks: it bursts out, falls and is gone. wide: of the barrel, meters

// --- Magic and prizes
render::EffectDesc makeGlitter();    // gold that jumps out of a chest
render::EffectDesc makeSparkle();    // something is found
render::EffectDesc makeRedBurst();   // somebody is hurt
render::EffectDesc makeSwirl();      // a portal that is open; loops
render::EffectDesc makeMagicRing();  // loops
render::EffectDesc makeFireworks();  // a rocket that bursts

} // namespace nt::packs::basics
