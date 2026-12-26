#pragma once

#include <Nothonics/Core/Random.h>
#include <Nothonics/Packs/Models/Wardrobe.h>
#include <Nothonics/Packs/Places/Cover.h>

// Animals that live in a place and take no part in its fights: small birds that sit on the ground and fly off when somebody
// comes near, rooks, gulls over the shore, a hawk circling far up, butterflies by day and fireflies at night, frogs at the
// water, fish that leap, and deer, hares, foxes and goats that graze and flee. They come and go around whoever travels, each
// kind where and when it lives. Nobody bumps into the small ones, and nobody can strike any of them.
//
//   Wildlife wildlife;  wildlife.create(engine, kit.library, &wardrobe);
//   each frame:         wildlife.hour = 14.5f;
//                       wildlife.update(dt, feet, walkers, [&](f32 x, f32 z, Site& s) { return land.site(x, z, s); });
//   each fixed step:    wildlife.step(dt);
//
// Without a wardrobe there are no deer, hares, foxes and goats. Without an engine nothing is seen, but all of them live: for tests.
namespace nt::packs::places {

class Wildlife {
public:
    enum class Kind : u8 { Songbird, Rook, Gull, Raptor, Butterfly, Firefly, Frog, Fish, Deer, Hare, Fox, Goat, Count };
    enum class Doing : u8 { Rests, Moves, Flees, Flies, Circles, Leaps, Leaves };
    struct Animal {
        Kind kind = Kind::Songbird;
        Doing doing = Doing::Rests;
        Vec3 at{};       // its feet, or its body in the air
        Vec3 heading{0, 0, 1}; // where it looks, level
        Vec3 home{};     // where it lives, flies to, or circles around
    };

    void create(runtime::Engine& engine, models::ModelLibrary& library, models::Wardrobe* wardrobe = nullptr);
    void clear(); // before the library lets go of its materials
    // Each frame. walkers: the feet of everybody whom animals fear
    void update(f32 dt, Vec3 seen, Span<const Vec3> walkers, SiteOf site);
    void step(f32 dt); // each fixed step: those with legs walk

    f32 hour = 12.0f; // of the day, 0 to 24
    f32 rain = 0.0f;  // 0 to 1: most stay away
    u32 most = 44;    // at a time
    f32 much = 1.0f;  // of each kind: 0 for none
    f32 range = 1.0f; // times the distances at which they appear, take fright and go: less in a small place

    u32 count() const { return m_beings.size(); }
    const Animal& animal(u32 index) const { return m_beings[index]->animal; }
    u32 count(Kind kind) const;
    // Whether this kind lives on such ground at this hour and in this weather
    static bool lives(Kind kind, const Site& site, f32 hour, f32 rain);
    static bool flies(Kind kind) { return kind <= Kind::Firefly; }
    static bool walks(Kind kind) { return kind >= Kind::Deer; }
    static f32 fears(Kind kind); // m: how near somebody may come, at range 1

private:
    struct Being {
        Animal animal;
        Vec3 from{};        // of a flight or a leap
        Vec3 velocity{};    // of those that walk
        f32 t = 0.0f, span = 1.0f, high = 0.0f; // how far along it is, how long it takes, how high it goes
        f32 wide = 0.0f;    // of its circles, m
        f32 clock = 0.0f;   // until it does something else
        f32 phase = 0.0f;   // of its wings
        f32 size = 1.0f, grown = 0.0f; // small ones grow in and out instead of appearing
        f32 pitch = 0.0f, roll = 0.0f;
        u32 luck = 0, tries = 0;
        bool goes = false;  // it is no longer wanted here
        characters::Creature body; // of those that walk, if there is a wardrobe
        render::InstanceId parts[3] = {render::kInvalidId, render::kInvalidId, render::kInvalidId};
        u32 shape = 0;
    };
    struct Shape { // one version of one kind in one color
        asset::AssetHandle<runtime::Model> model;
        struct Part {
            render::MeshId mesh;
            Array<render::MaterialId> looks;
            Mat4 node;
            f32 side; // -1, 1: a wing; 0: the body
        };
        Array<Part> parts;
        bool asked = false;
    };
    void think(Vec3 seen, Span<const Vec3> walkers, SiteOf site);
    bool spawn(Kind kind, Vec3 seen, Span<const Vec3> walkers, SiteOf site);
    void live(Being& being, f32 dt, Vec3 seen, Span<const Vec3> walkers, SiteOf site);
    void fly(Being& being, Vec3 to, f32 high, f32 speed);
    void show(Being& being);
    void remove(u32 index);
    f32 chance() { return m_random.nextFloat(); }
    f32 between(f32 low, f32 high) { return lerp(low, high, m_random.nextFloat()); }

    runtime::Engine* m_engine = nullptr;
    models::ModelLibrary* m_library = nullptr;
    models::Wardrobe* m_wardrobe = nullptr;
    Array<UniquePtr<Being>> m_beings;
    Array<Shape> m_shapes;
    UniquePtr<characters::CreatureKit> m_kits[static_cast<u32>(Kind::Count)];
    Pcg32 m_random{7};
    f32 m_time = 0.0f, m_think = 0.0f, m_fish = 3.0f;
};

} // namespace nt::packs::places
