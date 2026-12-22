#pragma once

// Terrain tile streaming: a large world split into square tiles stored as compact binary blobs
// (16-bit quantized heights plus holes). The streamer keeps the tiles within a radius of the viewer
// loaded, nearest first, a few per update (so a frame never stalls on many loads), and evicts the
// least recently needed beyond its budget. Where tiles come from is up to a TileSource.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Terrain/Heightfield.h>

namespace nt::terrain {

struct TileCoord {
    i32 x = 0, z = 0;
    bool operator==(const TileCoord&) const = default;
};

// Encodes a tile (heights quantized to 16 bits over the tile's range: about range / 65535 meters
// of precision). Decoding gives a heightfield at the origin; the streamer places it.
void encodeTile(const Heightfield& field, Array<u8>& out);
bool decodeTile(Span<const u8> data, Heightfield& out);

class TileSource {
public:
    virtual ~TileSource() = default;
    // The encoded tile, or false when there is none (the world has no tile there).
    virtual bool load(TileCoord coord, Array<u8>& data) = 0;
};

struct StreamingSettings {
    f32 tileSize = 256.0f;    // meters from a tile's first sample to its last
    f32 loadRadius = 600.0f;  // tiles closer than this (to their nearest point) are wanted
    f32 unloadRadius = 800.0f; // and kept until farther than this
    u32 maxTiles = 64;        // budget of loaded tiles
    u32 loadsPerUpdate = 2;
};

class TileStreamer {
public:
    TileStreamer(TileSource& source, const StreamingSettings& settings) : m_source(source), m_settings(settings) {}

    void update(Vec3 viewer);
    const Heightfield* tile(TileCoord coord) const;
    TileCoord tileAt(f32 worldX, f32 worldZ) const;
    // Terrain height at a world position, if its tile is loaded.
    bool height(f32 worldX, f32 worldZ, f32& out) const;
    u32 loadedCount() const { return m_tiles.size(); }
    u32 pendingCount() const { return m_pending; } // wanted but not loaded yet
    // Changes made by the last update.
    Span<const TileCoord> loaded() const { return m_loaded.span(); }
    Span<const TileCoord> unloaded() const { return m_unloaded.span(); }

private:
    struct Entry {
        TileCoord coord;
        Heightfield field;
        u64 lastWanted = 0;
    };
    f32 distanceTo(TileCoord coord, Vec3 viewer) const;
    i32 find(TileCoord coord) const;

    TileSource& m_source;
    StreamingSettings m_settings;
    Array<Entry> m_tiles;
    Array<TileCoord> m_missing; // the source has nothing there
    Array<TileCoord> m_loaded;
    Array<TileCoord> m_unloaded;
    u64 m_update = 0;
    u32 m_pending = 0;
};

} // namespace nt::terrain
