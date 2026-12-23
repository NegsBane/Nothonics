#include <Nothonics/Packs/Nature/Rocks.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::nature {

namespace {
void triangle(geometry::Mesh& mesh, Vec3 a, Vec3 b, Vec3 c) {
    const u32 first = mesh.positions.size();
    mesh.positions.pushAll(a, b, c);
    mesh.indices.pushAll(first, first + 1, first + 2);
}
} // namespace

void makeFloatingIsland(f32 radius, u32 seed, FloatingIsland& island) {
    constexpr u32 kSides = 30, kRings = 6;
    Pcg32 random(seed);
    f32 wave[4];
    for (f32& w : wave) w = random.nextFloat() * kTwoPi;
    const auto rim = [&](u32 side, f32 rough) {
        const f32 a = kTwoPi * static_cast<f32>(side % kSides) / static_cast<f32>(kSides);
        return 1.0f + rough * (0.5f * sin(a * 2.0f + wave[0]) + 0.35f * sin(a * 3.0f + wave[1]) + 0.3f * sin(a * 5.0f + wave[2]) + 0.25f * sin(a * 7.0f + wave[3]));
    };
    // How wide and how deep the rings are, as parts of the radius; the first two are grass
    const f32 wide[kRings] = {1.0f, 1.02f, 0.9f, 0.66f, 0.36f, 0.12f}, deep[kRings] = {0.0f, 0.07f, 0.22f, 0.55f, 0.95f, 1.35f};
    Vec3 points[kRings][kSides];
    for (u32 r = 0; r < kRings; ++r) {
        for (u32 s = 0; s < kSides; ++s) {
            const f32 a = kTwoPi * static_cast<f32>(s) / static_cast<f32>(kSides), w = radius * wide[r] * rim(s, r < 2 ? 0.05f : 0.05f + 0.06f * static_cast<f32>(r)) * (r < 2 ? 1.0f : 0.9f + 0.2f * random.nextFloat());
            points[r][s] = {cos(a) * w, -radius * deep[r] * (r < 2 ? 1.0f : 0.88f + 0.24f * random.nextFloat()), sin(a) * w};
        }
    }
    geometry::Mesh &grass = island.grass, &rock = island.rock;
    grass.clear(), rock.clear();
    for (u32 s = 0; s < kSides; ++s) {
        const u32 t = (s + 1) % kSides;
        triangle(grass, {0, 0, 0}, points[0][t], points[0][s]);
        for (u32 r = 0; r + 1 < kRings; ++r) {
            geometry::Mesh& mesh = r == 0 ? grass : rock;
            triangle(mesh, points[r][s], points[r][t], points[r + 1][t]);
            triangle(mesh, points[r][s], points[r + 1][t], points[r + 1][s]);
        }
        triangle(rock, points[kRings - 1][s], points[kRings - 1][t], {0, -radius * 1.5f, 0});
    }
    geometry::generateFlatNormals(grass);
    geometry::generateFlatNormals(rock);
}

geometry::Mesh makeCrystal(f32 radius, f32 halfHeight) {
    geometry::Mesh mesh;
    for (u32 i = 0; i < 6; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / 6.0f, b = kTwoPi * static_cast<f32>(i + 1) / 6.0f;
        const Vec3 p{cos(a) * radius, 0.24f * halfHeight, sin(a) * radius}, q{cos(b) * radius, 0.24f * halfHeight, sin(b) * radius};
        triangle(mesh, q, p, {0, halfHeight, 0});
        triangle(mesh, p, q, {0, -halfHeight, 0});
    }
    geometry::generateFlatNormals(mesh);
    return mesh;
}

} // namespace nt::packs::nature
