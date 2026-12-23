#include <Game/TerrainDemo.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Brushes.h>
#include <Nothonics/Terrain/Generation.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;

namespace {
constexpr StringView kTools[] = {"Raise (Shift: lower)", "Smooth", "Flatten", "Roughen"};

} // namespace

geometry::Mesh makeTree(bool pine) {
    geometry::Mesh tree;
    geometry::Mesh trunk = geometry::makeCone(pine ? 0.22f : 0.32f, pine ? 7.0f : 4.5f, 8).toMesh();
    trunk.submeshes.push(geometry::Submesh{0, trunk.indices.size(), 0});
    tree.append(trunk, Mat4::translation({0, pine ? 3.4f : 2.1f, 0}));
    const auto leaves = [&](geometry::Mesh part, Vec3 at, Vec3 scale) {
        part.submeshes.clear();
        part.submeshes.push(geometry::Submesh{0, part.indices.size(), 1});
        tree.append(part, Mat4::translation(at) * Mat4::scale(scale));
    };
    if (pine) {
        for (u32 i = 0; i < 4; ++i) leaves(geometry::makeCone(1.0f, 1.0f, 9).toMesh(), {0, 2.4f + 1.45f * static_cast<f32>(i), 0}, Vec3{1.75f - 0.38f * static_cast<f32>(i), 2.4f, 1.75f - 0.38f * static_cast<f32>(i)});
    } else {
        const Vec3 at[] = {{0, 4.4f, 0}, {1.1f, 3.7f, 0.4f}, {-0.9f, 3.8f, 0.8f}, {-0.2f, 3.6f, -1.2f}};
        const f32 size[] = {1.7f, 1.2f, 1.25f, 1.2f};
        for (u32 i = 0; i < 4; ++i) leaves(geometry::makeUvSphere(1.0f, 10, 7).toMesh(), at[i], Vec3{size[i], size[i] * 0.8f, size[i]});
    }
    return tree;
}

bool TerrainDemo::build() {
    camera.place({90.0f, 42.0f, 150.0f}, {0.0f, 12.0f, 0.0f});
    camera.speed = 25.0f;
    m_shape = &controls().addAction("shape", input::ActionType::Button);
    m_shape->bind(input::Control::mouse(input::MouseControl::Left));
    m_less = button("less", platform::Key::LeftShift);

    m_layers.clear();
    const auto layer = [&](const char* name, u32 color, f32 roughness) -> terrain::MaterialLayer& {
        terrain::MaterialLayer& l = m_layers.emplace();
        l.name = name;
        l.color = colorFromHex(color);
        l.roughness = roughness;
        return l;
    };
    terrain::MaterialLayer& grass = layer("grass", 0x6E8B3D, 0.95f);
    grass.minHeight = 2.2f, grass.maxHeight = 58.0f, grass.maxSlope = 0.74f, grass.heightTransition = 1.2f;
    terrain::MaterialLayer& rock = layer("rock", 0x85796B, 0.85f);
    rock.minSlope = 0.72f, rock.slopeTransition = 0.12f, rock.strength = 1.6f;
    terrain::MaterialLayer& sand = layer("sand", 0xD9C08C, 0.95f);
    sand.maxHeight = 2.2f, sand.heightTransition = 1.2f, sand.maxSlope = 0.7f;
    terrain::MaterialLayer& snow = layer("snow", 0xF2F5FA, 0.6f);
    snow.minHeight = 60.0f, snow.heightTransition = 6.0f, snow.maxSlope = 0.8f, snow.strength = 1.4f;

    m_field.resize(kSide, kSide, 1.0f, {-256.0f, -20.0f, -256.0f});
    grow();
    TerrainSurface surface;
    surface.field = &m_field;
    surface.splat = &m_splat;
    surface.lowest = 0.0f, surface.highest = 130.0f;
    for (u32 i = 0; i < 4; ++i) {
        surface.look.layers[i].color = m_layers[i].color;
        surface.look.layers[i].roughness = m_layers[i].roughness;
    }
    m_land = world().create(LocalTransform{}, move(surface));

    render::Renderer& renderer = engine().renderer();
    if (!m_grass.initialize(renderer, 1u << 19)) return false;
    renderer.addFeature(&m_grass);
    m_grass.desc.bladeHeight = 0.7f;
    m_grass.desc.bladeWidth = 0.07f;
    m_grass.desc.maxDistance = 110.0f;
    m_grass.desc.thinningStart = 30.0f;
    m_grass.desc.baseColor = colorFromHex(0x3F5A22);
    m_grass.desc.tipColor = colorFromHex(0x93AE4E);

    m_pine = engine().scene().addMesh(makeTree(true));
    m_oak = engine().scene().addMesh(makeTree(false));
    m_treeMaterials.clear();
    m_treeMaterials.pushAll(paint(0x5B4330, 0.9f), paint(0x2F5130, 0.9f), paint(0x557A33, 0.9f));
    plant();

    // The sea, and boxes that swim in it
    WaterSurface water;
    water.look.size = 2400.0f;
    water.look.resolution = 384;
    m_water = world().create(LocalTransform{Transform::fromTranslation({0, kSea, 0})}, water);
    m_crates.clear();
    Pcg32 random(5);
    for (u32 i = 0; i < 24; ++i) {
        const f32 a = random.nextFloat() * kTwoPi;
        m_crates.push(block({cos(a) * 185.0f, 3.0f, sin(a) * 185.0f}, Vec3{1.6f}, paint(0x9C6B3C, 0.8f), 1500.0f));
    }
    return true;
}

void TerrainDemo::clear() {
    engine().renderer().removeFeature(&m_grass);
    m_grass.shutdown();
}

void TerrainDemo::grow() {
    const Stopwatch watch;
    using terrain::LayerBlend;
    using terrain::NoiseType;
    const terrain::NoiseLayer layers[] = {
        {.type = NoiseType::Simplex, .frequency = 1.0f / 260.0f, .amplitude = 48.0f, .octaves = 6, .exponent = 1.15f, .warp = 30.0f, .seed = m_seed},
        {.type = NoiseType::Ridged, .frequency = 1.0f / 190.0f, .amplitude = 78.0f, .octaves = 6, .exponent = 2.8f, .warp = 22.0f, .maskMin = 20.0f, .maskFade = 14.0f, .seed = m_seed + 100},
        {.type = NoiseType::Simplex, .frequency = 1.0f / 14.0f, .amplitude = 1.1f, .octaves = 3, .seed = m_seed + 200},
    };
    terrain::generate(m_field, layers);
    terrain::radialFalloff(m_field, {0, 0}, 105.0f, 130.0f, 4.0f);
    if (m_rain) {
        terrain::HydraulicErosion rain;
        rain.droplets = 120000;
        rain.seed = m_seed;
        terrain::erodeHydraulic(m_field, rain);
        terrain::ThermalErosion frost;
        frost.iterations = 12;
        frost.talusAngle = 0.85f;
        terrain::erodeThermal(m_field, frost);
    }
    m_field.markDirty({0, 0, static_cast<i32>(kSide), static_cast<i32>(kSide)});
    dress();
    m_growSeconds = watch.elapsed().seconds();
}

void TerrainDemo::dress() {
    if (m_splat.columns() != kSide) m_splat.resize(kSide, kSide, 4);
    terrain::computeAutoMaterial(m_field, m_layers.span(), m_splat);
    m_splat.changed();
}

void TerrainDemo::plant() {
    Pcg32 random(m_seed * 31 + 7);
    Array<render::FoliageInstance> blades;
    blades.reserve(1u << 19);
    for (u32 i = 0; i < 2600000 && blades.size() < (1u << 19); ++i) {
        const f32 x = random.nextFloat() * 420.0f - 210.0f, z = random.nextFloat() * 420.0f - 210.0f;
        const Vec2 at = m_field.toGrid(x, z);
        if (m_splat.sample(at, 0) < 0.35f + 0.6f * random.nextFloat()) continue;
        blades.push({.position = {x, m_field.sample(x, z), z}, .yaw = random.nextFloat() * kTwoPi, .scale = 0.6f + 0.8f * random.nextFloat(), .variation = random.nextFloat()});
    }
    m_grass.setInstances(blades.span());

    for (const Entity tree : m_trees) world().destroy(tree);
    m_trees.clear();
    for (u32 i = 0; i < 9000 && m_trees.size() < 1100; ++i) {
        const f32 x = random.nextFloat() * 400.0f - 200.0f, z = random.nextFloat() * 400.0f - 200.0f, y = m_field.sample(x, z);
        const f32 slope = m_field.slope(x, z);
        if (y < 3.5f || y > 62.0f || slope > 0.7f) continue;
        // Woods and clearings
        if (terrain::evaluateLayer({.frequency = 1.0f / 60.0f, .octaves = 2, .seed = m_seed + 300}, {x, z}) < 0.35f + 0.35f * random.nextFloat()) continue;
        const bool pine = y > 18.0f + random.nextFloat() * 14.0f;
        const f32 size = 0.7f + 0.6f * random.nextFloat();
        MeshRenderer look(pine ? m_pine : m_oak, m_treeMaterials[0]);
        look.materials.push(m_treeMaterials[pine ? 1 : 2]);
        m_trees.push(world().create(LocalTransform{Transform{{x, y - 0.15f, z}, Quat::fromAxisAngle({0, 1, 0}, random.nextFloat() * kTwoPi), Vec3{size}}}, move(look)));
    }
    m_treeCount = m_trees.size();
}

void TerrainDemo::sculpt(f32 dt) {
    Ray ray;
    f32 t = 0.0f;
    Vec3 normal;
    if (!rayFromMouse(ray) || !m_field.raycast(ray.origin, ray.direction, 900.0f, t, normal)) return;
    const Vec3 at = ray.origin + ray.direction * t;
    // The brush, as a circle on the ground
    render::DebugDraw& draw = engine().debugDraw();
    Vec3 before{};
    for (u32 i = 0; i <= 48; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / 48.0f, x = at.x + cos(a) * m_radius, z = at.z + sin(a) * m_radius;
        const Vec3 p{x, m_field.sample(x, z) + 0.3f, z};
        if (i > 0) draw.line(before, p, {1.0f, 0.85f, 0.2f, 1}, 0.0f, false);
        before = p;
    }
    if (m_shape->pressed()) m_flatHeight = at.y;
    if (!m_shape->down()) return;
    terrain::Brush brush;
    brush.center = {at.x, at.z};
    brush.radius = m_radius;
    brush.strength = m_tool == 0 ? m_strength * dt * (m_less->down() ? -1.0f : 1.0f) : saturate(m_strength * 0.4f * dt);
    if (m_tool == 0) terrain::raise(m_field, brush);
    else if (m_tool == 1) terrain::smooth(m_field, brush);
    else if (m_tool == 2) terrain::flatten(m_field, brush, m_flatHeight);
    else brush.strength = m_strength * 0.2f * dt, terrain::addNoise(m_field, brush, 0.15f, frames());
    terrain::computeAutoMaterial(m_field, m_layers.span(), m_splat, m_field.rectAround(brush.center, m_radius + 2.0f));
    m_splat.changed();
    m_touched = true;
}

void TerrainDemo::frame(f32 dt) {
    if (!unattended()) sculpt(dt);
    if (m_touched && !m_shape->down()) m_touched = false, plant();
    const Vec3 eye = camera.position(); // stays above land that rises
    camera.raiseTo(m_field.sample(eye.x, eye.z) + 0.4f);
    m_grass.desc.windStrength = m_wind ? 0.25f : 0.0f;
}

void TerrainDemo::widgets(ui::Context& ui) {
    ui.labelFormat("%u blades of grass, %u trees", m_grass.instanceCount(), m_treeCount);
    ui.labelFormat("Made in %.2f s", m_growSeconds);
    if (ui.primaryButton("Another island")) ++m_seed, grow(), plant();
    ui.sameLine();
    if (ui.checkbox("Worn by rain", m_rain)) grow(), plant();
    ui.combo("Tool", m_tool, kTools);
    ui.slider("Size", m_radius, 3.0f, 60.0f, "%.0f m");
    ui.slider("Strength", m_strength, 1.0f, 40.0f, "%.0f");
    ui.checkbox("Wind", m_wind);
    if (WaterSurface* water = world().getMut<WaterSurface>(m_water)) {
        ui.slider("Waves", water->sea.height, 0.0f, 1.5f, "%.2f m");
        ui.slider("Wave length", water->sea.length, 5.0f, 60.0f, "%.0f m");
    }
    ui.paragraph("Left mouse button: shape the land. WASD, Q, E and the right mouse button: fly.");
}

} // namespace sandbox
