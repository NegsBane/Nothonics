#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Streaming.h>

namespace nt::terrain {

namespace {
constexpr u32 kTileMagic = 0x4C54544E; // "NTTL"
constexpr u32 kTileVersion = 1;

void putU32(Array<u8>& out, u32 v) {
    for (u32 i = 0; i < 4; ++i) out.push(static_cast<u8>(v >> (i * 8)));
}
void putF32(Array<u8>& out, f32 v) {
    u32 bits;
    __builtin_memcpy(&bits, &v, 4);
    putU32(out, bits);
}
u32 getU32(const u8* p) { return static_cast<u32>(p[0]) | (static_cast<u32>(p[1]) << 8) | (static_cast<u32>(p[2]) << 16) | (static_cast<u32>(p[3]) << 24); }
f32 getF32(const u8* p) {
    const u32 bits = getU32(p);
    f32 v;
    __builtin_memcpy(&v, &bits, 4);
    return v;
}
} // namespace

void encodeTile(const Heightfield& field, Array<u8>& out) {
    out.clear();
    const Vec2 range = field.range();
    putU32(out, kTileMagic);
    putU32(out, kTileVersion);
    putU32(out, field.columns());
    putU32(out, field.rows());
    putF32(out, field.spacing());
    putF32(out, range.x);
    putF32(out, range.y);
    const f32 span = range.y - range.x;
    for (f32 h : field.heights()) {
        const u16 q = span > 0.0f ? static_cast<u16>(clamp((h - range.x) / span, 0.0f, 1.0f) * 65535.0f + 0.5f) : 0;
        out.push(static_cast<u8>(q));
        out.push(static_cast<u8>(q >> 8));
    }
    // Holes as a bit per cell (absent when there are none).
    putU32(out, field.hasHoles() ? 1 : 0);
    if (field.hasHoles()) {
        const u32 cells = (field.columns() - 1) * (field.rows() - 1);
        for (u32 i = 0; i < cells; i += 8) {
            u8 bits = 0;
            for (u32 b = 0; b < 8 && i + b < cells; ++b) bits |= (field.holes()[i + b] ? 1 : 0) << b;
            out.push(bits);
        }
    }
}

bool decodeTile(Span<const u8> data, Heightfield& out) {
    if (data.size() < 28 || getU32(data.data()) != kTileMagic || getU32(data.data() + 4) != kTileVersion) return false;
    const u32 columns = getU32(data.data() + 8), rows = getU32(data.data() + 12);
    const f32 spacing = getF32(data.data() + 16), lo = getF32(data.data() + 20), hi = getF32(data.data() + 24);
    if (columns < 2 || rows < 2 || columns > 65536 || rows > 65536) return false;
    const u64 heightsEnd = 28 + static_cast<u64>(columns) * rows * 2;
    if (heightsEnd + 4 > data.size()) return false;
    out.resize(columns, rows, spacing);
    const u8* p = data.data() + 28;
    f32* h = out.data();
    for (u32 i = 0; i < columns * rows; ++i) h[i] = lo + (hi - lo) * static_cast<f32>(static_cast<u32>(p[i * 2]) | (static_cast<u32>(p[i * 2 + 1]) << 8)) / 65535.0f;
    if (getU32(data.data() + heightsEnd) != 0) {
        const u32 cells = (columns - 1) * (rows - 1);
        if (heightsEnd + 4 + (cells + 7) / 8 > data.size()) return false;
        const u8* bits = data.data() + heightsEnd + 4;
        for (u32 i = 0; i < cells; ++i) {
            if (bits[i / 8] & (1u << (i % 8))) out.setHole(i % (columns - 1), i / (columns - 1), true);
        }
    }
    out.clearDirty();
    return true;
}

f32 TileStreamer::distanceTo(TileCoord c, Vec3 viewer) const {
    const f32 s = m_settings.tileSize;
    const f32 x0 = static_cast<f32>(c.x) * s, z0 = static_cast<f32>(c.z) * s;
    const f32 dx = max(max(x0 - viewer.x, viewer.x - (x0 + s)), 0.0f);
    const f32 dz = max(max(z0 - viewer.z, viewer.z - (z0 + s)), 0.0f);
    return sqrt(dx * dx + dz * dz);
}

i32 TileStreamer::find(TileCoord coord) const {
    for (u32 i = 0; i < m_tiles.size(); ++i) {
        if (m_tiles[i].coord == coord) return static_cast<i32>(i);
    }
    return -1;
}

const Heightfield* TileStreamer::tile(TileCoord coord) const {
    const i32 i = find(coord);
    return i >= 0 ? &m_tiles[static_cast<u32>(i)].field : nullptr;
}

TileCoord TileStreamer::tileAt(f32 worldX, f32 worldZ) const {
    return TileCoord{static_cast<i32>(floor(worldX / m_settings.tileSize)), static_cast<i32>(floor(worldZ / m_settings.tileSize))};
}

bool TileStreamer::height(f32 worldX, f32 worldZ, f32& out) const {
    const Heightfield* field = tile(tileAt(worldX, worldZ));
    if (!field) return false;
    out = field->sample(worldX, worldZ);
    return true;
}

void TileStreamer::update(Vec3 viewer) {
    ++m_update;
    m_loaded.clear();
    m_unloaded.clear();
    // Wanted tiles, nearest first.
    const TileCoord center = tileAt(viewer.x, viewer.z);
    const i32 reach = static_cast<i32>(ceil(m_settings.loadRadius / m_settings.tileSize)) + 1;
    struct Want {
        TileCoord coord;
        f32 distance;
    };
    Array<Want> wanted;
    for (i32 dz = -reach; dz <= reach; ++dz) {
        for (i32 dx = -reach; dx <= reach; ++dx) {
            const TileCoord c{center.x + dx, center.z + dz};
            const f32 d = distanceTo(c, viewer);
            if (d <= m_settings.loadRadius) wanted.push(Want{c, d});
        }
    }
    sort(wanted.span(), [](const Want& a, const Want& b) { return a.distance < b.distance; });
    u32 loads = 0;
    m_pending = 0;
    for (const Want& w : wanted) {
        const i32 existing = find(w.coord);
        if (existing >= 0) {
            m_tiles[static_cast<u32>(existing)].lastWanted = m_update;
            continue;
        }
        bool missing = false;
        for (const TileCoord& m : m_missing) missing = missing || m == w.coord;
        if (missing) continue;
        if (loads >= m_settings.loadsPerUpdate || m_tiles.size() >= m_settings.maxTiles) {
            ++m_pending;
            continue;
        }
        Array<u8> data;
        Entry entry;
        if (!m_source.load(w.coord, data) || !decodeTile(data.span(), entry.field)) {
            m_missing.push(w.coord);
            continue;
        }
        entry.coord = w.coord;
        entry.field.setOrigin(Vec3{static_cast<f32>(w.coord.x) * m_settings.tileSize, 0.0f, static_cast<f32>(w.coord.z) * m_settings.tileSize});
        entry.lastWanted = m_update;
        m_tiles.push(static_cast<Entry&&>(entry));
        m_loaded.push(w.coord);
        ++loads;
    }
    // Unload far tiles, then the least recently wanted while over budget.
    for (u32 i = m_tiles.size(); i > 0; --i) {
        Entry& e = m_tiles[i - 1];
        if (distanceTo(e.coord, viewer) > m_settings.unloadRadius) {
            m_unloaded.push(e.coord);
            m_tiles.removeAtSwap(i - 1);
        }
    }
    while (m_tiles.size() > m_settings.maxTiles) {
        u32 oldest = 0;
        for (u32 i = 1; i < m_tiles.size(); ++i) {
            if (m_tiles[i].lastWanted < m_tiles[oldest].lastWanted) oldest = i;
        }
        m_unloaded.push(m_tiles[oldest].coord);
        m_tiles.removeAtSwap(oldest);
    }
}

} // namespace nt::terrain
