#pragma once

#include <Nothonics/Math/Transform.h>
#include <Nothonics/Render/Effects.h>

namespace nt::runtime { class Engine; }

// Fire, frost, light and shadow around somebody: particle effects at the joints of a person. A PersonKit has the list, and each
// Person plays it while somebody is near enough to see it.
namespace nt::characters {

struct Aura {
    u32 joint = 0;         // it goes along with it, upright and turned as the person is
    Vec3 at{};             // from the joint, meters on a grown human
    bool turns = false;    // turned as the joint is: `at` is in its space, for hands
    bool steps = false;    // only while they go somewhere
    // Its light (`intensity`, nits) is for eyes that are used to a room with lamps: it is brighter by day and weaker in the dark
    render::EffectDesc effect;

    // The particles of the first emitters may be led, all the others fly as they want.
    enum class Led : u8 {
        No,
        Orbit,   // around the joint, one behind the other: each once around in its life. Of attached ones
        Climb,   // up and down around the body in long waves. Of trails
        Arcs,    // from one place on the body to another in jags, and gone. Of trails
    } led = Led::No;
    u32 count = 1;                    // so many emitters are led
    u32 many = 0;                     // Climb and Arcs: so many at a time of each, and how often a new one comes, per second. Their emitters make none themselves
    f32 often = 4.0f;
    f32 wide = 0.45f, high = 0.12f;   // meters: how far out, and how much up and down
    f32 from = 0.0f, to = 1.6f;       // Climb and Arcs: between these heights over the ground
};

class AuraPlayer {
public:
    static constexpr f32 kSeen = 28.0f; // meters: farther away there is nothing of it

    // Once per frame. place: of the feet; joints: from there, as they are shown; revision: PersonKit's
    void update(runtime::Engine& engine, Span<const Aura> auras, u32 revision, const Transform& place, Span<const Transform> joints, f32 speed, f32 dt);
    void stop(runtime::Engine& engine); // what has flown off lives on for its moment
    bool plays() const { return !m_playing.empty(); }

private:
    void lead(render::ParticleEffects& effects, const Aura& aura, render::EffectId id, const Transform& place, f32 dt);

    Array<render::EffectId> m_playing;
    u32 m_revision = 0;
    f32 m_time = 0.0f, m_since = 0.0f; // since they began
    u32 m_seed = 77;
};

} // namespace nt::characters
