#pragma once

#include <Nothonics/Core/Random.h>
#include <Nothonics/Packs/Seafaring/ShipModel.h>
#include <Nothonics/Physics/Deformable.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::packs::seafaring {

enum class ShipColors : u8 { Pirate, Navy };
inline constexpr u32 kShipColors = 2;

// Everything that ships are made of, shared by all of them. Must outlive them.
//
//   ShipKit kit;   kit.make(engine);
//   Ship ship;     ship.create(engine, kit, {0, 0, 0}, 0.0f, ShipColors::Pirate);
//   each fixed step:  ship.orders.set = 1.0f;  ship.orders.wheel = 0.4f;  ship.step(dt);
//   each frame:       ship.update(dt);
//   world.read(cursor, [&](const ShotEvent& e) { kit.show(e); });
class ShipKit {
public:
    // The layer of splinters and planks that do not stop anybody.
    static constexpr u32 kDebrisLayer = 2;
    static constexpr u32 kCannonball = 0x5EA; // ShotDesc::kind

    bool make(runtime::Engine& engine);
    void show(const runtime::ShotEvent& event) const; // splashes and splinters, with their sounds

    ShipPlan plan;
    physics::VesselDesc vessel;
    runtime::BreakableModel model;
    Array<render::MaterialId> materials[kShipColors]; // by Stuff
    render::MaterialId canvas[kShipColors]{}, flag[kShipColors]{};
    render::MeshId yards[kSails]{}, bundles[kSails]{}, rigging[kMasts]{}, barrel = 0, wheel = 0, rudder = 0, ball = 0;
    render::EffectDesc blast, splash, spray, splinters, sand;
    audio::Sound shots[3], splashes[2], cracks[3], creaks[3], tear, knock;

private:
    runtime::Engine* m_engine = nullptr;
};

// A ship that sails, fights and sinks. Not to be moved in memory.
class Ship {
public:
    static constexpr f32 kReload = 6.0f;      // seconds
    static constexpr f32 kShotSpeed = 78.0f;  // m/s
    static constexpr f32 kMostTurn = 0.3f, kLowest = -0.12f, kHighest = 0.32f; // of a gun, radians

    Ship() = default;
    ~Ship() { destroy(); }
    Ship(const Ship&) = delete;
    Ship& operator=(const Ship&) = delete;

    void create(runtime::Engine& engine, const ShipKit& kit, Vec3 at, f32 yaw, ShipColors colors);
    void destroy(); // before the engine ends
    bool exists() const { return m_engine != nullptr; }

    // What the crew is told. It takes them a while.
    struct Orders {
        f32 wheel = 0.0f;  // -1 to 1; 1: hard to the left
        f32 set = 0.0f;    // of the sails, 0 to 1
        f32 brace = 0.0f;  // angle of the yards, radians: see physics::Sail
        bool trims = false; // the crew turns the yards by itself, as the wind wants it
    } orders;

    void step(f32 dt);   // each fixed step, before the physics
    void update(f32 dt); // each frame: wheel, yards and guns turn

    struct Gun {
        f32 elevation = 0.05f, turn = 0.0f; // turn: more is to the left, seen from behind it
        f32 loads = 0.0f;   // seconds until it is ready
        f32 recoil = 0.0f;  // m
    };
    Gun guns[kGuns];
    bool usable(u32 gun) const; // it is still there, and dry
    bool ready(u32 gun) const { return usable(gun) && guns[gun].loads <= 0.0f; }
    bool fire(u32 gun);
    void muzzle(u32 gun, Vec3& at, Vec3& velocity) const; // where a shot would start, in the world
    bool aim(u32 gun, Vec3 at, Vec3 velocity);            // at something that moves; false: it cannot turn that far

    // Where somebody can lend a hand, near a place in the world.
    struct Station {
        enum class Kind : u8 { None, Helm, Ropes, Gun } kind = Kind::None;
        u32 gun = 0;
        Vec3 at{};      // the feet, in the ship
        f32 yaw = 0.0f; // compared with the ship
    };
    Station station(Vec3 feet, f32 reach = 1.3f) const;

    // --- As it is after the last step
    Transform place() const { return m_place; }
    Vec3 velocity() const { return m_velocity; }
    Vec3 toWorld(Vec3 at) const { return m_place.transformPoint(at); }
    Vec3 toShip(Vec3 at) const { return inverse(m_place).transformPoint(at); }
    f32 yaw() const; // 0: towards -z, more is left
    f32 spin() const { return m_spin; } // radians per second, to the left
    f32 wheel() const { return m_wheel; }
    f32 set() const { return m_set; }
    f32 brace() const { return m_brace; }
    physics::Vessel* vessel() const { return m_engine ? m_engine->vesselOf(entity) : nullptr; }
    bool sunk() const; // or so much of it that nobody can save it
    bool mastStands(u32 mast) const;
    bool aboard(Vec3 at) const; // on it or right above
    u32 lost() const { return m_lost; } // parts that have come off

    runtime::Entity entity;
    ShipColors colors = ShipColors::Pirate;

private:
    struct Hung { // something that moves along with a part, and falls with it
        runtime::Entity entity;
        u32 part = 0;
        Transform place; // in the ship
        bool loose = false;
    };
    struct Cloth {
        physics::Deformable body;
        runtime::Entity entity;
        u32 columns = 0, rows = 0, triangles = 0;
        struct Link {
            u32 a, b;
        };
        Array<Link> links;
        f32 made = -1.0f; // for how much of the sail that is set
    };
    u32 hang(render::MeshId mesh, u32 part, Transform place, runtime::Entity parent = {});
    void makeCloth(Cloth& cloth, u32 columns, u32 rows, render::MaterialId material, f32 uvScale, FunctionRef<Vec3(f32 u, f32 v)> at, f32 weight);
    void stretch(Cloth& cloth, FunctionRef<Vec3(f32 u, f32 v)> at);
    Vec3 corner(u32 sail, f32 u, f32 v, f32 set) const; // in the ship
    Transform carrier(u32 part) const;                  // the ship, or the part when it has come off
    bool holds(u32 part) const;
    void sail(u32 index, f32 dt);

    runtime::Engine* m_engine = nullptr;
    const ShipKit* m_kit = nullptr;
    UniquePtr<Cloth> m_sails[kSails], m_flags[2];
    Array<Hung> m_hung;
    u32 m_yards[kSails]{}, m_bundles[kSails]{}, m_barrels[kGuns]{}, m_rigging[kMasts]{}, m_wheelShown = 0, m_rudderShown = 0;
    Transform m_place, m_next; // now, and after the coming step
    Vec3 m_velocity{};
    f32 m_spin = 0.0f;
    f32 m_wheel = 0.0f, m_set = 0.0f, m_brace = 0.0f, m_swing = 0.0f, m_creak = 3.0f;
    f32 m_angles[kSails]{};
    u32 m_lost = 0;
    Pcg32 m_random{3};
};

} // namespace nt::packs::seafaring
