#pragma once

// Things that players smash, blow by blow: each blow knocks some parts off a Breakable, and the last one ruins it, with the
// sounds and the dust that fit its material.
//
//   world.create(LocalTransform{...}, Breakable{&crate, desc}, Smashable{.style = &wood, .blows = 3});
//   engine.smashing().strike(entity, {.at = hit, .way = ahead});   // a sword, a hammer, a hoof
//   world.read(cursor, [&](const SmashEvent& e) { if (e.ruined) score += 10; });
//
// They also break by themselves, when they fall or when something falls on them. With Health on the entity, that is what
// is left of the blows.

#include <Nothonics/Core/Random.h>
#include <Nothonics/Runtime/Breakable.h>
#include <Nothonics/Runtime/Flicker.h>
#include <Nothonics/Runtime/Overlay.h>

namespace nt::runtime {

class Engine;

// What one material sounds and looks like. The sounds and effects must outlive it.
struct SmashStyle {
    enum class When : u8 { Always, Early, Last }; // Early: all blows but the last one
    struct Noise {
        Array<const audio::Sound*> sounds; // one of them, by chance
        f32 volume = 0.7f, pitch = 1.0f;
        When when = When::Always;
        bool alone = true; // also when something breaks by itself
    };
    Array<Noise> noises;
    Array<const render::EffectDesc*> effects; // where it breaks
    const render::EffectDesc* sparks = nullptr;   // where it is struck
    const render::EffectDesc* cloud = nullptr;    // around it, with the last blow
    const render::EffectDesc* lightOut = nullptr; // where its light was
};

struct Smashable {
    const SmashStyle* style = nullptr;
    u32 blows = 2;            // until nothing is left of it
    f32 speed = 6.0f;         // of the parts that fly, m/s
    f32 pitch = 1.0f;         // of its sounds: large things are lower
    bool looseAtLast = false; // the last blow also frees it from what it is fixed to: doors, walls
    f32 collapse = 0.0f;      // meters: the last blow is felt this far, so that bricks do not stay on top of each other. 0: as usual
    Entity light{};           // of a torch, with its flame: goes out with it (see putOut). As a child of the thing it also moves with it
    // Kept by the engine
    u32 taken = 0;
    bool ruined = false;
    f32 since = 1e6f;         // the last blow, seconds
};

struct SmashEvent {
    Entity entity;
    Vec3 at{};
    u32 blows = 0;        // so far
    u32 parts = 0;        // that came off
    bool struck = false;  // by strike(); false: by itself
    bool ruined = false;  // now
};

struct Blow {
    Vec3 at{};           // where it hits
    Vec3 way{0, 0, -1};  // where the parts fly, of length 1
    u32 weight = 1;      // of a heavy one: counts as that many
    bool ruins = false;  // whatever is left
};

class Smashing {
public:
    // False: there is nothing left to strike.
    bool strike(Entity entity, const Blow& blow);
    // Pushes parts aside that lie in the way.
    void sweep(Entity entity, Vec3 at, Vec3 way);
    // Only the sounds and effects of a blow, on something that holds.
    void show(const SmashStyle& style, Vec3 at) { play(style, at, 1.0f, 1.0f, false, false); }
    // Whether a blow of this weight would be the last.
    bool wouldRuin(Entity entity, u32 weight = 1) const;

    // Of what is left of a thing: its largest part.
    Vec3 nearestOn(Entity entity, Vec3 to) const;
    Vec3 middleOf(Entity entity) const;
    // Whether the body is a part that has come off, and not the thing itself.
    bool isDebris(Entity entity, physics::BodyId body) const;
    // Which one somebody at `feet` who looks along `ahead` means: near, in front, and not higher than `highest` above the feet.
    // Null if there is none.
    Entity find(Vec3 feet, Vec3 ahead, f32 reach, f32 highest = 2.15f) const;

private:
    friend class Engine;
    explicit Smashing(Engine& engine) : m_engine(engine) {}
    void update(f32 dt);
    void ruin(Entity entity, Vec3 at, u32 parts, bool struck);
    void play(const SmashStyle& style, Vec3 at, f32 volume, f32 pitch, bool last, bool alone);
    void darken(const Smashable& thing);

    Engine& m_engine;
    ecs::EventCursor<BreakEvent> m_breaks;
    Pcg32 m_random{7};
};

} // namespace nt::runtime
