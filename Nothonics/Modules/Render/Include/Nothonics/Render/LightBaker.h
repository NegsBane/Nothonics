#pragma once

// Light that is computed before the game runs, for things that do not move: a path tracer on the CPU follows the light of
// sun, sky, lamps and glowing surfaces over several bounces. It ends in lightmaps, textures over the surfaces of the
// scene, and in light probes, points in space from which everything that moves is lit. Drawing then costs next to nothing,
// on any device. The sun's own light, and that of lamps without LightDesc::baked, stay with the renderer.
//
//   geometry::generateLightmapUvs(mesh);               // once per mesh, before Scene::addMesh
//   BakeInstance house{&mesh, transform, materials};
//   BakedLight light;
//   bakeLight({.instances = {&house, 1}, .sun = scene.sun, .lamps = lamps, .sky = sky.function()}, {}, light);
//   scene.setBakedLight(light, {&houseInstance, 1});
//   saveBakedLight(light, bytes);                      // to load it in the game: loadBakedLight

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Render/Image.h>
#include <Nothonics/Render/Scene.h>

namespace nt::render {

// Light from all directions at points in a grid, as spherical harmonics of the first order. Three vectors each, for red,
// green and blue: times (normal, 1) it is the light that arrives at a surface, over pi.
struct LightProbes {
    Vec3 origin{}; // the first point
    Vec3 spacing{1, 1, 1};
    u32 counts[3] = {}; // along x, y, z; x runs fastest
    Array<Vec4> values;

    bool empty() const { return values.empty(); }
    Vec3 position(u32 index) const {
        return origin + spacing * Vec3{static_cast<f32>(index % counts[0]), static_cast<f32>(index / counts[0] % counts[1]), static_cast<f32>(index / counts[0] / counts[1])};
    }
    // Between the points around it. False: farther than one spacing outside.
    bool sample(Vec3 position, Vec4 (&out)[3]) const;
};

struct Lightmap {
    Image image;      // the square root of the light: rgb times alpha, 1 stands for `range`
    f32 range = 1.0f;
};
struct LightmapPlace {
    u32 lightmap = kInvalidId; // none
    Vec4 scaleOffset{};        // of Mesh::uvs2
};
struct BakedLight {
    Array<Lightmap> lightmaps;
    Array<LightmapPlace> instances; // as in BakeScene::instances
    LightProbes probes;
};
void saveBakedLight(const BakedLight& light, Array<u8>& out); // the pictures as PNG
bool loadBakedLight(Span<const u8> data, BakedLight& out);

// --- The scene ------------------------------------------------------------------------------------------

struct BakeMaterial {
    LinearColor color{0.8f, 0.8f, 0.8f, 1};
    LinearColor emissive{0, 0, 0, 1};
    const Image* texture = nullptr; // sRGB, times the color. Alpha below `alphaCutoff`: a hole
    f32 uvScale = 1.0f;
    f32 alphaCutoff = 0.0f;
    bool doubleSided = false;

    BakeMaterial() = default;
    explicit BakeMaterial(const MaterialDesc& desc, const Image* baseColor = nullptr);
};

struct BakeInstance {
    const geometry::Mesh* mesh = nullptr; // with uvs2, to get a lightmap
    Mat4 transform = Mat4::identity();
    Span<const BakeMaterial> materials; // by Submesh::material; the last one for those beyond
    f32 detail = 1.0f;                  // times BakeSettings::texelsPerMeter. 0: no lightmap
};

struct BakeScene {
    Span<const BakeInstance> instances;
    SunDesc sun;
    Span<const LightDesc> lamps;
    FunctionRef<Vec3(Vec3 direction)> sky; // radiance (nits)
};

struct BakeSettings {
    f32 texelsPerMeter = 8.0f;
    u32 lightmapSize = 1024; // 256, 512, 1024 or 2048. Instances that do not fit get less detail
    u32 samples = 256;       // rays per texel
    u32 bounces = 4;
    bool denoise = true;
    // Light probes in this box; none if it is empty.
    Vec3 probesMin{}, probesMax{};
    f32 probeSpacing = 2.0f;
    u32 probeSamples = 512;
};

// Works on all threads of the job system. False: there was nothing to do, or a mesh is broken.
bool bakeLight(const BakeScene& scene, const BakeSettings& settings, BakedLight& out);

// --- The sky --------------------------------------------------------------------------------------------

// The sky the renderer computes from an AtmosphereDesc, on the CPU (a table; made in about a tenth of a second). Without the
// disc of the sun. Below the horizon: the ground.
class SkyModel {
public:
    SkyModel(const AtmosphereDesc& atmosphere, const SunDesc& sun, f32 height = 0.0f);
    Vec3 radiance(Vec3 direction) const;
    Vec3 operator()(Vec3 direction) const { return radiance(direction); }

private:
    static constexpr u32 kWidth = 96, kHeight = 64;
    Array<Vec3> m_table;
};

} // namespace nt::render
