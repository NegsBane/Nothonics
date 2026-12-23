#pragma once

// Things that fly fast and hit: cannonballs, bullets, arrows. They fall, are slowed down by air and water, skip over water
// that they meet flat, tear holes into cloth, knock pieces out of Breakables and go through as long as they are fast enough.
//
//   engine.shots().fire({.from = muzzle, .velocity = ahead * 80.0f, .mesh = ball, .material = iron, .owner = ship});
//   world.read(cursor, [&](const ShotEvent& e) { if (e.kind == ShotEvent::Kind::Splash) engine.effects().play(splash, e.at); });

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

class Engine;

struct ShotDesc {
    Vec3 from{}, velocity{};
    f32 radius = 0.07f, mass = 5.0f;
    f32 drag = 0.0008f;       // of the air, per meter
    // Breakables
    u32 pieces = 2;           // that a hit knocks out in any case
    f32 reach = 0.5f;         // how far it is felt, m
    f32 impulse = 0.0f;       // N s; 0: that of the ball
    f32 bursts = 5.0f;        // m/s, at which pieces fly out of the hole, back to where the ball came from
    f32 passes = 0.45f;       // the part of its speed that is left behind a Breakable
    f32 tears = 0.45f;        // radius of the hole in a SoftBody that lets it (SoftBody::tears), m
    f32 leastSpeed = 14.0f;   // when it is slower than this after a hit, it is over
    f32 seconds = 12.0f;
    // What is seen. It must be smaller than what it hits.
    render::MeshId mesh = render::kInvalidMesh;
    render::MaterialId material = 0;
    f32 shown = 1.0f;         // scale of the mesh
    Entity owner{};           // does not hit this one for the first moment
    u32 kind = 0;             // for the game, comes back in the events
};

struct ShotEvent {
    enum class Kind : u8 {
        Struck, // a body; `entity` is null for terrain
        Tore,   // a SoftBody
        Splash, // went into the water
        Skipped, // off the water
        Over,   // it is gone, wherever that was
    };
    Kind kind = Kind::Struck;
    Entity entity{}, owner{};
    Vec3 at{}, way{};         // way: the velocity before
    Vec3 normal{0, 1, 0};
    u32 parts = 0;            // that came off
    u32 shot = 0, type = 0;   // its number, and ShotDesc::kind
};

class Shots {
public:
    u32 fire(const ShotDesc& desc); // returns its number
    void clear();
    u32 count() const { return m_shots.size(); }
    // Where a shot that starts like this comes down to `height`, in vacuum or air: for aiming. False if it does not in time.
    static bool landsAt(Vec3 from, Vec3 velocity, f32 drag, f32 height, Vec3& at, f32& seconds);
    // The direction at `speed` that hits a place, on the lower of the two ways; false if it is too far.
    static bool aimAt(Vec3 from, Vec3 to, f32 speed, Vec3& direction);

private:
    friend class Engine;
    explicit Shots(Engine& engine) : m_engine(engine) {}
    void step(f32 dt);
    void show(f32 alpha); // between the last two steps
    void shiftOrigin(Vec3 offset);

    struct Flying {
        ShotDesc desc;
        Vec3 at{}, before{}, velocity{};
        Entity shown;
        f32 age = 0.0f, inside = 0.0f; // meters that nothing stops it, behind a hole that it has made
        u32 number = 0;
        bool wet = false;
        bool over = false;
    };
    bool advance(Flying& shot, f32 dt); // false: it is over

    Engine& m_engine;
    Array<Flying> m_shots;
    Pcg32 m_random{11};
    u32 m_next = 1;
};

} // namespace nt::runtime
