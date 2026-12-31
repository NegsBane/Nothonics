#pragma once

// Water surfaces: a grid displaced by Gerstner waves, finer near the camera, drawn in the transparent pass. The surface
// composites the opaque scene behind it (refraction offset by the waves, absorbed with depth), and
// adds Fresnel reflection of the environment, the sun's highlight with shadows, and crest foam. Below it, everything takes
// the color of the water with the distance, and the surface shows the sky only from steep below.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/DrySpace.h>
#include <Nothonics/Math/Waves.h>
#include <Nothonics/Render/RenderFeature.h>
#include <Nothonics/Render/Scene.h>

namespace nt::render {

class Renderer;

struct WaterDesc {
    Vec3 center{};          // the surface's center at rest (y is the water level)
    f32 size = 200.0f;      // square extent (m)
    u32 resolution = 256;   // grid quads per side
    WaterWave waves[kMaxWaves]; // at first a breeze: makeSea(waves, SeaState{})
    LinearColor scattering{0.015f, 0.075f, 0.11f, 1}; // the water's color in deep water
    Vec3 absorption{0.45f, 0.10f, 0.06f};          // per meter (red goes first)
    f32 roughness = 0.04f;
    f32 refraction = 0.03f; // screen-space offset of what is seen through the surface
    f32 foam = 0.6f;
    f32 ripples = 1.0f;     // small ones between the waves, in gusts
    f32 underwater = 0.4f;  // how dense the water looks from inside, as a part of the absorption; 0: like air
    bool enabled = true;

    WaterDesc() { makeSea(waves, SeaState{}); }
};

// Foam that lies on all water: a line with round ends, as wide and as strong as said at each of them.
inline constexpr u32 kMaxFoam = 112;
struct WaterFoam {
    Vec2 a, b;
    f32 widthA = 1.0f, widthB = 1.0f;       // half of it, m; below 0: only its edges
    f32 strengthA = 1.0f, strengthB = 1.0f; // 0 to 1
};

// Water in the country and in buildings: rivers, ponds, canals, pools, what stands in a basin. Not a grid of its own but any
// mesh of the scene with this material, drawn like the sea without its waves: the bed shows through it, darker with the depth,
// and it mirrors what is in the picture. If `told`, the vertices say more: uvs is the current (x and z, m/s), uvs2 how far the
// shore is (m, below 0 beyond it) and how much of the ice gets there (0 to 1). Where a sea is higher, the sheet is gone.
struct WaterSheetLook {
    LinearColor scattering{0.012f, 0.070f, 0.075f, 1}; // its color where it is deep
    Vec3 absorption{1.1f, 0.55f, 0.50f};               // per meter
    f32 sky = 1.0f;     // how much of the sky it sees: little in a cave
    f32 ripples = 1.0f;
    f32 foam = 1.0f;    // along the shore, and where it falls
    f32 ice = 0.0f;     // along the shore, 0 to 1
    bool told = false;
    bool walled = false; // told, and its shore is walls too, at which it is deep
};
MaterialDesc waterSheet(const WaterSheetLook& look);

// A ring on such water, around who wades or what fell in: how wide it is now, and how strong (0 to 1).
inline constexpr u32 kMaxRings = 24;
struct WaterRing {
    Vec2 at;
    f32 radius = 0.5f, strength = 1.0f;
};

inline constexpr u32 kMaxDry = 4; // insides of hulls in one picture: those nearest to the camera

class WaterRenderer : public RenderFeature {
public:
    bool initialize(Renderer& renderer);
    void shutdown();

    // Water bodies (each a grid); returns its index.
    u32 add(const WaterDesc& desc);
    void remove(u32 index); // other indices stay as they are
    WaterDesc& water(u32 index) { return m_bodies[index]; }
    u32 count() const { return m_bodies.size() - m_free.size(); }
    // The surface height at a point of body `index` (waves included), for buoyancy and gameplay.
    f32 heightAt(u32 index, f32 x, f32 z) const;
    // Wakes and splashes, from now on; no more than kMaxFoam.
    void setFoam(Span<const WaterFoam> foam);
    // Rings on the sheets, from now on; no more than kMaxRings.
    void setRings(Span<const WaterRing> rings);
    // Where no water is seen: the insides of hulls, from now on.
    void setDry(Span<const DryPlace> places);
    f64 time() const { return m_time; }
    // The time of the waves is the caller's from now on, for example that of physics::ForceFields.
    void setTime(f64 seconds) { m_time = seconds, m_ownTime = false; }

    void shiftOrigin(Vec3 offset) override;
    void prepare(FeatureContext& context) override;
    void transparent(FeatureContext& context) override;
    i32 order() const override { return -1; }
    bool drawsWater() const override { return m_sheets != nullptr; }

private:
    rhi::Device* m_device = nullptr;
    rhi::BindGroupLayout* m_layout = nullptr;
    rhi::PipelineLayout* m_pipelineLayout = nullptr;
    rhi::ShaderModule* m_vertex = nullptr;
    void draw(FeatureContext& context, rhi::Pipeline* pipeline, u32 index, u32 vertices);
    void drawSheets(FeatureContext& context);

    rhi::ShaderModule* m_fragment = nullptr;
    rhi::ShaderModule* m_veilVertex = nullptr;
    rhi::ShaderModule* m_veilFragment = nullptr;
    rhi::Pipeline* m_pipeline = nullptr;
    rhi::Pipeline* m_veil = nullptr; // what is seen from inside
    rhi::ShaderModule* m_sheetVertex = nullptr;
    rhi::ShaderModule* m_sheetFragment = nullptr;
    rhi::Pipeline* m_sheets = nullptr;
    Array<WaterDesc> m_bodies;
    Array<u32> m_free;
    Array<WaterFoam> m_foam;
    Array<DryPlace> m_dry;
    Array<WaterRing> m_rings;
    Vec4 m_foamBox{1, 1, -1, -1}; // around all of it: low and high x, z
    f64 m_time = 0.0;
    bool m_ownTime = true;
    f64 m_origin[2] = {}; // x, z: shifted so far; waves run on across it
    u64 m_frame = ~0ull;
};

} // namespace nt::render
