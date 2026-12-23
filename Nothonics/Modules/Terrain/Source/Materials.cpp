#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Materials.h>

#include "Parallel.h"

namespace nt::terrain {

bool SplatMap::restore(u32 columns, u32 rows, u32 layers, Array<u8>&& weights) {
    if (layers == 0 || layers > kMaxLayers || static_cast<u64>(columns) * rows * layers != weights.size()) return false;
    m_columns = columns;
    m_rows = rows;
    m_layers = layers;
    m_weights = move(weights);
    return true;
}

void SplatMap::resize(u32 columns, u32 rows, u32 layers) {
    m_columns = columns;
    m_rows = rows;
    m_layers = clamp(layers, 1u, kMaxLayers);
    m_weights.resize(columns * rows * m_layers);
    for (u32 i = 0; i < columns * rows; ++i) {
        for (u32 l = 0; l < m_layers; ++l) m_weights[i * m_layers + l] = l == 0 ? 255 : 0;
    }
}

u32 SplatMap::dominant(u32 x, u32 z) const {
    const u8* w = m_weights.data() + (z * m_columns + x) * m_layers;
    u32 best = 0;
    for (u32 l = 1; l < m_layers; ++l) {
        if (w[l] > w[best]) best = l;
    }
    return best;
}

void SplatMap::setWeights(u32 x, u32 z, Span<const f32> weights) {
    f32 total = 0.0f;
    for (u32 l = 0; l < m_layers; ++l) total += l < weights.size() ? max(weights[l], 0.0f) : 0.0f;
    u8* w = m_weights.data() + (z * m_columns + x) * m_layers;
    if (total <= 0.0f) {
        for (u32 l = 0; l < m_layers; ++l) w[l] = l == 0 ? 255 : 0;
        return;
    }
    // Round, then give the rounding remainder to the largest layer so the bytes sum to 255.
    u32 sum = 0, largest = 0;
    for (u32 l = 0; l < m_layers; ++l) {
        const f32 v = l < weights.size() ? max(weights[l], 0.0f) / total : 0.0f;
        w[l] = static_cast<u8>(v * 255.0f + 0.5f);
        sum += w[l];
        if (w[l] > w[largest]) largest = l;
    }
    w[largest] = static_cast<u8>(static_cast<i32>(w[largest]) + 255 - static_cast<i32>(sum));
}

f32 SplatMap::sample(Vec2 grid, u32 layer) const {
    const f32 gx = clamp(grid.x, 0.0f, static_cast<f32>(m_columns - 1)), gz = clamp(grid.y, 0.0f, static_cast<f32>(m_rows - 1));
    const u32 x = min(static_cast<u32>(gx), m_columns - 2), z = min(static_cast<u32>(gz), m_rows - 2);
    const f32 fx = gx - static_cast<f32>(x), fz = gz - static_cast<f32>(z);
    return lerp(lerp(weight(x, z, layer), weight(x + 1, z, layer), fx), lerp(weight(x, z + 1, layer), weight(x + 1, z + 1, layer), fx), fz);
}

void SplatMap::packRgba(Array<u8>& out, u32 firstLayer) const {
    out.resize(m_columns * m_rows * 4);
    for (u32 i = 0; i < m_columns * m_rows; ++i) {
        for (u32 c = 0; c < 4; ++c) {
            const u32 l = firstLayer + c;
            out[i * 4 + c] = l < m_layers ? m_weights[i * m_layers + l] : 0;
        }
    }
}

void computeAutoMaterial(const Heightfield& field, Span<const MaterialLayer> layers, SplatMap& splat, Rect region) {
    if (splat.columns() != field.columns() || splat.rows() != field.rows() || splat.layers() < layers.size()) {
        splat.resize(field.columns(), field.rows(), max(static_cast<u32>(layers.size()), 1u));
    }
    if (region.empty()) region = Rect{0, 0, field.columns(), field.rows()};
    auto ramp = [](f32 v, f32 lo, f32 hi, f32 width) {
        const f32 w = max(width, 1e-6f);
        return clamp((v - lo) / w + 0.5f, 0.0f, 1.0f) * clamp((hi - v) / w + 0.5f, 0.0f, 1.0f);
    };
    forRows(region.depth(), [&](u32 begin, u32 end) {
        f32 weights[SplatMap::kMaxLayers];
        for (u32 z = region.z0 + begin; z < region.z0 + end; ++z) {
            for (u32 x = region.x0; x < region.x1; ++x) {
                const Vec3 p = field.samplePosition(x, z);
                const f32 slope = field.slope(p.x, p.z);
                for (f32& w : weights) w = 0.0f;
                // Later layers take precedence: each covers what remains of the earlier ones.
                f32 remaining = 1.0f;
                for (u32 l = static_cast<u32>(layers.size()); l > 0; --l) {
                    const MaterialLayer& m = layers[l - 1];
                    const f32 w = ramp(p.y, m.minHeight, m.maxHeight, m.heightTransition) *
                                  ramp(slope, m.minSlope > 0.0f ? m.minSlope : -1e30f, m.maxSlope < 1.57f ? m.maxSlope : 1e30f, m.slopeTransition) * clamp(m.strength, 0.0f, 1.0f);
                    weights[l - 1] = w * remaining;
                    remaining *= 1.0f - w;
                }
                weights[0] += remaining; // the base layer fills the rest
                splat.setWeights(x, z, Span<const f32>(weights, splat.layers()));
            }
        }
    });
}

Rect paintLayer(SplatMap& splat, const Heightfield& field, const Brush& brush, u32 layer) {
    if (layer >= splat.layers()) return {};
    const Rect r = field.rectAround(brush.center, brush.radius);
    Rect touched{};
    f32 weights[SplatMap::kMaxLayers];
    for (u32 z = r.z0; z < r.z1 && z < splat.rows(); ++z) {
        for (u32 x = r.x0; x < r.x1 && x < splat.columns(); ++x) {
            const Vec3 p = field.samplePosition(x, z);
            const f32 w = brushWeight(brush, Vec2{p.x, p.z}) * clamp(brush.strength, 0.0f, 1.0f);
            if (w <= 0.0f) continue;
            for (u32 l = 0; l < splat.layers(); ++l) weights[l] = splat.weight(x, z, l) * (1.0f - w);
            weights[layer] += w;
            splat.setWeights(x, z, Span<const f32>(weights, splat.layers()));
            touched.merge(Rect{x, z, x + 1, z + 1});
        }
    }
    return touched;
}

} // namespace nt::terrain
