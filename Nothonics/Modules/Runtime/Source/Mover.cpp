#include "MoverSync.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

void updateMovers(ecs::World& world, f32 dt) {
    ecs::Query all = world.query(ecs::QueryDesc().write<Mover>().write<LocalTransform>());
    all.each<Mover, LocalTransform>([=](Entity, Mover& mover, LocalTransform& at) {
        if (!mover.moves) return;
        mover.time += dt;
        const f32 t = 0.5f - 0.5f * cos(mover.time * kTwoPi / max(mover.seconds, 0.01f));
        at.value.translation = lerp(mover.from, mover.to, mover.rest > 0.0f ? smoothstep(mover.rest, 1.0f - mover.rest, t) : t);
        if (mover.turn != 0.0f) at.value.rotation = normalize(Quat::fromAxisAngle({0, 1, 0}, mover.turn * dt) * at.value.rotation);
    });
}

} // namespace nt::runtime
