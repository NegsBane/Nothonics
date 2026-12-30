#pragma once

#include <Nothonics/Packs/Medieval/Kit.h>
#include <Nothonics/Packs/Models/Houses.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>
#include <Nothonics/Runtime/Engine.h>

// Dungeons and towns from a plan of cells, as generators and editors make them: "wall", "floor", "door", "table". Three people
// walk side by side through a corridor of one cell, and two through a door.
//
//   PlacePlan plan;  plan.resize(40, 30, true);  plan.set(3, 4, placeCell("floor")); ...
//   PlaceKit kit;    kit.create(engine);          // once: what all places are made of
//   Place place;     place.build(engine, kit, things, plan);
//   each frame:      place.update(dt, walkers, whoIsSeen);  // doors open for them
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
bool leansOn(u32 cell); // it stands with its back against a wall

struct PlacePlan {
    u32 width = 0, height = 0; // cells; x goes east (+x), y goes south (+z)
    bool inside = true;        // under the earth, with a ceiling. False: a town under the sky
    u32 seed = 1;
    Array<u8> cells;
    u32 walls = 0, floors = 0; // sRGB: other colors than the usual ones
    // Under the sky: what goes on beyond the cells, and where a cell is "void". Water for a ship's deck, sand for a town in the desert
    Ground around = Ground::Grass;
    f32 beyond = 400.0f; // m: so far it goes on. Less where a Backdrop takes over (BackdropPlan::apron)

    // Whole buildings on free ground, with rooms, stairs and doors of their own. They take their cells: nothing else may be there.
    struct Home {
        u32 kind = models::kNoKind;     // of the library, "Buildings/House"
        i32 x = 0, y = 0, w = 3, h = 3; // the lot
        u32 door = 0;                   // which way it looks: 0 south (+z), 1 east, 2 north, 3 west. The cells there must be free
        u32 luck = 0;                   // chooses among the versions that fit into the lot; there is none if none does
    };
    Array<Home> homes;

    void resize(u32 w, u32 h, bool isInside) { width = w, height = h, inside = isInside, cells.clear(), cells.resize(w * h); }
    bool has(i32 x, i32 y) const { return x >= 0 && y >= 0 && x < static_cast<i32>(width) && y < static_cast<i32>(height); }
    u32 at(i32 x, i32 y) const { return has(x, y) ? cells[static_cast<u32>(y) * width + static_cast<u32>(x)] : 0u; } // 0: nothing
    void set(u32 x, u32 y, u32 cell) { cells[y * width + x] = static_cast<u8>(cell); }
};

// Materials and models that all places share. luck: which version; the same number gives the same one.
class PlaceKit {
public:
    void create(runtime::Engine& engine);
    void rest(); // lets go of all that places have used. Nothing may show it anymore
    render::MaterialId ground(Ground kind, u32 color = 0, u32 luck = 0);
    render::MaterialId wall(u32 cell, u32 color = 0, u32 luck = 0);
    render::MaterialId roof(u32 luck);
    // What a roof is covered with: thatch lies thick and steep, slate and tiles thin. Its edge is seen all around a roof
    struct Roofing {
        render::MaterialId cover, edge; // edge: of its cut side, above the board along the eaves
        f32 thick, edgeHigh;            // how far the top lies over the boards below it, and how much of its side is seen, m
        f32 pitch;                      // how much it rises for each meter
    };
    Roofing roofing(u32 luck);
    render::MaterialId plain(u32 color, f32 roughness, f32 nits = 0.0f);
    render::MaterialId glow(u32 color) { return plain(color, 0.5f, 9000.0f); } // of marks on the ground
    u32 kindFor(u32 cell, u32 luck) const; // of the library; models::kNoKind: has none
    // What is not in the library: a mesh, and its materials
    render::MeshId drawn(u32 cell);
    const Array<render::MaterialId>& paints() const { return m_paints; }
    // Snow on leaves and needles, from 0 to 1. The ground is white where the plan or the land says so.
    void frost(f32 much) { library.frost(much); }
    models::ModelLibrary library;
    render::EffectDesc fire, embers;

private:
    struct Plain {
        u32 color;
        f32 roughness, nits;
        render::MaterialId material;
    };
    render::MaterialId version(const char* name, u32 luck, u32 color);
    runtime::Engine* m_engine = nullptr;
    Array<render::MaterialId> m_paints;
    Array<render::MeshId> m_drawn;
    Array<Plain> m_plain;
};

class Place {
public:
    // Bodies on this layer keep people out of water and off the edges, but nobody sees them and arrows pass.
    static constexpr u32 kBarrierLayer = 4;

    void build(runtime::Engine& engine, PlaceKit& kit, medieval::MedievalKit& things, const PlacePlan& plan);
    void clear();
    // A wall that opens, a thing that is built. A "chest" that becomes an "open_chest" lifts its lid, and the handle of a "lever"
    // that becomes a "pulled_lever" goes over to the other side and stays there
    void change(u32 x, u32 y, u32 cell);
    void lock(u32 x, u32 y, bool locked); // doors stay shut for everybody
    void update(f32 dt, Span<const Vec3> walkers, Vec3 seen);
    const PlacePlan& plan() const { return m_plan; }
    // Frames that shine on the ground, instead of those before: where something could be built, or is planned.
    // A mark can also show what would stand there (it hovers, and stops nobody), and how far the work on a cell is.
    struct Mark {
        i32 x, y;
        u32 color;        // sRGB
        u32 cell = 0;     // not 0: this is shown there, as a plan of it
        f32 done = -1.0f; // 0 to 1: a bar over the cell. Less than 0: none
    };
    void mark(Span<const Mark> marks);
    u32 shown() const { return m_plans.size(); }     // marks that show a thing or a bar
    u32 leaving() const { return m_leaving.size(); } // things that were taken away and are still falling or sinking

    Vec3 at(i32 x, i32 y) const { return {(static_cast<f32>(x) + 0.5f) * kCell, 0, (static_cast<f32>(y) + 0.5f) * kCell}; }
    void cellAt(Vec3 place, i32& x, i32& y) const; // the nearest one where somebody can stand
    bool open(i32 x, i32 y) const { return m_plan.has(x, y) && walkable(m_plan.at(x, y)) && !isLocked(x, y) && !homeAt(x, y); }
    const models::Houses& homes() const { return m_homes; }
    // How high somebody stands there: on the steps of a stair they are set down on them, not in them.
    f32 floorAt(Vec3 place, f32 radius = 0.35f) const;
    // Under the roof of a house that is built of cells. Its ceiling is solid from wall to wall: nobody jumps through it, and a
    // camera that follows somebody in the room (Engine::cameraBlocked, characters::Leader) stays below its beams and comes nearer
    bool roofed(Vec3 place) const;
    f32 roofEdge(Vec3 place) const; // how thick the edge of that roof is, all around it: its covering and the board below. 0: no roof
    // Houses of cells: rooms that share a wall or a door are one house, and all its windows and doors are of one make, which
    // fits its walls. Another house has another, and the same plan always the same. 0: no room of a house is there
    u32 houseAt(i32 x, i32 y) const { return m_house.empty() || !m_plan.has(x, y) ? 0u : m_house[static_cast<u32>(y) * m_plan.width + static_cast<u32>(x)]; }
    struct Opening { // a window or a door as it was made
        i32 x, y;
        u32 kind, version, luck; // of the library; luck chooses its colors
        bool door;
    };
    const Array<Opening>& openings() const { return m_openings; }
    // Levers: mounted on the wall at the height of a hand where there is one beside them, standing on the floor otherwise.
    // How far the handle of the one on that cell has gone over, from 0 to 1; less than 0: there is none
    f32 pulled(i32 x, i32 y) const;
    runtime::Entity leverOn(i32 x, i32 y) const;
    // What the ground of a cell looks like. Under the sky the land around goes on where the plan has nothing, and beyond it
    Ground groundOn(i32 x, i32 y) const;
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
        bool locked, bars; // bars: one sees through it
        runtime::Entity leaf[2];
        runtime::Entity gate; // instead of leaves: a gate, which has its own, or a portcullis
        bool rises = false;
        runtime::Entity bolt; // stands in the way while it is locked
        f32 open = 0.0f, side = 1.0f;
    };
    struct Roof {
        runtime::Entity entity;
        Array<u32> cells;
        f32 shown = 1.0f;
        f32 edge = 0.0f; // how high its closed edge is
    };
    struct Look { // of a house: what all its windows and doors are
        u32 window = 0; // version of the window. 0: it has none
        u32 frame = 0;  // version of the frames of its doors
        u32 luck = 0;   // chooses the doors, and the colors of all of them
    };
    struct Lever {
        i32 x, y;
        runtime::Entity entity;
        f32 at, to;  // how far the handle is over, and where it goes
        bool onWall;
        bool set = false; // the handle of the model stands as `at` says
    };
    struct Route {
        u32 who;
        i32 toX, toY, fromX, fromY;
        f32 age;
        Array<Vec3> points;
    };
    struct Plan { // what a mark shows beside its frame
        Mark mark;
        Array<runtime::Entity> entities;
        Array<f32> heights; // where each of them stands: they hover over that
        runtime::Entity bar;
    };
    struct Chest { // one that can be opened
        i32 x, y;
        runtime::Entity entity;
    };
    struct Leaving { // something that was taken away: a tree falls, anything else sinks into the ground
        runtime::Entity entity;
        Transform from;
        Vec3 over; // the way it falls. 0: it sinks
        f32 age = 0.0f;
    };
    void showPlan(Plan& plan);
    void dropPlan(Plan& plan);
    void leave(u32 x, u32 y);
    bool wallish(i32 x, i32 y) const;
    u32 luckOf(i32 x, i32 y) const;
    bool backed(i32 x, i32 y, f32& yaw) const; // by a wall: how a thing turns that stands with its back to it
    f32 faceOf(i32 x, i32 y, f32 yaw) const;   // how far from the middle of the cell the face of that wall is
    bool room(i32 x, i32 y, Array<u8>& seen, Array<u32>& cells) const; // the cells of a room that gets a roof
    void findHouses();
    Look lookAt(i32 x, i32 y) const; // of the house beside a wall or a door; of the whole place under the earth
    bool isLocked(i32 x, i32 y) const;
    bool homeAt(i32 x, i32 y) const { return !m_taken.empty() && m_taken[static_cast<u32>(y) * m_plan.width + static_cast<u32>(x)] != 0; }
    void buildHomes();
    Vec3 wayByCells(u32 who, Vec3 from, Vec3 to, f32 radius);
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
    Array<Chest> m_chests;
    Array<Lever> m_levers;
    Array<u32> m_house; // for each cell: 1 + the number of the house whose room it is, or 0
    Array<Look> m_looks; // of the houses
    Array<Opening> m_openings;
    Array<u32> m_locked; // cells
    Array<Roof> m_roofs;
    Array<Route> m_routes;
    models::Houses m_homes;
    Array<u8> m_taken; // for each cell: 1 + the number of the building on it, or 0
    Array<runtime::Entity> m_others;
    runtime::Entity m_marks;
    Array<Plan> m_plans;
    Array<Leaving> m_leaving;
    bool m_planning = false; // what is made now is only shown: it has no body and no light
    Array<render::MeshId> m_meshes; // made for this place
    f32 m_time = 0.0f;
    u32 m_torches = 0;
};

} // namespace nt::packs::places
