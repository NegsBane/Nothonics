#pragma once

// Terrain material layers and splat maps: up to 8 layers with a weight per sample (bytes that sum
// to 255), painted with brushes or computed from rules on height and slope (auto-material).
// packRgba() gives four layers as an RGBA8 image for the GPU (TerrainDesc::splat).

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Terrain/Brushes.h>

namespace nt::terrain {

struct MaterialLayer {
    String name;
    LinearColor color{0.5f, 0.5f, 0.5f, 1};
    f32 roughness = 0.8f;
    // Auto-material rules: the layer covers samples within these ranges, fading over the
    // transition widths (meters for height, radians for slope).
    f32 minHeight = -1e30f;
    f32 maxHeight = 1e30f;
    f32 heightTransition = 2.0f;
    f32 minSlope = 0.0f;
    f32 maxSlope = 1.5708f;
    f32 slopeTransition = 0.1f;
    f32 strength = 1.0f; // relative weight where rules overlap
    // Pictures that repeat every `tiling` meters: "@Textures/Grass.png". The color is multiplied with the first.
    String colorTexture;
    String normalTexture;
    f32 tiling = 4.0f;
};

class SplatMap {
public:
    static constexpr u32 kMaxLayers = 8;

    SplatMap() = default;
    SplatMap(u32 columns, u32 rows, u32 layers) { resize(columns, rows, layers); }
    // All weight on layer 0.
    void resize(u32 columns, u32 rows, u32 layers);

    u32 columns() const { return m_columns; }
    u32 rows() const { return m_rows; }
    u32 layers() const { return m_layers; }
    f32 weight(u32 x, u32 z, u32 layer) const { return static_cast<f32>(m_weights[(z * m_columns + x) * m_layers + layer]) / 255.0f; }
    u32 dominant(u32 x, u32 z) const;
    // Sets the weights of a sample (normalized to sum 1).
    void setWeights(u32 x, u32 z, Span<const f32> weights);
    // Weight of a layer at fractional sample coordinates (bilinear).
    f32 sample(Vec2 grid, u32 layer) const;
    // Four layers [firstLayer, firstLayer + 4) as RGBA8, row-major.
    void packRgba(Array<u8>& out, u32 firstLayer = 0) const;
    Span<const u8> data() const { return m_weights.span(); }
    Span<u8> bytes() { return m_weights.span(); } // the weights of a sample must sum to 255
    // For those that show it, such as TerrainSurface: count up after changes.
    u32 version() const { return m_version; }
    void changed() { ++m_version; }
    // Takes data() of another one, such as from a file. False if its size is wrong.
    bool restore(u32 columns, u32 rows, u32 layers, Array<u8>&& weights);

private:
    u32 m_columns = 0;
    u32 m_rows = 0;
    u32 m_layers = 0;
    u32 m_version = 0;
    Array<u8> m_weights; // per sample, per layer
};

// Weights from the layers' height and slope rules (samples where no rule applies get layer 0).
void computeAutoMaterial(const Heightfield& field, Span<const MaterialLayer> layers, SplatMap& splat, Rect region = {});
// Paints `layer` with the brush (strength: weight added per application); other layers shrink.
Rect paintLayer(SplatMap& splat, const Heightfield& field, const Brush& brush, u32 layer);

} // namespace nt::terrain
