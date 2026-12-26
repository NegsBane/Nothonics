#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Math/DrySpace.h>
#include <Nothonics/Math/Waves.h>
#include <Nothonics/Physics/World.h>

// Water, wind, gravity zones, magnets, whirls and explosions.
//
//   ForceFields fields;
//   const u32 sea = fields.add(ForceField::water(0.0f));          // floats what is lighter than water
//   fields.at(sea).waves[0] = {{1, 0}, 0.4f, 12.0f};              // 0.4 m high, 12 m long
//   fields.add(ForceField::wind(Vec3{6, 0, 2}, 0.3f));
//   each step:  fields.apply(world, dt); world.step(dt);
//
// The forces are integrated so that they stay stable for light bodies and strong drag. Sleeping bodies stay
// asleep in calm water and constant fields, and are kept awake by what changes: waves, wind and flowing water.
namespace nt::physics {

using Wave = WaterWave;

enum class Falloff : u8 {
    None,          // the same everywhere in range
    Linear,        // down to nothing at the range
    InverseSquare, // like a planet: `strength` at the radius, less inside it
};

struct ForceField {
    enum class Type : u8 { Fluid, Wind, Directional, Point, Whirl };
    Type type = Type::Directional;
    bool enabled = true;

    // Where it acts: inside a convex shape at this pose, or everywhere. Fluids fill the shape up to its top, or
    // everywhere the space below pose.position.y.
    bool everywhere = true;
    Shape volume;
    Pose pose;
    u32 layers = 0xFFFFFFFFu; // bodies on any of these layers

    // Fluid: how it flows; Wind: the air's speed; Directional: an acceleration
    Vec3 velocity{};
    // Directional, Point, Whirl: m/s^2 for everything (like gravity), or newtons for every body
    bool acceleration = true;

    // Fluid and Wind
    f32 density = 1000.0f;    // kg/m^3; water 1000, salt water 1025, air 1.2, honey 1400
    f32 drag = 1.0f;          // coefficient: 0.05 streamlined, 0.5 ball, 1 box
    // Fluid
    f32 viscosity = 0.5f;     // slows bodies as heavy as the fluid by this much per second, also at low speed
    f32 turningDrag = 1.0f;   // the same for rotation
    Wave waves[kMaxWaves];    // see makeSea
    // Wind
    f32 gusts = 0.0f;         // 0 to 1: how much its strength and direction vary
    f32 gustSize = 15.0f;     // m
    f32 shelter = 0.0f;       // static bodies this far upwind keep it away; 0: nothing does

    // Point (pulls towards the pose; negative: pushes away) and Whirl (turns around the pose's y axis)
    f32 strength = 0.0f;
    f32 range = 10.0f;        // m, from the point or axis
    Falloff falloff = Falloff::Linear;
    f32 radius = 1.0f;        // InverseSquare: of the planet
    f32 inward = 0.0f;        // Whirl: pull towards the axis,
    f32 lift = 0.0f;          // and along it

    static ForceField water(f32 level, Vec3 flow = {});
    static ForceField waterIn(const Shape& volume, const Pose& pose, Vec3 flow = {});
    static ForceField wind(Vec3 velocity, f32 gusts = 0.0f);
    static ForceField zone(const Shape& volume, const Pose& pose, Vec3 acceleration); // e.g. no gravity: -world.gravity()
    static ForceField point(Vec3 center, f32 strength, f32 range, Falloff falloff = Falloff::Linear);
    static ForceField planet(Vec3 center, f32 radius, f32 surfaceGravity);
    static ForceField whirl(const Pose& pose, f32 strength, f32 range, f32 inward, f32 lift);
};

class ForceFields {
public:
    f64 time = 0.0; // of waves and gusts, seconds

    u32 add(const ForceField& field);
    void remove(u32 id);
    void clear();
    bool alive(u32 id) const { return id < m_fields.size() && m_fields[id].used; }
    ForceField& at(u32 id) { return m_fields[id].field; }
    const ForceField& at(u32 id) const { return m_fields[id].field; }
    u32 count() const { return m_count; }

    // Before World::step(), with the same dt. Advances the time. Wakes bodies where a field has changed.
    void apply(World& world, f32 dt);

    // --- For what is not a body: cloth, particles, plants, swimming characters, cameras ------------------------
    Vec3 windAt(Vec3 position) const;
    // False outside of any fluid's volume. The point is under water if it lies below the surface.
    bool fluidAt(Vec3 position, f32& surfaceHeight, Vec3* flow = nullptr) const;
    // The insides of hulls, for the next step: bodies in there do not swim. fluidAt() does not know them, because the hull
    // itself lies in the water. The Engine sets those of its SailingVessels.
    void setDry(Span<const DryPlace> places);
    Span<const DryPlace> dry() const { return m_dry.span(); }
    bool dryAt(Vec3 position) const;
    // Of all Directional, Point and Whirl fields that are accelerations.
    Vec3 accelerationAt(Vec3 position) const;

    void shiftOrigin(Vec3 offset);

private:
    struct Slot {
        ForceField field;
        bool used = false;
        ForceField last; // as it was applied, to notice changes
        bool applied = false;
        WaveField waves; // at wavesTime: many ask for the same moment
        f64 wavesTime = -1.0;
    };
    struct Region {
        Aabb box;
        bool everywhere;
    };
    static Region regionOf(const ForceField& field);
    void applyFluid(World& world, const ForceField& field, const WaveField& waves, BodyId id, f32 dt) const;
    void applyWind(World& world, const ForceField& field, BodyId id, f32 dt) const;
    WaveField wavesOf(const ForceField& field) const;
    Vec3 airSpeed(const ForceField& field, Vec3 position) const;

    Array<Slot> m_fields;
    Array<DryPlace> m_dry;
    Array<Region> m_left; // by removed fields: what sleeps there must wake up
    u32 m_count = 0;
    Vec3 m_origin{}; // all shifts together: waves and gusts go on where they were
};

// The part of a solid shape below the plane dot(normal, p) = offset: its volume, and the middle of it.
f32 submergedVolume(const Shape& shape, const Pose& pose, Vec3 normal, f32 offset, Vec3& center);
// The area of the shape's silhouette, seen along a direction; approximate for hulls and compounds.
f32 silhouetteArea(const Shape& shape, const Pose& pose, Vec3 direction);

struct ExplosionDesc {
    Vec3 center{};
    f32 radius = 5.0f;
    f32 strength = 200.0f;  // impulse per area at the center, N s/m^2: light and large things fly farthest
    f32 maxSpeed = 40.0f;   // that bodies can gain, m/s
    f32 lift = 0.3f;        // tilts the push upwards, which looks more dramatic
    bool shadowed = true;   // static bodies in between protect from it
    QueryFilter filter;
};
// Pushes the dynamic bodies around at once; visits each with its impulse. Returns how many there were.
u32 explode(World& world, const ExplosionDesc& desc, FunctionRef<void(BodyId, Vec3 impulse)> visit = [](BodyId, Vec3) {});

} // namespace nt::physics
