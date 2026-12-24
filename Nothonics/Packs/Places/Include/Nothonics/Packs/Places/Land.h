#pragma once

#include <Nothonics/Packs/Places/Place.h>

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
    void update(Vec3 seen, f32 dt);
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
    // How much snow lies, from 0 to 1. The country turns white or green chunk by chunk, but for deserts. PlaceKit::frost has the trees.
    void snow(f32 much) { m_snow = much; }
    i32 reach = 1; // chunks in each direction

private:
    struct Chunk {
        i32 x, y;
        LandTile tiles[kLandChunk * kLandChunk];
        mutable f32 levels[kLandChunk * kLandChunk]; // how high they lie, once that is known: kUnknown before
        bool shown = false;
        f32 snow = 0.0f;                          // that its picture shows
        Array<f32> steep;                         // 1 - the normal's y, where the heights are
        runtime::Entity ground, water;
        render::MaterialId material{};
        render::TextureId texture{};
        render::MeshId mesh{}, waterMesh{};
        Array<f32> heights;
        Array<runtime::Entity> stays, rims; // bridges and landmarks; shores
    };
    struct Block { // of 4 x 4 tiles: its trees and stones
        i32 x, y;
        Array<runtime::Entity> entities;
    };
    Chunk* chunk(i32 x, i32 y) const;
    void show(Chunk& chunk);
    void hide(Chunk& chunk);
    render::TextureId picture(Chunk& chunk) const;
    void rim(Chunk& chunk);
    void plant(Block& block);
    f32 level(i32 x, i32 y) const;            // of a tile: as its height has it, but never too steep to walk up
    f32 plain(f32 x, f32 z) const;             // without bumps: rivers and roads follow it
    f32 rough(f32 x, f32 z) const;
    f32 line(f32 x, f32 z, bool river) const;  // how far away the next river or road is, m; 99: none
    Vec3 color(f32 x, f32 z, f32 steep) const; // linear

    runtime::Engine* m_engine = nullptr;
    PlaceKit* m_kit = nullptr;
    Array<UniquePtr<Chunk>> m_chunks;
    Array<UniquePtr<Block>> m_blocks;
    struct Spot {
        i32 x, y;
    };
    Array<Spot> m_asked, m_open;
    runtime::Entity m_sea;
    render::MaterialId m_river{}, m_boards{};
    render::MeshId m_boulder = render::kInvalidMesh, m_cactus = render::kInvalidMesh, m_reeds = render::kInvalidMesh, m_bush = render::kInvalidMesh;
    render::MaterialId m_stone{}, m_dry{}, m_white{};
    bool m_closed = true;
    f32 m_snow = 0.0f;
};

} // namespace nt::packs::places
