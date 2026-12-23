#pragma once

#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

// The LightSource of the entity burns like a flame: `intensity` is what it flickers around. Out, it dies in a moment.
struct LightFlicker {
    f32 intensity = 300.0f;
    f32 amount = 1.0f; // 0: steady; 1: a torch
    f32 speed = 1.0f;
    f32 phase = 0.0f;  // so that not all do the same
    bool burns = true;
};

// The light, the flame (EffectPlayer) and the crackling (AudioSource) of this entity end.
void putOut(ecs::World& world, Entity entity);

} // namespace nt::runtime
