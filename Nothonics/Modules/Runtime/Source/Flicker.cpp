#include "FlickerSync.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

void updateFlickers(ecs::World& world, f32 seconds, f32 dt) {
    ecs::Query all = world.query(ecs::QueryDesc().read<LightFlicker>().write<LightSource>());
    all.each<const LightFlicker, LightSource>([=](Entity, const LightFlicker& flame, LightSource& source) {
        f32& now = source.light.intensity;
        if (!flame.burns) {
            now = max(now - (now * 9.0f + 1.0f) * dt, 0.0f);
            return;
        }
        const f32 t = seconds * flame.speed, p = flame.phase;
        now = flame.intensity * (1.0f + flame.amount * (0.13f * sin(t * 11.0f + p) * sin(t * 6.3f + p * 2.0f) + 0.05f * sin(t * 23.0f + p)));
    });
}

void putOut(ecs::World& world, Entity entity) {
    if (LightFlicker* const flame = world.getMut<LightFlicker>(entity)) flame->burns = false;
    else if (LightSource* const light = world.getMut<LightSource>(entity)) light->light.intensity = 0.0f;
    if (EffectPlayer* const effect = world.getMut<EffectPlayer>(entity)) effect->playing = false;
    if (AudioSource* const sound = world.getMut<AudioSource>(entity)) sound->playing = false;
}

} // namespace nt::runtime
