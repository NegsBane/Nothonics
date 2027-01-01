#pragma once

#include <Nothonics/Core/Random.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>
#include <Nothonics/Packs/Seafaring/Looks.h>
#include <Nothonics/Packs/Seafaring/ShipModel.h>
#include <Nothonics/Physics/Deformable.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::packs::seafaring {

struct ShipShape;

// Everything that ships are made of, shared by all of them. Must outlive them.
//
//   ShipKit kit;   kit.make(engine);
//   Ship ship;     ship.create(engine, kit, {0, 0, 0}, 0.0f, pirateLook());
//   each fixed step:  ship.orders.set = 1.0f;  ship.orders.wheel = 0.4f;  ship.step(dt);
//   each frame:       ship.update(dt);
//   at any time:      ship.dress(look);   while somebody hammers, in the step:  ship.mend(feet, dt);
//   world.read(cursor, [&](const ShotEvent& e) { kit.show(e); });
//
// With a library of models the ship is one of three that look better, furnished below the deck. Its files take a moment:
//
//   kit.make(engine, &library, 2);   each frame: if (kit.update()) ...   // now ships can be created
//
// Smaller vessels are made of files alone, each with its own way to sail:  kit.make(engine, &library, 1, ShipKind::Cog);
class ShipKit {
public:
    // The layer of splinters and planks that do not stop anybody.
    static constexpr u32 kDebrisLayer = 2;
    // The layer of the cabin's door leaves, which move along with their ship without touching it.
    static constexpr u32 kDoorLayer = 1u << 20;
    static constexpr u32 kCannonball = 0x5EA; // ShotDesc::kind

    static constexpr u32 kVersions = 3; // of the great ship
    static u32 versions(ShipKind kind);
    bool make(runtime::Engine& engine, models::ModelLibrary* library = nullptr, u32 version = 1, ShipKind kind = ShipKind::GreatShip);
    bool update();                         // once per frame until it is true: everything has arrived
    bool ready() const { return m_ready; } // at once, without a library
    void show(const runtime::ShotEvent& event) const; // splashes and splinters, with their sounds

    ShipPlan plan;
    physics::VesselDesc vessel;
    runtime::BreakableModel model;                 // without a library
    const runtime::BreakableModel& hull() const;   // the one to use
    const ShipShape* shape() const { return m_shape ? m_shape.get() : nullptr; }
    // A material of the library, in a color; false if there is none
    bool surface(StringView name, const LinearColor& tint, render::MaterialDesc& out) const;
    asset::AssetHandle<runtime::Model> figureModel(Figure which) const;
    struct Extra { // rugs, lanterns, ropes: they hang on a part
        render::MeshId mesh;
        u32 part;
    };
    Array<Extra> extras;
    struct Cloth { // what ships are painted on, in light colors
        render::MaterialDesc boards, wood, side, sail; // side: the band along the guns
        asset::Image planks, canvas;
    } base;
    render::MeshId figure(Figure which) const; // made when they are first asked for
    render::MeshId patch(u32 part) const;
    render::MeshId yards[kSails]{}, bundles[kSails]{}, rigging[kMasts]{}, barrel = 0, wheel = 0, rudder = 0, doors[2]{}, ball = 0, hammer = 0;
    render::MeshId rudders[2]{}, oars[2]{}, line = 0; // of the smaller ones; line: a rope of a meter, along y
    render::EffectDesc blast, splash, spray, splinters, sand;
    audio::Sound shots[3], splashes[2], cracks[3], creaks[3], tear, knock;

private:
    struct Surface {
        String name;
        asset::AssetHandle<runtime::RenderMaterial> file;
    };
    bool makeOwn();
    void take(const ShipShape& shape);

    runtime::Engine* m_engine = nullptr;
    models::ModelLibrary* m_library = nullptr;
    asset::AssetHandle<ShipShape> m_shape;
    Array<Surface> m_surfaces;
    u32 m_version = 1;
    bool m_ready = false;
    mutable Array<render::MeshId> m_figures, m_patches;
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

    void create(runtime::Engine& engine, const ShipKit& kit, Vec3 at, f32 yaw, const ShipLook& look);
    void destroy(); // before the engine ends
    bool exists() const { return m_engine != nullptr; }

    void dress(const ShipLook& look); // sails, paint, wood, cannons and figurehead change at once
    const ShipLook& look() const { return m_look; }
    const ShipPlan& plan() const { return m_kit->plan; } // only while it exists

    // What the crew is told. It takes them a while.
    struct Orders {
        f32 wheel = 0.0f;  // -1 to 1; 1: hard to the left
        f32 set = 0.0f;    // of the sails, 0 to 1
        f32 brace = 0.0f;  // angle of the yards, radians: see physics::Sail
        bool trims = false; // the crew turns the yards by itself, as the wind wants it
        bool door = false;  // of the cabin: open
        f32 row = 0.0f;     // -1 to 1: those at the oars pull her ahead, or astern
    } orders;

    // A stroke of an oar: 0 to 0.42 the blade goes aft through the water, and then forward above it. ahead: radians toward the bow,
    // down: how far it dips below the level, when its lock lies so high above the water
    static void stroke(f32 phase, f32 height, f32 length, f32& ahead, f32& down);
    // Where an oar is now, in the ship: laid out along its own +x from where it turns, or from the lower hand on a paddle
    Transform oar(u32 index) const;
    f32 reaches[2] = {1.0f, 1.0f}; // of a small boat's oars: how far the arms of whoever holds them reach, 1 for a grown human. Short ones make a short stroke
    u32 manned = kMaxU32; // bits: which paddles somebody holds. The others lie in the boat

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

    // What somebody with a hammer can put back who stands near a place in the world: planks, decks, rails; also those below the
    // deck, from its edge. Masts and guns take a shipyard.
    struct Damage {
        u32 part = kMaxU32;
        Vec3 at{}; // in the ship
        bool leaks = false;
        explicit operator bool() const { return part != kMaxU32; }
    };
    static constexpr f32 kMendTime = 1.1f; // seconds for a part
    Damage damage(Vec3 feet) const;        // the next one to mend; leaks go first
    // In each step while they work on it. False: there is nothing to do here.
    bool mend(Vec3 feet, f32 dt);
    f32 mending() const { return m_mended / kMendTime; } // 0 to 1, of the part at hand
    u32 patched() const { return m_patched; }            // parts, so far
    const Array<u32>& damaged() const { return m_damaged; } // all parts that can be mended
    f32 pumps = 0.2f; // by the crew, m^3 per second: enough for small holes

    // The cabin's door. It stops whoever walks, unless it is open.
    f32 door() const { return m_door; }                // 0: closed, to 1: open
    bool nearDoor(Vec3 feet, f32 reach = 1.6f) const; // somebody there can open it

    // Where somebody can lend a hand, near a place in the world.
    struct Station {
        enum class Kind : u8 { None, Helm, Ropes, Gun } kind = Kind::None;
        u32 gun = 0;
        Vec3 at{};      // the feet, in the ship
        f32 yaw = 0.0f; // compared with the ship
    };
    Station station(Vec3 feet, f32 reach = 1.3f) const;

    // Where somebody at `from` has to go next who wants to get to `to`, both in the world: over a stair to another deck, around an
    // opening in this one. Only for the smaller vessels, whose files say where their stairs are; else `to`.
    Vec3 way(Vec3 from, Vec3 to) const;
    bool sheltered(Vec3 feet) const; // below a deck, or in the cabin
    bool astern(Vec3 feet) const;    // on the after deck of a galley, whose ornament is behind them: a camera looks over it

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
    f32 rowing() const { return m_row; } // as orders.row
    physics::Vessel* vessel() const { return m_engine ? m_engine->vesselOf(entity) : nullptr; }
    bool sunk() const; // or so much of it that nobody can save it
    bool mastStands(u32 mast) const;
    bool aboard(Vec3 at) const; // on it or right above, or inside of it
    u32 lost() const { return m_lost; } // parts that have come off

    runtime::Entity entity;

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
    void showFigure();
    u32 hang(render::MeshId mesh, u32 part, Transform place, runtime::Entity parent = {});
    void makeCloth(Cloth& cloth, u32 columns, u32 rows, render::MaterialId material, FunctionRef<Vec2(Vec3 p, f32 u, f32 v)> uv, FunctionRef<Vec3(f32 u, f32 v)> at, f32 weight);
    void stretch(Cloth& cloth, FunctionRef<Vec3(f32 u, f32 v)> at);
    Vec3 corner(u32 sail, f32 u, f32 v, f32 set) const; // in the ship
    Transform carrier(u32 part) const;                  // the ship, or the part when it has come off
    bool holds(u32 part) const;
    void sail(u32 index, f32 dt);
    void survey(); // what has been lost
    void nailOver(u32 part);
    Transform leaf(u32 door) const; // in the ship
    void turnDoors(f32 dt);
    void row(f32 dt);
    void showOars(f32 dt);
    Transform paddle(u32 index) const;
    void showLines();
    void carryPeople(bool exists = true);

    runtime::Engine* m_engine = nullptr;
    const ShipKit* m_kit = nullptr;
    UniquePtr<Cloth> m_sails[kSails], m_flags[2];
    Array<Hung> m_hung;
    u32 m_yards[kSails]{}, m_bundles[kSails]{}, m_barrels[kGuns]{}, m_rigging[kMasts]{}, m_wheelShown = 0, m_rudderShown = 0, m_ruddersShown[2]{}, m_oarsShown = 0, m_linesShown = 0, m_doorsShown[2]{}, m_figureShown = 0;
    Transform m_place, m_next; // now, and after the coming step
    Vec3 m_velocity{};
    f32 m_spin = 0.0f;
    f32 m_wheel = 0.0f, m_set = 0.0f, m_brace = 0.0f, m_swing = 0.0f, m_door = 0.0f, m_creak = 3.0f;
    f32 m_angles[kSails]{};
    f32 m_row = 0.0f, m_stroke = 0.0f, m_out = 0.0f; // of the oars: how hard, where in the stroke, and whether they are out
    physics::BodyId m_leaves[2];
    u32 m_group = 0; // of the ship and the people on it: physics::CollisionFilter
    u32 m_lost = 0, m_version = 0, m_patched = 0;
    Array<u32> m_damaged;
    f32 m_mended = 0.0f, m_knock = 0.0f; // seconds
    u32 m_job = kMaxU32;
    bool m_works = false;

    // Its own colors, for as long as this object lives
    ShipLook m_look;
    const ShipKit* m_painted = nullptr;
    Array<render::MaterialId> m_materials; // by Stuff
    render::MaterialId m_plain = 0, m_emblem = 0, m_bundle = 0, m_flag = 0; // of the sails
    render::TextureId m_pictures[4];
    Pcg32 m_random{3};
};

} // namespace nt::packs::seafaring
