#pragma once

#include <Nothonics/Packs/Medieval/Kit.h>
#include <Nothonics/Packs/Models/Houses.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>
#include <Nothonics/Packs/Places/Relief.h>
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
bool sameThing(u32 before, u32 after); // the one is the other, opened or pulled: a chest, a lever. It takes no more room than before
bool leansOn(u32 cell); // it stands with its back against a wall
bool hidden(u32 cell);  // "mist": country that nobody has explored. Trees and thick fog, and nobody goes in or looks through

struct PlacePlan {
    u32 width = 0, height = 0; // cells; x goes east (+x), y goes south (+z)
    bool inside = true;        // under the earth, with a ceiling. False: a town under the sky
    u32 seed = 1;
    // Of a place that grows: where its first cell lies in the country, so that a house keeps its looks when the plan gets wider
    // or reaches farther west. 0, 0: a place as large as it will ever be
    i32 east = 0, south = 0;
    bool grows() const { return east != 0 || south != 0; }
    Array<u8> cells;
    // The floor that lies under a thing on a cell: a table on planks. Cells of floor, as many as `cells`; empty, or 0 on a cell:
    // the thing stands on what its neighbors have
    Array<u8> under;
    u32 walls = 0, floors = 0; // sRGB: other colors than the usual ones
    // How high each cell lies, in steps of Relief::kStep, as many as `cells`. Empty: all is flat. Neighbors one step
    // apart are a slope; where it is more a wall holds the higher ground, and a cell of "steps" or "timber_steps" on the lower
    // side is a flight of stairs up to it, turned and as high as it has to be (Relief). At the edge of a town it should be 0:
    // so high is the land beyond. Whole houses level their lot, within a step of the ground before their door. Under the earth walls
    // reach from the lowest ground beside them to the ceiling whatever their own level is, and a room has one ceiling, as high as its
    // highest floor needs (Place::ceiling)
    Array<i8> heights;
    bool crags = false; // what holds higher ground is rock, as in the wild, and not a wall that somebody built
    // What stands in the "mist": a cell like "tree", "pine" or "cactus" (woodOf() of Land.h knows them by the country). It counts
    // where the plan has no trees to show it. 0: as the ground around it says
    u32 wood = 0;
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

    void resize(u32 w, u32 h, bool isInside) { width = w, height = h, inside = isInside, cells.clear(), cells.resize(w * h), under.clear(), heights.clear(); }
    bool has(i32 x, i32 y) const { return x >= 0 && y >= 0 && x < static_cast<i32>(width) && y < static_cast<i32>(height); }
    u32 at(i32 x, i32 y) const { return has(x, y) ? cells[static_cast<u32>(y) * width + static_cast<u32>(x)] : 0u; } // 0: nothing
    void set(u32 x, u32 y, u32 cell) { cells[y * width + x] = static_cast<u8>(cell); }
    u32 underAt(i32 x, i32 y) const { return under.empty() || !has(x, y) ? 0u : under[static_cast<u32>(y) * width + static_cast<u32>(x)]; }
    void lay(u32 x, u32 y, u32 floor) {
        if (under.empty() && floor) under.resize(cells.size());
        if (!under.empty()) under[y * width + x] = static_cast<u8>(floor);
    }
    i32 levelAt(i32 x, i32 y) const { return heights.empty() || !has(x, y) ? 0 : heights[static_cast<u32>(y) * width + static_cast<u32>(x)]; }
    void raise(u32 x, u32 y, i32 level) {
        if (heights.empty() && level) heights.resize(cells.size());
        if (!heights.empty()) heights[y * width + x] = static_cast<i8>(level);
    }
};

// Materials and models that all places share. luck: which version; the same number gives the same one.
class PlaceKit {
public:
    void create(runtime::Engine& engine);
    void rest(); // lets go of all that places have used. Nothing may show it anymore
    render::MaterialId ground(Ground kind, u32 color = 0, u32 luck = 0);
    // Where two or three of these meet, from the lowest to the highest (kInvalidId: there are two): the shader GroundSeam. How much there
    // is of the second and the third say the vertices, as 1 less their red and their green. kinds: any number below 16 for each, four
    // bits each from the lowest on, always the same for the same ground: chance goes by it. laid: a bit for each that is of stones or
    // boards with joints. wander: how far the line gets from the middle, up to 1.5; 0: a straight joint
    render::MaterialId seam(const render::MaterialId (&grounds)[3], u32 kinds, u32 laid, f32 wander = 1.3f);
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
    // Water of a place under the sky and of one under the earth, and of the rivers of the country (render::waterSheet)
    enum class Water : u8 { Pond, Cave, River, Count };
    render::MaterialId water(Water kind);
    // What lies on walls near the ground and in corners: moss, on stone, or earth that the rain has thrown up, snow, sand
    render::MaterialId grime(bool stone, bool inside, Ground around, u32 luck);
    render::MaterialId crumbs();   // what falls off the walls of a dungeon and stays at their foot
    render::MaterialId wetStone(); // along the edge of water in a cave
    render::MaterialId glow(u32 color) { return plain(color, 0.5f, 9000.0f); } // of marks on the ground
    u32 kindFor(u32 cell, u32 luck) const; // of the library; models::kNoKind: has none
    // What is not in the library: a mesh, and its materials
    render::MeshId drawn(u32 cell);
    const Array<render::MaterialId>& paints() const { return m_paints; }
    // Snow on leaves and needles, from 0 to 1. The ground is white where the plan or the land says so.
    void frost(f32 much); // and ice along the shore of water
    models::ModelLibrary library;
    render::EffectDesc fire, embers;
    render::EffectDesc mist, parting; // the fog over one hidden cell, and what is left of it when the cell opens

private:
    struct Plain {
        u32 color;
        f32 roughness, nits;
        render::MaterialId material;
    };
    struct Seam {
        render::MaterialId of[3];
        u32 kinds;
        f32 wander;
        render::MaterialId material;
    };
    render::MaterialId version(const char* name, u32 luck, u32 color);
    runtime::Engine* m_engine = nullptr;
    render::MaterialShaderId m_seamShader = render::kStandardShader;
    Array<Seam> m_seams;
    Array<render::MaterialId> m_paints;
    Array<render::MeshId> m_drawn;
    Array<Plain> m_plain;
    render::MaterialId m_waters[static_cast<u32>(Water::Count)] = {render::kInvalidId, render::kInvalidId, render::kInvalidId};
    f32 m_ice = 0.0f;
};

class Place {
public:
    // Bodies on this layer keep people out of water and off the edges, but nobody sees them and arrows pass.
    static constexpr u32 kBarrierLayer = 4;

    void build(runtime::Engine& engine, PlaceKit& kit, medieval::MedievalKit& things, const PlacePlan& plan);
    void clear();
    // A wall that opens, a thing that is built. A "chest" that becomes an "open_chest" lifts its lid, and the handle of a "lever"
    // that becomes a "pulled_lever" goes over to the other side and stays there. Houses get their roof with the last wall that
    // closes them, and lose it with a wall too many. `under`: the floor below a thing, as PlacePlan::under
    void change(u32 x, u32 y, u32 cell, u32 under = 0);
    void raise(u32 x, u32 y, i32 level); // somebody has leveled the ground: a cell is higher or lower now (PlacePlan::heights)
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
    u32 fogs() const { // hidden cells that have fog over them now
        u32 on = 0;
        for (const Mist& mist : m_mists) on += mist.on;
        return on;
    }
    u32 leaving() const { return m_leaving.size(); } // things that were taken away and are still falling or sinking

    // The middle of a cell, on its ground
    Vec3 at(i32 x, i32 y) const {
        const f32 ax = (static_cast<f32>(x) + 0.5f) * kCell, az = (static_cast<f32>(y) + 0.5f) * kCell;
        return {ax, m_relief.at(ax, az), az};
    }
    const Relief& relief() const { return m_relief; }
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
    // fits its walls. Another house has another, and the same plan always the same. 0: no room of a house is there. A wall that
    // was broken through, or a doorway without a door, leaves the house as it is: its roof, its windows and its colors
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
    // Traps in the floor: "trap" is one that somebody has seen, "sprung_trap" has its spikes out of it, "disarmed_trap" has wedges in it.
    // When a cell becomes a sprung one its spikes shoot up, and sink halfway again after a second. How far they are out, 0 to 1; less than 0: none
    f32 spikes(i32 x, i32 y) const;
    Transform leafOf(i32 x, i32 y, u32 side) const; // where a leaf of the door there hangs: from its hinges along its own x. Nowhere: no door
    // How the web hangs that is on that cell: from wall to wall of a passage, in a corner, flat on a wall, or on the ground where there
    // is nothing to hang from. version: which of the webs, as the model has it
    struct Web {
        Transform at;
        u32 version = 1;
        enum class On : u8 { Walls, Corner, Wall, Ground } on = On::Ground;
    };
    Web webOn(i32 x, i32 y) const;
    // Which way people go through an arch, a gate of the place without leaves: along x, or along y. It stands across that way,
    // also in a corner of the plan and where a wall ends beside it
    bool wayAlongX(i32 x, i32 y) const;
    // Two walls of houses or of a town that meet only at a corner, as where a round wall goes on slantwise: they are joined there
    bool joinsAtCorner(i32 x, i32 y, i32 dx, i32 dy) const;
    // How far it is to the next cell with a floor that somebody laid, planks as well as paving, m; 0: on it. Only near ones count,
    // farther off than a cell it is 99. For Site::floor: plants keep off it
    f32 toFloor(f32 x, f32 z) const;
    f32 toPath(f32 x, f32 z) const; // the same, only to paths and squares under the sky, whose edges may be overgrown. For Site::verge
    // What the ground of a cell looks like. Under the sky the land around goes on where the plan has nothing, and beyond it
    Ground groundUnder(i32 x, i32 y, u32 corner) const; // the quarter of a thin wall's cell in that corner. Bit 0: to the east, bit 1: to the south
    Ground groundOn(i32 x, i32 y) const;
    // Where to go first on the way there, around all walls. The same place, if there is no way. asNear: then the way leads as
    // near to it as one can get, to the wall that is closed, and there it is the same place
    Vec3 way(u32 who, Vec3 from, Vec3 to, f32 radius = 0.3f, bool asNear = false);
    // The whole of it, from turn to turn, with both ends, on the ground. False: there is no way, and it has nothing but its ends
    bool course(Vec3 from, Vec3 to, Array<Vec3>& points, f32 radius = 0.4f);
    // Where somebody stands who has to do with a cell: in its middle, or on the free one beside it that is nearest to them,
    // close to it. False: nobody gets to it
    bool beside(i32 x, i32 y, Vec3 from, Vec3& stands) const;
    // What an eye looks at that looks along `along`: the cell where its look meets the ground, or what stands there: a wall, a
    // shut door, a tree, a table. Only what is not nearer to the eye than somebody at `around` counts, and nothing farther than
    // `reach` from them: who looks beyond gets the farthest cell that way. x is -1 for a look into the sky or out of the plan
    struct Sight {
        i32 x = -1, y = -1;
        Vec3 at{};           // where the look ends
        bool thing = false;  // on something that stands there, and not on the ground
        bool operator==(const Sight& o) const { return x == o.x && y == o.y; }
    };
    Sight lookedAt(Vec3 eye, Vec3 along, Vec3 around, f32 reach) const;
    bool sees(Vec3 from, Vec3 to) const; // over furniture, but not through walls and shut doors
    f32 tall() const { return m_plan.inside ? 4.0f : 3.2f; }
    // Under the earth: how high the ceiling over a cell is, m. A room has one, over its dais as over its sunken middle. Along a passage
    // that climbs it goes up with the floor, in steps
    f32 ceiling(i32 x, i32 y) const { return m_ceiling.empty() || !m_plan.has(x, y) ? tall() : m_ceiling[static_cast<u32>(y) * m_plan.width + static_cast<u32>(x)]; }
    u32 torches() const { return m_torches; }

private:
    struct Section {
        Array<runtime::Entity> entities;
        UniquePtr<physics::TriangleMeshData> ground; // what bodies stand on, where the place has heights
        bool stale = true;
    };
    struct Retired { // a body may touch it until the engine has taken that away
        UniquePtr<physics::TriangleMeshData> ground;
        u32 frames;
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
        Array<runtime::Entity> others; // its chimneys, and the bodies of the ceiling
        Array<u32> cells;
        u32 made = 0; // what it was made for: the house's cells, its walls and its hearths. While that is the same, it stays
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
    struct Spikes {
        i32 x, y;
        runtime::Entity entity;
        f32 floor, age; // seconds since they came out
    };
    struct Route {
        u32 who;
        i32 toX, toY, fromX, fromY;
        f32 age;
        Array<Vec3> points;
        bool ends = false; // before it is there: as near as one gets
    };
    struct Plan { // what a mark shows beside its frame
        Mark mark;
        Array<runtime::Entity> entities;
        Array<f32> heights; // where each of them stands: they hover over that
        runtime::Entity bar;
    };
    struct Stood { // what somebody can push and break: it stays as it stands, wherever that is by now, when the cells around it change
        i32 x, y;
        u32 cell;
        f32 floor; // how high its cell was, m
        Array<runtime::Entity> entities;
    };
    struct Chest { // one that can be opened
        i32 x, y;
        runtime::Entity entity;
    };
    struct Mist { // a hidden cell at the edge of what is open, with fog over it if whoever is seen is near
        i32 x, y;
        render::EffectId effect;
        bool on;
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
    bool openSea() const { return !m_plan.inside && m_plan.around == Ground::Water && !m_engine->headless(); } // it stands in the sea
    u32 luckOf(i32 x, i32 y, u32 more = 0) const; // the same for a cell each time
    u32 luckOf(u32 cell, u32 more) const;
    bool backed(i32 x, i32 y, f32& yaw) const; // by a wall: how a thing turns that stands with its back to it
    f32 faceOf(i32 x, i32 y, f32 yaw) const;   // how far from the middle of the cell the face of that wall is
    bool room(i32 x, i32 y, Array<u8>& seen, Array<u32>& cells) const; // the cells of a room that gets a roof
    u32 gapAt(i32 x, i32 y) const; // a gap in a wall: 1 in one along x, 2 in one along y. 0: there is none
    void findHouses();
    Look lookAt(i32 x, i32 y) const; // of the house beside a wall or a door; of the whole place under the earth
    bool isLocked(i32 x, i32 y) const;
    bool homeAt(i32 x, i32 y) const { return !m_taken.empty() && m_taken[static_cast<u32>(y) * m_plan.width + static_cast<u32>(x)] != 0; }
    void buildHomes();
    void bend();                          // the ground, to what stands on it now
    void vault();                         // the ceilings, over the ground
    void levelHomes();                    // the lots of whole houses
    void layBottom();                     // below all ground: nobody falls out of the world
    Vec3 wayByCells(u32 who, Vec3 from, Vec3 to, f32 radius, bool asNear);
    f32 standsHigh(i32 x, i32 y, Vec3 at) const; // of what is on a cell, where somebody looks at that point of it, m. 0: nothing
    bool clearLine(Vec3 from, Vec3 to, f32 radius) const;
    Door* doorAt(i32 x, i32 y);
    void buildSection(u32 sx, u32 sy);
    void buildRoofs(); // those that changed
    void dropRoof(Roof& roof);
    u32 mistAt(i32 x, i32 y) const; // how many cells deep in the mist: 1 beside what is open. 0: not in it, or far inside
    void updateMist(f32 dt, Vec3 seen);
    void findWood();
    void drop(runtime::Entity entity);
    void addDoor(Section& section, i32 x, i32 y);
    Transform hung(const Door& door, u32 side) const;
    void addThing(Section& section, i32 x, i32 y);
    void shutDoor(Section& section, i32 x, i32 y, Vec3 at, const Quat& turn);
    void find(Route& route, i32 fx, i32 fy, i32 tx, i32 ty, Vec3 to, bool asNear);

    static constexpr u32 kSection = 10; // cells
    runtime::Engine* m_engine = nullptr;
    PlaceKit* m_kit = nullptr;
    medieval::MedievalKit* m_things = nullptr;
    PlacePlan m_plan;
    Relief m_relief;
    Array<u8> m_lots; // with heights: for each cell, whether a whole house stands on it
    Array<u8> m_bent; // what the ground was made for: of each cell its Relief::Kind and its level
    Array<i8> m_leveled;
    Array<f32> m_ceiling; // of each cell under the earth, m. Empty: all as high as tall()
    Array<Retired> m_retired;
    runtime::Entity m_bottom;
    Array<Section> m_sections;
    u32 m_across = 0;
    Array<Door> m_doors;
    Array<Chest> m_chests;
    Array<Stood> m_stood;
    Array<Lever> m_levers;
    Array<Spikes> m_spikes;
    Array<u32> m_sprung; // cells that have just become a sprung trap: theirs are still to come out
    Array<u32> m_house; // for each cell: 1 + the number of the house whose room it is, or 0
    Array<Look> m_looks; // of the houses
    Array<u8> m_gaps; // for each cell: whether the outer wall of a house is open there, as gapAt() says it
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
    Array<Mist> m_mists;
    f32 m_mistDue = 0.0f; // s until it is looked at again, which cells have fog
    bool m_misty = false; // there are hidden cells
    u32 m_wood = 0;          // what stands in them
    bool m_woodSeen = false; // the plan has such trees: they stand close. Else they are few, and further in
    bool m_mistStale = true; // m_mists has to be listed again
    bool m_planning = false; // what is made now is only shown: it has no body and no light
    Array<render::MeshId> m_meshes; // made for this place
    f32 m_time = 0.0f;
    u32 m_torches = 0;
};

// What somebody looks at, without flicker: between two cells it stays with the one that it was, until the look is well
// within the other or has rested there for a moment. For building games, where a plan hovers over that cell.
class Gaze {
public:
    static constexpr f32 kOver = 0.3f;  // m beyond the border until it is the next cell
    static constexpr f32 kRests = 0.1f; // s
    bool update(const Place& place, Vec3 eye, Vec3 along, Vec3 around, f32 reach, f32 dt); // true: it is another cell now
    const Place::Sight& now() const { return m_now; }
    void clear() { m_now = m_next = {}, m_since = 0.0f, m_first = true; }

private:
    Place::Sight m_now, m_next;
    f32 m_since = 0.0f;
    bool m_first = true; // the first look counts at once
};

} // namespace nt::packs::places
