#pragma once

// Heightmap import and export.
//   Raw16: unsigned 16-bit little-endian samples, row-major, normalized over [minHeight, maxHeight].
//   Raw32: 32-bit floats in meters (lossless).
//   Pgm:   binary PGM (P5), 16-bit when the range needs it.
//   Png:   16-bit grayscale on export; import reads any PNG (the first channel).

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Terrain/Heightfield.h>

namespace nt::terrain {

enum class HeightmapFormat : u8 { Raw16, Raw32, Pgm, Png };

struct HeightmapRange {
    f32 minHeight = 0.0f; // the height of value 0
    f32 maxHeight = 0.0f; // the height of the largest value (equal to min: the field's own range on export)
};

bool exportHeightmap(const Heightfield& field, HeightmapFormat format, HeightmapRange range, Array<u8>& out);
// Raw formats need the size: columns * rows samples (0: square, from the data length).
bool importHeightmap(Span<const u8> data, HeightmapFormat format, HeightmapRange range, f32 spacing, Heightfield& out, String* error = nullptr,
                     u32 columns = 0, u32 rows = 0);

} // namespace nt::terrain
