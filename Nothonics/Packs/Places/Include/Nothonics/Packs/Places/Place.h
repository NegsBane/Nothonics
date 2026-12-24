#pragma once

#include <Nothonics/Packs/Medieval/Kit.h>
#include <Nothonics/Runtime/Engine.h>

// Dungeons and towns from a plan of cells, as generators and editors make them: "wall", "floor", "door", "table". Three people
// walk side by side through a corridor of one cell, and two through a door.
//
//   PlacePlan plan;  plan.resize(40, 30, true);  plan.set(3, 4, placeCell("floor")); ...
//   PlaceKit kit;    kit.create(engine);          // once: what all places are made of
//   Place place;     place.build(engine, kit, things, plan);
//   each frame:      place.update(dt, walkers, whoIsSeen);  // doors open for them, and roofs go when they are below
namespace nt::packs::places {

inline constexpr f32 kCell = 3.0f; // meters

enum class What : u8 { Nothing, Floor, Wall, Door, Thing, Ornament, Hazard };
enum class Ground : u8 { Flags, Grass, Sand, Snow, Paving, Cave, Mosaic, Dirt, Planks, Gravel, Cobbles, Soil, Water, Lava, Ice, Pit, Count };

// The words that plans are made of. Unknown ones are floor.
u32 placeCell(StringView name);
u32 placeCells(); // how many there are
const char* placeCellName(u32 cell);
What whatIs(u32 cell);
Ground groundOf(u32 cell);
bool walkable(u32 cell);

struct PlacePlan {
    u32 width = 0, height = 0; // cells; x goes east (+x), y goes south (+z)
    bool inside = true;        // under the earth, with a ceiling. False: a town under the sky
    u32 seed = 1;
    Array<u8> cells;
    u32 walls = 0, floors = 0; // sRGB: other colors than the usual ones
    Ground around = Ground::Grass; // under the sky: what goes on beyond the cells. Water for a ship's deck, sand for a town in the desert

    void resize(u32 w, u32 h, bool isInside) { width = w, height = h, inside = isInside, cells.clear(), cells.resize(w * h); }
    bool has(i32 x, i32 y) const { return x >= 0 && y >= 0 && x < static_cast<i32>(width) && y < static_cast<i32>(height); }
    u32 at(i32 x, i32 y) const { return has(x, y) ? cells[static_cast<u32>(y) * width + static_cast<u32>(x)] : 0u; } // 0: nothing
    void set(u32 x, u32 y, u32 cell) { cells[y * width + x] = static_cast<u8>(cell); }
};

// Materials and models that all places share.
class PlaceKit {
public:
    void create(runtime::Engine& engine);
    render::MaterialId ground(Ground kind, u32 color = 0);
    render::MaterialId wall(u32 cell, u32 color = 0);
    render::MaterialId material(u32 which) const { return m_paints[which]; }
    render::MeshId model(u32 cell); // kInvalidMesh: has none
    const Array<render::MaterialId>& paints() const { return m_paints; }
    render::MaterialId glow(u32 color); // of marks on the ground
    // Snow on leaves, needles and stones, from 0 to 1. The ground is white where the plan or the land says so.
    void frost(f32 much);
    render::MaterialId roof{}, leaf{}, needles{}, bark{}, stone{};
    render::MeshId boulders[3] = {render::kInvalidMesh, render::kInvalidMesh, render::kInvalidMesh}; // some 2 m wide; two materials
    render::MeshId oak = render::kInvalidMesh, pine = render::kInvalidMesh, palm = render::kInvalidMesh;
    render::EffectDesc fire, embers;

private:
    struct Tinted {
        u32 key, color;
        render::MaterialId material;
    };
    runtime::Engine* m_engine = nullptr;
    Array<render::MaterialId> m_paints;
    Array<render::MeshId> m_models;
    Array<Tinted> m_tinted;
    f32 m_frost = 0.0f;
};

class Place {
public:
    // Bodies on this layer keep people out of water and off the edges, but nobody sees them and arrows pass.
    static constexpr u32 kBarrierLayer = 4;

    void build(runtime::Engine& engine, PlaceKit& kit, medieval::MedievalKit& things, const PlacePlan& plan);
    void clear();
    void change(u32 x, u32 y, u32 cell); // a wall that opens, a thing that is built
    void lock(u32 x, u32 y, bool locked); // doors stay shut for everybody
    void update(f32 dt, Span<const Vec3> walkers, Vec3 seen);
    const PlacePlan& plan() const { return m_plan; }
    // Frames that shine on the ground, instead of those before: where something could be built, or is planned.
    struct Mark {
        i32 x, y;
        u32 color; // sRGB
    };
    void mark(Span<const Mark> marks);

    Vec3 at(i32 x, i32 y) const { return {(static_cast<f32>(x) + 0.5f) * kCell, 0, (static_cast<f32>(y) + 0.5f) * kCell}; }
    void cellAt(Vec3 place, i32& x, i32& y) const; // the nearest one where somebody can stand
    bool open(i32 x, i32 y) const { return m_plan.has(x, y) && walkable(m_plan.at(x, y)) && !isLocked(x, y); }
    // Where to go first on the way there, around all walls. The same place, if there is no way.
    Vec3 way(u32 who, Vec3 from, Vec3 to, f32 radius = 0.3f);
    bool sees(Vec3 from, Vec3 to) const; // over furniture, but not through walls and shut doors
    f32 tall() const { return m_plan.inside ? 4.0f : 3.2f; }
    u32 torches() const { return m_torches; }

private:
    struct Section {
        Array<runtime::Entity> entities;
        bool stale = true;
    };
    struct Door {
        i32 x, y;
        bool across; // people go through along x
        bool locked, iron;
        runtime::Entity leaf[2];
        runtime::Entity bolt; // stands in the way while it is locked
        f32 open = 0.0f, side = 1.0f;
    };
    struct Roof {
        runtime::Entity entity;
        Array<u32> cells;
        f32 shown = 1.0f;
    };
    struct Route {
        u32 who;
        i32 toX, toY, fromX, fromY;
        f32 age;
        Array<Vec3> points;
    };
    bool wallish(i32 x, i32 y) const;
    bool isLocked(i32 x, i32 y) const;
    bool clearLine(Vec3 from, Vec3 to, f32 radius) const;
    Door* doorAt(i32 x, i32 y);
    void buildSection(u32 sx, u32 sy);
    void buildRoofs();
    void drop(runtime::Entity entity);
    void addDoor(Section& section, i32 x, i32 y);
    void addThing(Section& section, i32 x, i32 y);
    void find(Route& route, i32 fx, i32 fy, i32 tx, i32 ty, Vec3 to);

    static constexpr u32 kSection = 10; // cells
    runtime::Engine* m_engine = nullptr;
    PlaceKit* m_kit = nullptr;
    medieval::MedievalKit* m_things = nullptr;
    PlacePlan m_plan;
    Array<Section> m_sections;
    u32 m_across = 0;
    Array<Door> m_doors;
    Array<u32> m_locked; // cells
    Array<Roof> m_roofs;
    Array<Route> m_routes;
    Array<runtime::Entity> m_others;
    runtime::Entity m_marks;
    Array<render::MeshId> m_meshes; // made for this place
    f32 m_time = 0.0f;
    u32 m_torches = 0;
};

} // namespace nt::packs::places
