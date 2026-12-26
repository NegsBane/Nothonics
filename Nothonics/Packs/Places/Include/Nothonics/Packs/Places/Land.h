#pragma once

#include <Nothonics/Packs/Places/Cover.h>
#include <Nothonics/Packs/Places/Place.h>
#include <Nothonics/Terrain/Heightfield.h>
#include <Nothonics/Terrain/Materials.h>

// Open country from a map of tiles, without an end: chunks of land are made around whoever travels, and go again behind them.
//
//   Land land;  land.create(engine, kit);
//   each frame: land.update(feet, dt);
//               for (i32 x, y; land.asks(x, y);) land.give(x, y, tilesOf(x, y)); // now or whenever they are known
namespace nt::packs::places {

inline constexpr f32 kTile = 16.0f;       // meters
inline constexpr i32 kLandChunk = 16;     // tiles
inline constexpr f32 kChunkSize = kTile * static_cast<f32>(kLandChunk);

enum class Biome : u8 { Ocean, Coast, Grass, Forest, Hills, Mountains, Desert, Swamp, Tundra, Count };
Biome biomeNamed(StringView name);

struct LandTile {
    Biome biome = Biome::Grass;
    u8 height = 128;            // 128: at the sea
    u8 river = 0, road = 0;     // to which neighbors: bits from north on, clockwise
    u8 cell = 0;                // what stands here, from placeCell: a town, a cave, a waystone
};

class Land {
public:
    void create(runtime::Engine& engine, PlaceKit& kit);
    void clear();
    void update(Vec3 seen, f32 dt, Span<const Vec3> walkers = {}); // walkers: the feet of all for whom doors open
    bool asks(i32& x, i32& y);  // the next chunk that is needed; each is asked for once
    void give(i32 x, i32 y, Span<const LandTile> tiles); // kLandChunk^2, row after row from the north
    void put(i32 tileX, i32 tileY, u32 cell); // something new stands there, or nothing (0)

    f32 height(f32 x, f32 z) const;
    Vec3 on(f32 x, f32 z) const { return {x, height(x, z), z}; }
    Vec3 middle(i32 tileX, i32 tileY) const { return on((static_cast<f32>(tileX) + 0.5f) * kTile, (static_cast<f32>(tileY) + 0.5f) * kTile); }
    static void tileAt(Vec3 place, i32& x, i32& y);
    const LandTile* tile(i32 x, i32 y) const; // null: not known
    bool ready(Vec3 place) const;             // there is ground to stand on
    bool deep(Vec3 place) const;              // nobody walks there
    void shores(bool closed);                 // those who walk stay out of the sea; ships need them open
    // Water near this place where a ship can lie, and land near a ship to go ashore. False: none within so many tiles
    bool harbor(Vec3 near, Vec3& at, f32& yaw, i32 far = 6) const;
    bool landing(Vec3 near, Vec3& at, i32 far = 3) const;
    // Where somebody stands who comes out of what is on the tile there: before its front, looking away from it. False: nothing is there
    bool before(Vec3 place, Vec3& at, f32& yaw) const;
    // Towers, mills and lighthouses, which can be entered. The way through their rooms, or straight ahead
    const models::Houses& homes() const { return m_homes; }
    Vec3 way(Vec3 from, Vec3 to);
    // How much snow lies, from 0 to 1. The country turns white or green chunk by chunk, but for deserts. PlaceKit::frost has the trees.
    void snow(f32 much) { m_snow = much; }
    // What the ground is like at a point, for plants and animals. False: there is no ground there yet
    bool site(f32 x, f32 z, Site& site) const;
    Cover& cover() { return m_cover; } // what grows between the trees: it comes and goes by itself
    i32 reach = 2; // chunks in each direction
    // Towns by the sea have a pier, with boats at it: where one steps onto it, and its end
    struct Pier {
        Vec3 foot{}, end{};
        i32 x = 0, y = 0;     // the tile of the shore
        u32 way = 0;          // from there out to sea: bits as in LandTile::road
        i32 owner[2]{};       // chunk
    };
    Span<const Pier> piers() const { return m_piers.span(); }

private:
    struct Chunk {
        i32 x, y;
        LandTile tiles[kLandChunk * kLandChunk];
        mutable f32 levels[kLandChunk * kLandChunk]; // how high they lie, once that is known: kUnknown before
        bool shown = false;
        f32 snow = 0.0f;                          // that its ground shows
        runtime::Entity ground, water;
        render::MeshId waterMesh{};
        Array<f32> heights;
        Array<u8> layers;                         // what the ground is of: kLayers weights for each height
        Array<runtime::Entity> stays, rims; // bridges and landmarks; shores
        Array<u32> homes;                         // of m_homes
    };
    struct Block { // of 4 x 4 tiles: its trees and stones
        i32 x, y;
        bool near = false; // with bushes and stones, and trees that stop people. In the distance: some of the trees
        Array<runtime::Entity> entities;
    };
    Chunk* chunk(i32 x, i32 y) const;
    void show(Chunk& chunk);
    void hide(Chunk& chunk);
    void paint(Chunk& chunk) const;
    void lay(Vec3 seen);                       // the ground that is drawn: one piece, which goes along
    void rim(Chunk& chunk);
    void rims(i32 chunkX, i32 chunkY); // again
    void buildPier(Chunk& chunk, i32 townX, i32 townY);
    void strand(Block& block, i32 x, i32 y, u32 luck); // what the sea has left, and those who live from it
    void plant(Block& block);
    f32 level(i32 x, i32 y) const;            // of a tile: as its height has it, but never too steep to walk up
    f32 plain(f32 x, f32 z) const;             // without bumps: rivers and roads follow it
    f32 rough(f32 x, f32 z) const;
    f32 line(f32 x, f32 z, bool river) const;  // how far away the next river or road is, m; 99: none

    runtime::Engine* m_engine = nullptr;
    PlaceKit* m_kit = nullptr;
    Array<UniquePtr<Chunk>> m_chunks;
    Array<UniquePtr<Block>> m_blocks;
    struct Spot {
        i32 x, y;
    };
    Array<Spot> m_asked, m_open;
    models::Houses m_homes;
    Array<Pier> m_piers;
    struct Afloat {
        runtime::Entity entity;
        Transform rest;
        f32 phase = 0.0f;
    };
    Array<Afloat> m_afloat;
    f32 m_time = 0.0f;
    runtime::Entity m_sea;
    render::MaterialId m_river{};
    runtime::Entity m_ground;
    terrain::Heightfield m_field;
    terrain::SplatMap m_layers;
    i32 m_atX = 0, m_atZ = 0;                  // its corner, in steps of kGoes
    bool m_stale = true;                       // chunks have come or changed since it was laid
    u32 m_painted = 0;                         // bits of the layers whose pictures have arrived
    bool m_closed = true;
    f32 m_snow = 0.0f;
    Cover m_cover;
    f32 m_coverSnow = 0.0f; // that its plants were grown for
};

} // namespace nt::packs::places
