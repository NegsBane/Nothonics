#pragma once

#include <Nothonics/AI/BehaviorTree.h>
#include <Nothonics/AI/Perception.h>
#include <Nothonics/Characters/Person.h>
#include <Nothonics/Core/Optional.h>
#include <Nothonics/Core/UniquePtr.h>

namespace nt::characters {

// People who walk their rounds, see and hear, tell each other, chase, and search where they lost sight. They need ground to
// walk on: a NavSurface in the world. Not to be moved in memory, and to be cleared before the engine goes.
//
//   guards.start(engine);
//   guards.add(kit, way);                             // the corners of a round
//   each fixed step:  guards.sought(feet, body);  if (guards.step(dt)) caught();
class Guards {
public:
    struct Settings {
        f32 walk = 1.4f, look = 3.2f, chase = 4.4f; // m/s
        f32 sight = 13.0f, viewAngle = 100.0f;      // meters, degrees
        f32 nearby = 1.5f;       // meters at which they notice whoever is behind them
        f32 reaction = 0.8f;     // seconds until they are sure of what they see
        f32 forget = 6.0f;       // seconds
        f32 search = 5.0f;       // seconds
        f32 call = 14.0f;        // meters at which others hear them
        f32 reach = 0.95f;       // meters at which they catch somebody
    } settings; // before start()

    struct Guard {
        Person person;
        const char* says = "";   // to be shown over the head
        bool sees = false, suspects = false;

    private:
        friend class Guards;
        Guards* all = nullptr;
        Array<Vec3> way;
        u32 next = 0;
        ai::Blackboard memory;
        UniquePtr<ai::BehaviorRun> run;
        ai::ObserverId observer;
        void go(Vec3 to, f32 speed);
        bool arrived() const;
    };

    bool start(runtime::Engine& engine);
    Guard& add(const PersonKit& kit, Span<const Vec3> way);
    void clear();
    void reset();  // back to where they began
    void forget(); // nobody knows anything

    // Whom they look for: the feet. `ignore` is that one's own body.
    void sought(Vec3 feet, physics::BodyId ignore = {});
    void hear(Vec3 at, f32 loudness); // meters: how far it is heard
    bool step(f32 dt);                // true: somebody has caught them
    bool blind = false;

    void drawSight(render::DebugDraw& draw) const; // on the ground: green, yellow with a suspicion, red
    const Array<UniquePtr<Guard>>& guards() const { return m_guards; }

private:
    runtime::Engine* m_engine = nullptr;
    ai::BehaviorLibrary m_library;
    ai::BehaviorTree m_tree;
    Optional<ai::Perception> m_senses;
    ai::TargetId m_target;
    Vec3 m_sought{};
    physics::BodyId m_ignore;
    Array<UniquePtr<Guard>> m_guards;
};

} // namespace nt::characters
