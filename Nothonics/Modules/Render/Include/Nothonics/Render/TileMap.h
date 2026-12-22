#pragma once

// Maps of square pictures: levels of 2D games. A layer of any size is drawn as one rectangle whose shader looks up the
// tiles, so large maps cost no more than small ones, and tiles can change at any time.
//
//   TileSet set{.texture = sprites.addTexture(image, true), .tileWidth = 16, .tileHeight = 16};
//   TileMap ground(200, 50);
//   ground.set(3, 49, tile(12));
//   sprites.drawTiles(ground, set, {.origin = {-100, 25}, .layer = -1.0f}); // among the sprites, by layer

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Vector.h>

namespace nt::render {

using SpriteTexture = u32;

// 0: nothing. Otherwise the number of a picture in the set plus 1, with flips in the upper bits, as the Tiled editor
// writes them.
using Tile = u32;
inline constexpr Tile kNoTile = 0;
inline constexpr Tile kTileFlipX = 0x80000000u;
inline constexpr Tile kTileFlipY = 0x40000000u;
inline constexpr Tile kTileFlipDiagonal = 0x20000000u; // x and y swapped, before the others. With flip X: a quarter turn.
constexpr Tile tile(u32 picture, u32 flips = 0) { return (picture + 1) | flips; }
constexpr u32 tilePicture(Tile t) { return (t & 0x1FFFFFFFu) - 1; }

// Tiles with the picture `first` show it and the ones after it in turn.
struct TileAnimation {
    u32 first = 0;
    u32 count = 2;
    f32 picturesPerSecond = 4.0f;
};

// The pictures: a grid in one texture, counted along the rows from the top left.
struct TileSet {
    SpriteTexture texture = 0xFFFFFFFFu;
    u32 tileWidth = 16, tileHeight = 16; // pixels
    u32 margin = 0;                      // around all
    u32 spacing = 0;                     // between two
    Array<TileAnimation> animations;     // up to 16
};

struct TileRectangle {
    u32 x = 0, y = 0, width = 1, height = 1; // tiles
};

class TileMap {
public:
    TileMap() : TileMap(1, 1) {}
    TileMap(u32 width, u32 height) { resize(width, height); }
    void resize(u32 width, u32 height); // clears it
    u32 width() const { return m_width; }
    u32 height() const { return m_height; }

    // Column and row; row 0 is at the top.
    Tile at(u32 x, u32 y) const { return x < m_width && y < m_height ? m_tiles[y * m_width + x] : kNoTile; }
    void set(u32 x, u32 y, Tile t);
    void fill(const TileRectangle& area, Tile t);
    Span<const Tile> tiles() const { return m_tiles.span(); }
    void assign(Span<const Tile> tiles); // all of them, row by row

    // As few rectangles as it finds that cover the tiles `solid` says yes to: for colliders and ShadowCasters.
    void solidAreas(FunctionRef<bool(Tile)> solid, Array<TileRectangle>& out) const;

    // --- The renderer's side ---------------------------------------------------------------------
    u64 id() const { return m_id; }
    // Rows that changed after `version`, which then is the present one. Start with 0.
    bool changes(u32& version, u32& firstRow, u32& endRow) const;

private:
    u32 m_width = 0, m_height = 0;
    Array<Tile> m_tiles;
    u64 m_id = 0;
    u32 m_version = 0;
    Array<u32> m_rowVersions; // of the last change
};

struct TileMapPlace {
    Vec2 origin{};         // the top left corner
    Vec2 tileSize{1, 1};   // world units, or pixels in a screen batch
    LinearColor color{1, 1, 1, 1};
    f32 layer = 0.0f;      // among the sprites; those in the same layer are in front
    f64 time = 0.0;        // seconds, for animations
};

} // namespace nt::render
