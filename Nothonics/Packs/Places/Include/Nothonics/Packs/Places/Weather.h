#pragma once

#include <Nothonics/Render/Particles.h>

namespace nt::packs::places {

enum class Falling : u8 { Nothing, Rain, Snow };

// What falls from the sky around the eye: put it on an entity as a runtime::ParticleEmitter, and move that to where
// weatherAbove() says each frame. `strength` 1 is an ordinary shower; a storm has 2, and its drops come at a slant.
render::ParticleEmitterDesc weatherOf(Falling what, f32 strength = 1.0f);
Vec3 weatherAbove(Vec3 eye, Vec3 ahead);

}
