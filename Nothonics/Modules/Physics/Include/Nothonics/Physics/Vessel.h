#pragma once

#include <Nothonics/Physics/ForceFields.h>

// Boats and ships: a body that is kept up by the shape of its hull, on the waves of the ForceFields, driven by the wind in
// its sails or by an engine, and steered by a rudder. Water comes in through holes, and the weight of it pulls the ship
// down until it sinks.
//
//   VesselDesc desc;
//   makeFloatCells(hullMesh, 4, 12, desc.cells);          // a closed mesh: the hull up to the deck
//   divideHolds(desc.cells, 3);
//   desc.waterline = -0.6f;                               // where the water is when it is at rest
//   Vessel ship(world, body, desc);
//   each step:  ship.rudder = 0.3f;  ship.sails[0].angle = 0.5f;
//               ship.step(fields, dt);  fields.apply(world, dt);  world.step(dt);
//   ship.addHole({1.9f, -0.2f, 3}, 0.2f);                 // the sea, or only the higher waves, come in here
//
// The space of the ship: -z is ahead, y up. It need not weigh what a real one of its size does: lift, sails, rudder and the
// water in it all count as if it did, by the waterline.
namespace nt::geometry {
struct Mesh;
}

namespace nt::physics {

// The hull as upright columns that the water lifts, each by the part of it that is under water.
struct FloatCell {
    Vec3 bottom{};
    f32 height = 1.0f, area = 1.0f;
    u32 hold = 0; // that it belongs to
};
// Columns through a closed mesh: `across` times `along` over its bounds, where there is any.
void makeFloatCells(const geometry::Mesh& hull, u32 across, u32 along, Array<FloatCell>& cells);
// Bulkheads across the ship make `count` holds of the same length, the first one at the bow.
void divideHolds(Array<FloatCell>& cells, u32 count);

struct SailDesc {
    Vec3 center{};           // where the wind pushes
    f32 area = 40.0f;        // m^2
    f32 mostAngle = 1.1f;    // that the yard turns to either side, radians
};
struct Sail {
    f32 angle = 0.0f; // of the yard: 0 across the ship; more turns its left end back (about +y)
    f32 set = 1.0f;   // 0: furled, 1: all of it
    f32 whole = 1.0f; // what is left of the cloth; 0: gone, with its mast
    Vec3 force{};     // of the last step, newtons in the world
};

struct VesselHole {
    Vec3 at{};
    f32 area = 0.1f; // m^2
};

struct VesselDesc {
    Array<FloatCell> cells;
    f32 waterline = 0.0f;     // height in the ship at which it swims, level and empty
    Vec3 ballast{0, -1, 0};   // the weight of the ship acts here, however it is built: low ones come back up
    Array<SailDesc> sails;
    Array<VesselHole> hatches; // open ones, where water comes in once the deck is under

    f32 windPower = 1.0f;     // of the sails, compared with real ones: games are less patient
    f32 heeling = 0.4f;       // how much the sails tip the ship, 0 to 1
    // How the water holds it, per second at 1 m/s and per second at any speed
    f32 dragAhead = 0.012f, dragAheadSlow = 0.004f;
    f32 dragAside = 0.55f, dragAsideSlow = 0.25f;
    f32 dragUp = 0.35f, dragUpSlow = 0.9f;
    // Small boats lean with every wave, more than people can stand on. 0: as they do; 1: only the mean height of the water below
    // her lifts her, and its slope not at all
    f32 steady = 0.0f;
    // How fast the water takes the rolling and pitching out of her, per second, beside what its drag does. A light hull with nobody in
    // it that moves has so little of that, that it rolls more with every wave until it lies on its side
    f32 calms = 0.0f;
    Vec3 rudderAt{0, -1, 10};
    f32 rudderPower = 0.05f;  // turning, times the speed squared
    f32 rudderSlow = 0.02f;   // and what is left of it at low speed

    f32 permeability = 0.9f;  // how much of a hold water can fill: the rest is timber and cargo
    f32 leaking = 1.0f;       // how fast it comes in, compared with a real hole
    f32 bulkheadGaps = 0.12f; // m^2 between two holds
};

class Vessel {
public:
    // Its body must be there already. Water and wind of the fields leave it alone from now on: this does it.
    Vessel(World& world, BodyId body, const VesselDesc& desc);

    // What the crew does
    f32 rudder = 0.0f;   // -1 to 1: turns to the left
    f32 push = 0.0f;     // m/s^2 ahead: engines, oars
    Array<Sail> sails;   // as in VesselDesc
    f32 pump = 0.0f;     // m^3 per second that go overboard

    // Before ForceFields::apply() and World::step().
    void step(const ForceFields& fields, f32 dt);

    // In the ship's space. Holes that are near each other are one.
    void addHole(Vec3 at, f32 area);
    // So much of the holes around there is closed, the nearest first. Returns how much of it was open.
    f32 closeHole(Vec3 at, f32 area, f32 reach = 1.5f);
    void addWater(u32 hold, f32 volume);
    void repair(bool alsoDry = true); // no holes, no water

    Span<const VesselHole> holes() const { return m_holes.span(); }
    u32 holdCount() const { return m_holds.size(); }
    f32 water(u32 hold) const { return m_holds[hold].water; } // m^3
    f32 room(u32 hold) const { return m_holds[hold].room; }
    f32 level() const;              // of the water in it, in the world, where it stands highest; far below when there is none
    f32 flooded() const;            // 0 to 1, of all holds
    f32 inflow() const { return m_inflow; } // m^3 per second at the last step
    f32 submerged() const { return m_submerged; } // the part of the hull that is under water
    bool sunk() const { return m_sunk; } // it has gone down, and will not come back
    f32 speed() const { return m_speed; } // ahead, m/s
    Vec3 wind() const { return m_wind; }  // that the sails feel, in the world
    // The angle at which this wind pushes a sail forward best.
    f32 bestAngle(u32 sail) const;
    // How much of what the wind could give the sails do give: 0 to 1, below 0 when they are blown backwards.
    f32 trim() const;
    BodyId body() const { return m_body; }
    const VesselDesc& desc() const { return m_desc; }

private:
    struct Hold {
        f32 water = 0.0f, room = 0.0f;
        f32 level = -1e9f; // of the water in it, in the world
    };
    struct Column { // a cell as it stands in the world
        Vec3 low, high;
    };
    f32 levelFor(u32 hold, f32 water) const;

    World& m_world;
    BodyId m_body;
    VesselDesc m_desc;
    Array<VesselHole> m_holes;
    Array<Hold> m_holds;
    Array<Column> m_columns;
    Array<f32> m_surface; // above each cell in the last step
    f32 m_heft = 1.0f;    // its mass, compared with that of the water that it displaces
    f32 m_volume = 0.0f;
    f32 m_inflow = 0.0f, m_submerged = 0.0f, m_speed = 0.0f;
    Vec3 m_wind{};
    bool m_sunk = false;
};

} // namespace nt::physics
