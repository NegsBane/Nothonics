#pragma once

#include <Nothonics/Characters/Fighter.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Physics/Ragdoll.h>

namespace nt::characters {

// Somebody who falls, or is thrown: the physics has the body, and the mesh follows it. Not to be moved in memory, and to be
// destroyed before the engine.
//
//   body.create(engine, kit, feet, turned, velocity);
//   each fixed step:  body.step();          // limp; step(0.5f) tries to stay straight
class LimpBody {
public:
    LimpBody() = default;
    LimpBody(const LimpBody&) = delete;
    LimpBody& operator=(const LimpBody&) = delete;
    ~LimpBody() { destroy(); }

    // Standing at `feet`, turned as a whole.
    // Large as the kit says, or as a grown human if it says nothing.
    void create(runtime::Engine& engine, const PersonKit& kit, Vec3 feet, Quat turned = {}, Vec3 velocity = {});
    // From bones that are somewhere already: Fighter::bonePoses. The velocities are for physics::Ragdoll::body.
    void create(runtime::Engine& engine, const PersonKit& kit, Span<const physics::Pose> bones, f32 size = 0.0f); // 0: as the kit says
    void destroy();
    bool exists() const { return m_ragdoll.get() != nullptr; }

    void step(f32 strength = 0.0f); // 0 to 1: of the muscles
    Vec3 place() const { return m_ragdoll->bonePose(0).position; } // of the hips
    physics::Ragdoll& ragdoll() { return *m_ragdoll; }
    ecs::Entity entity; // the mesh

private:
    static void posed(ecs::World& world, ecs::Entity entity, const animation::Skeleton& skeleton, Span<Transform> local, void* user);
    runtime::Engine* m_engine = nullptr;
    const PersonKit* m_kit = nullptr;
    UniquePtr<physics::Ragdoll> m_ragdoll;
    Array<physics::Pose> m_before; // one step ago
    Array<physics::Pose> m_rest;
    f32 m_size = 1.0f;
    Sway m_sway;
};

// A Fighter who has lost: falls the way they were struck, and what they held falls by itself.
class FallenFighter {
public:
    void fall(runtime::Engine& engine, Fighter& fighter, const PersonKit& kit, Vec3 push);
    void clear();
    void step() { body.step(); }
    bool exists() const { return body.exists(); }

    LimpBody body;
    ecs::Entity sword, shield;

private:
    runtime::Engine* m_engine = nullptr;
};

} // namespace nt::characters
