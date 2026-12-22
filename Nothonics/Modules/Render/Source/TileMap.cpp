#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/TileMap.h>

namespace nt::render {

void TileMap::resize(u32 width, u32 height) {
    static Atomic<u64> ids{0};
    m_id = ids.fetchAdd(1) + 1;
    m_width = max(width, 1u);
    m_height = max(height, 1u);
    m_tiles.clear();
    m_tiles.resize(m_width * m_height);
    for (Tile& t : m_tiles) t = kNoTile;
    ++m_version;
    m_rowVersions.resize(m_height);
    for (u32& v : m_rowVersions) v = m_version;
}

void TileMap::set(u32 x, u32 y, Tile t) {
    if (x >= m_width || y >= m_height || m_tiles[y * m_width + x] == t) return;
    m_tiles[y * m_width + x] = t;
    m_rowVersions[y] = ++m_version;
}

void TileMap::fill(const TileRectangle& area, Tile t) {
    for (u32 y = area.y; y < min(area.y + area.height, m_height); ++y) {
        for (u32 x = area.x; x < min(area.x + area.width, m_width); ++x) set(x, y, t);
    }
}

void TileMap::assign(Span<const Tile> tiles) {
    NT_ASSERT(tiles.size() == m_tiles.size(), "The map has another size");
    for (u32 i = 0; i < m_tiles.size(); ++i) m_tiles[i] = tiles[i];
    ++m_version;
    for (u32& v : m_rowVersions) v = m_version;
}

void TileMap::solidAreas(FunctionRef<bool(Tile)> solid, Array<TileRectangle>& out) const {
    out.clear();
    Array<u8> open; // solid, and not covered yet
    open.resize(m_tiles.size());
    for (u32 i = 0; i < m_tiles.size(); ++i) open[i] = m_tiles[i] != kNoTile && solid(m_tiles[i]) ? 1 : 0;
    for (u32 y = 0; y < m_height; ++y) {
        for (u32 x = 0; x < m_width; ++x) {
            if (!open[y * m_width + x]) continue;
            // As wide as it goes, then as far down as the whole width does.
            TileRectangle r{x, y, 1, 1};
            while (x + r.width < m_width && open[y * m_width + x + r.width]) ++r.width;
            for (bool full = true; full && y + r.height < m_height;) {
                for (u32 i = 0; i < r.width; ++i) full = full && open[(y + r.height) * m_width + x + i];
                if (full) ++r.height;
            }
            for (u32 v = 0; v < r.height; ++v) {
                for (u32 u = 0; u < r.width; ++u) open[(y + v) * m_width + x + u] = 0;
            }
            out.push(r);
        }
    }
}

bool TileMap::changes(u32& version, u32& firstRow, u32& endRow) const {
    firstRow = m_height;
    endRow = 0;
    if (version == m_version) return false;
    for (u32 y = 0; y < m_height; ++y) {
        if (m_rowVersions[y] <= version) continue;
        firstRow = min(firstRow, y);
        endRow = y + 1;
    }
    version = m_version;
    return firstRow < endRow;
}

} // namespace nt::render
