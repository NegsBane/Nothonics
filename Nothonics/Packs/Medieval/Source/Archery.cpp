#include <Nothonics/Packs/Medieval/Archery.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Sounds.h>
#include <Nothonics/Packs/Basics/Surfaces.h>

namespace nt::packs::medieval {

using namespace characters;
using geometry::Mesh;

namespace {

constexpr Vec3 kY{0, 1, 0}, kZ{0, 0, 1};
// Half of the bow, as it is strung: where its joints are, and the tip
constexpr Vec3 kLimb[] = {{0, 0.13f, 0.004f}, {0, 0.34f, 0.046f}, {0, 0.55f, 0.112f}, {0, 0.76f, 0.17f}};

Vec3 across(Vec3 along) { return normalize(abs(along.y) < 0.9f ? cross(along, kY) : cross(along, Vec3{1, 0, 0})); }

void add(Mesh& all, Mesh piece, u32 material, const Mat4& where = Mat4::identity()) {
    piece.submeshes.clear();
    piece.submeshes.push(geometry::Submesh{0, piece.indices.size(), material});
    piece.tangents.clear();
    all.append(piece, where);
}

// A petal or a leaf along +y that is hollow, seen from both sides
Mesh leaf(f32 long_, f32 wide, f32 hollow) {
    Mesh mesh;
    constexpr u32 kSteps = 5;
    for (u32 i = 0; i <= kSteps; ++i) {
        const f32 t = static_cast<f32>(i) / kSteps, w = wide * sin(kPi * pow(t, 0.75f)) * 0.5f + 0.0006f;
        for (i32 k = -1; k <= 1; ++k) {
            mesh.positions.push({static_cast<f32>(k) * w, t * long_, hollow * (static_cast<f32>(k * k) * 0.5f + t * t)});
            mesh.uvs.push({0.5f + 0.5f * static_cast<f32>(k), t});
        }
    }
    for (u32 i = 0; i < kSteps; ++i) {
        for (u32 k = 0; k < 2; ++k) {
            const u32 a = i * 3 + k;
            mesh.indices.pushAll(a, a + 1, a + 3);
            mesh.indices.pushAll(a + 1, a + 4, a + 3);
        }
    }
    geometry::generateNormals(mesh);
    return mesh;
}

// Looks along +y
void addFlower(Mesh& all, Vec3 at, Vec3 way, f32 size, f32 turned) {
    const Vec3 u = across(way);
    const Mat4 stands = Mat4::translation(at) * Mat4::fromMat3(Mat3::fromColumns(u, way, cross(u, way)));
    for (u32 i = 0; i < 5; ++i) {
        const Quat around = Quat::fromAxisAngle(kY, turned + kTwoPi * static_cast<f32>(i) / 5.0f) * Quat::fromAxisAngle({1, 0, 0}, 1.15f);
        add(all, leaf(size, size * 0.72f, size * 0.12f), 4, stands * around.toMat4());
    }
    add(all, geometry::makeIcoSphere(size * 0.2f, 1).toMesh(), 5, stands * Mat4::translation({0, size * 0.08f, 0}));
}

Vec3 bowAt(f32 y) {
    // A curve through the joints
    const f32 side = y < 0.0f ? -1.0f : 1.0f, high = min(abs(y), kLimb[3].y);
    const Vec3 points[] = {{0, 0, 0}, kLimb[0], kLimb[1], kLimb[2], kLimb[3]};
    u32 i = 0;
    while (i < 3 && high > points[i + 1].y) ++i;
    const f32 t = (high - points[i].y) / (points[i + 1].y - points[i].y);
    const auto slope = [&](u32 k) { return k == 0 ? 0.0f : k == 4 ? 0.16f : (points[k + 1].z - points[k - 1].z) / (points[k + 1].y - points[k - 1].y); };
    const f32 h = points[i + 1].y - points[i].y, t2 = t * t, t3 = t2 * t;
    const f32 z = (2 * t3 - 3 * t2 + 1) * points[i].z + (t3 - 2 * t2 + t) * h * slope(i) + (3 * t2 - 2 * t3) * points[i + 1].z + (t3 - t2) * h * slope(i + 1);
    return {0, side * high, z};
}

} // namespace

void RangerBow::model(animation::Skeleton& skeleton, Mesh& bow) {
    skeleton = makeBowSkeleton(kLimb);
    bow.clear();
    Pcg32 random{11};
    const auto any = [&](f32 low, f32 high) { return lerp(low, high, random.nextFloat()); };
    // The wood, thick in the middle, with knots
    Array<Vec3> line;
    for (i32 i = -38; i <= 38; ++i) line.push(bowAt(0.02f * static_cast<f32>(i)));
    const Vec3 tips[] = {bowAt(-0.76f) + Vec3{0, -0.022f, -0.006f}, bowAt(0.76f) + Vec3{0, 0.022f, -0.006f}};
    line[0] = tips[0], line.back() = tips[1];
    add(bow, geometry::makeTube(line.span(), [](f32 t) {
        const f32 y = abs(2.0f * t - 1.0f);
        return lerp(0.0155f, 0.0058f, pow(y, 0.8f)) + 0.0011f * sin(t * 61.0f) * sin(t * 23.0f + 1.0f);
    }, 14), 0);
    // Where it is held, and bindings beside that
    line.clear();
    for (i32 i = -12; i <= 12; ++i) line.push(bowAt(0.0055f * static_cast<f32>(i)));
    add(bow, geometry::makeTube(line.span(), [](f32 t) { return 0.0178f + 0.0012f * abs(sin(t * 62.0f)); }, 18), 1);
    constexpr f32 kBindings[] = {-0.6f, -0.36f, -0.1f, 0.1f, 0.36f, 0.6f};
    for (const f32 y : kBindings) {
        line.clear();
        for (u32 i = 0; i < 6; ++i) line.push(bowAt(y + 0.004f * static_cast<f32>(i)));
        add(bow, geometry::makeTube(line.span(), [&](f32 t) { return lerp(0.017f, 0.0082f, abs(y) / 0.76f) + 0.0012f * abs(sin(t * 15.0f)); }, 12), 1);
    }
    // Two vines wind around each limb, and flowers stand off to the front
    for (u32 side = 0; side < 2; ++side) {
        const f32 m = side ? -1.0f : 1.0f;
        for (u32 vine = 0; vine < 2; ++vine) {
            line.clear();
            for (u32 i = 0; i <= 90; ++i) {
                const f32 t = static_cast<f32>(i) / 90.0f, a = t * (vine ? 21.0f : -26.0f) + static_cast<f32>(vine) * 2.0f;
                const f32 r = lerp(0.019f, 0.0085f, t) + 0.0035f * (0.5f + 0.5f * sin(t * 37.0f + static_cast<f32>(vine) * 3.0f));
                line.push(bowAt(m * lerp(0.075f, 0.745f, t)) + Vec3{cos(a) * r, 0, sin(a) * r});
            }
            add(bow, geometry::makeTube(line.span(), [](f32 t) { return lerp(0.0024f, 0.001f, t); }, 6), 3);
        }
        for (u32 i = 0; i < 26; ++i) {
            const f32 y = m * lerp(0.1f, 0.74f, (static_cast<f32>(i) + any(0.1f, 0.9f)) / 26.0f);
            const Vec3 from = bowAt(y), way = normalize(Vec3{any(-1.0f, 1.0f), any(-0.5f, 0.7f), any(-1.4f, 0.1f)});
            const bool large = i % 4 == 1;
            const f32 stem = large ? any(0.035f, 0.055f) : any(0.014f, 0.034f);
            const Vec3 bend = across(way) * (stem * any(-0.3f, 0.3f)), to = from + way * (stem + 0.008f);
            const Vec3 stalk[] = {from + way * 0.004f, (from + to) * 0.5f + bend, to};
            add(bow, geometry::makeTube(stalk, [](f32 t) { return lerp(0.0014f, 0.0008f, t); }, 5), 3);
            addFlower(bow, to, normalize(way + bend * 6.0f), large ? any(0.014f, 0.018f) : any(0.005f, 0.009f), any(0.0f, 6.0f));
        }
    }
    // Everything so far bends with the limbs
    bow.joints.clear(), bow.weights.clear();
    for (const Vec3 p : bow.positions) {
        const u32 first = p.y < 0.0f ? kLimbDown1 : kLimbUp1;
        const f32 y = abs(p.y);
        // Half a joint at each joint, and in between only one
        const f32 a = smoothstep(kLimb[0].y - 0.07f, kLimb[0].y + 0.07f, y), b = smoothstep(kLimb[1].y - 0.09f, kLimb[1].y + 0.09f, y), c = smoothstep(kLimb[2].y - 0.09f, kLimb[2].y + 0.09f, y);
        geometry::JointIndices joints;
        joints.index[0] = kBowGrip, joints.index[1] = static_cast<u16>(first), joints.index[2] = static_cast<u16>(first + 1), joints.index[3] = static_cast<u16>(first + 2);
        bow.joints.push(joints);
        bow.weights.push({1.0f - a, a * (1.0f - b), b * (1.0f - c), c});
    }
    // The string: straight from the tips to where it is held
    line.clear();
    for (i32 i = -20; i <= 20; ++i) line.push({0, static_cast<f32>(i) / 20.0f * kLimb[3].y, kLimb[3].z});
    Mesh string;
    add(string, geometry::makeTube(line.span(), [](f32 t) { return abs(t - 0.5f) < 0.04f ? 0.0021f : 0.0013f; }, 6), 2);
    for (const Vec3 p : string.positions) {
        const f32 t = saturate(abs(p.y) / kLimb[3].y);
        geometry::JointIndices joints;
        joints.index[0] = kStringMiddle, joints.index[1] = static_cast<u16>(p.y < 0.0f ? kStringDown : kStringUp), joints.index[2] = joints.index[3] = 0;
        string.joints.push(joints), string.weights.push({1.0f - t, t, 0, 0});
    }
    bow.append(string);
}

Mesh RangerBow::makeArrow(f32 long_) {
    Mesh arrow;
    const f32 half = long_ * 0.5f;
    const Vec3 shaft[] = {{0, 0, half}, {0, 0, half - 0.02f}, {0, 0, 0}, {0, 0, -half + 0.05f}};
    add(arrow, geometry::makeTube(shaft, [](f32) { return 0.0042f; }, 10), 0);
    const Vec3 socket[] = {{0, 0, -half + 0.075f}, {0, 0, -half + 0.05f}, {0, 0, -half + 0.03f}};
    add(arrow, geometry::makeTube(socket, [](f32 t) { return lerp(0.0056f, 0.004f, t); }, 10), 1);
    // Its end shines, so that one sees where it went
    const Vec3 end[] = {{0, 0, half - 0.024f}, {0, 0, half - 0.012f}, {0, 0, half}};
    add(arrow, geometry::makeTube(end, [](f32 t) { return lerp(0.0055f, 0.0085f, t); }, 10), 3);
    // The head: a leaf with four faces
    Mesh head;
    const Vec3 ring[] = {{0.0115f, 0, 0}, {0, 0.0036f, 0}, {-0.0115f, 0, 0}, {0, -0.0036f, 0}};
    const Vec3 tip{0, 0, -half}, base{0, 0, -half + 0.052f}, middle{0, 0, -half + 0.036f};
    for (u32 i = 0; i < 4; ++i) {
        const Vec3 a = middle + ring[i], b = middle + ring[(i + 1) % 4];
        const u32 first = head.positions.size();
        head.positions.pushAll(a, b, tip, b, a, base);
        for (u32 k = 0; k < 6; ++k) head.indices.push(first + k);
    }
    geometry::generateFlatNormals(head);
    head.uvs.resize(head.positions.size());
    if (head.volume() < 0.0f) {
        for (u32 i = 0; i + 2 < head.indices.size(); i += 3) swap(head.indices[i + 1], head.indices[i + 2]);
        geometry::generateFlatNormals(head);
    }
    add(arrow, move(head), 1);
    for (u32 i = 0; i < 3; ++i) {
        const Quat around = Quat::fromAxisAngle(kZ, kTwoPi * static_cast<f32>(i) / 3.0f);
        for (u32 k = 0; k < 3; ++k) {
            // Three small leaves behind each other
            const Mat4 lies = Mat4::translation({0, 0.003f, half - 0.09f + 0.028f * static_cast<f32>(k)}) * Quat::fromAxisAngle({1, 0, 0}, 0.62f).toMat4() * Quat::fromAxisAngle(kY, kPi * 0.5f).toMat4();
            add(arrow, leaf(0.036f, 0.017f, 0.002f), 2, around.toMat4() * lies);
        }
    }
    return arrow;
}

Mesh RangerBow::makeQuiverful(f32 long_, u32 count) {
    Mesh all;
    const Mesh one = makeArrow(long_);
    Pcg32 random{19};
    for (u32 i = 0; i < count; ++i) {
        // Close together at the bottom, leaning outward at the top
        const f32 a = static_cast<f32>(i) * 2.4f, r = 0.034f * sqrt((static_cast<f32>(i) + 0.3f) / static_cast<f32>(count));
        const Vec3 out{cos(a), sin(a), 0};
        const Quat leans = Quat::fromTo({0, 0, -1}, normalize(Vec3{0, 0, -1} - out * (r * 0.8f)));
        all.append(one, Mat4::translation(out * (r * 1.25f) + Vec3{0, 0, -0.5f * long_ - 0.05f * random.nextFloat()}) * (leans * Quat::fromAxisAngle(kZ, a * 1.7f)).toMat4());
    }
    return all;
}

void RangerBow::make(runtime::Engine& engine) {
    render::Scene& scene = engine.scene();
    model(gear.skeleton, gear.bow);
    geometry::generateTangents(gear.bow);
    const render::MaterialId wood = basics::addMaterial(scene, basics::makeWood(256, colorFromHex(0x6B4526), colorFromHex(0x2A170C)), 7.0f);
    const auto material = [&](u32 color, f32 roughness, f32 metallic, f32 nits = 0.0f, bool thin = false) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(color), desc.roughness = roughness, desc.metallic = metallic, desc.doubleSided = thin;
        if (nits > 0.0f) desc.emissive = colorFromHex(color), desc.emissiveIntensity = nits;
        return scene.addMaterial(desc);
    };
    const render::MaterialId leather = material(0x3A2417, 0.6f, 0.0f), string = material(0xB9AE96, 0.7f, 0.0f), vine = material(0x4E3A24, 0.8f, 0.0f), petal = material(0x6FB3BE, 0.5f, 0.0f, 260.0f, true), middle = material(0xCFEFE6, 0.4f, 0.0f, 900.0f);
    gear.bowMaterials.clear();
    gear.bowMaterials.pushAll(wood, leather, string, vine, petal, middle);
    Mesh arrow = makeArrow(gear.arrowLength);
    geometry::generateTangents(arrow);
    gear.arrow = scene.addMesh(arrow);
    Mesh many = makeQuiverful(gear.arrowLength - 0.07f);
    geometry::generateTangents(many);
    gear.quiverful = scene.addMesh(many);
    gear.arrowMaterials.clear();
    gear.arrowMaterials.pushAll(material(0x5A3A20, 0.65f, 0.0f), material(0xA5703A, 0.35f, 1.0f), material(0x454C22, 0.8f, 0.0f, 0.0f, true), material(0x58DCCB, 0.4f, 0.0f, 9000.0f));
    gear.brace = kLimb[3].z;

    m_take = basics::makeWhoosh(0.22f, 5), m_creak = basics::makeCreak(1.9f, 4), m_loose = basics::makeTwang(1.0f, 3), m_breaks = basics::makeCrack(1.6f, 9);
    for (u32 i = 0; i < 3; ++i) m_hits[i] = basics::makeStuck(20 + i), gear.sounds.hits[i] = &m_hits[i];
    gear.sounds.take = &m_take, gear.sounds.creak = &m_creak, gear.sounds.loose = &m_loose, gear.sounds.breaks = &m_breaks;
}

// --- Targets ------------------------------------------------------------------------------------------------------------------------

void StrawTarget::make(runtime::Engine& engine) {
    render::Scene& scene = engine.scene();
    // The coils from the front, with the rings painted on them, weathered
    constexpr u32 kSize = 512;
    basics::SurfaceTextures front;
    asset::Image* const images[] = {&front.color, &front.normal, &front.metalRough};
    for (asset::Image* image : images) image->width = image->height = kSize, image->pixels.resize(kSize * kSize * 4);
    const LinearColor paints[kRings] = {colorFromHex(0xC9A227), colorFromHex(0xA6322A), colorFromHex(0x2F6E8E), colorFromHex(0x35322E), colorFromHex(0xE4DCC4)};
    const LinearColor straw = colorFromHex(0xC2A05A);
    Pcg32 random{3};
    for (u32 y = 0; y < kSize; ++y) {
        for (u32 x = 0; x < kSize; ++x) {
            const f32 u = (static_cast<f32>(x) + 0.5f) / kSize * 2.0f - 1.0f, v = (static_cast<f32>(y) + 0.5f) / kSize * 2.0f - 1.0f;
            const f32 r = sqrt(u * u + v * v), a = atan2(v, u), coil = fract(r * 15.0f + a / kTwoPi), bulge = sin(coil * kPi);
            const f32 stalks = 0.5f + 0.5f * sin(a * 170.0f + sin(r * 60.0f) * 2.0f + coil * 5.0f), grain = random.nextFloat();
            const u32 ring = min(static_cast<u32>(r * kRings), kRings - 1);
            const f32 worn = saturate(0.24f + 0.4f * stalks * (1.0f - bulge) + 0.25f * (grain - 0.5f));
            LinearColor c = lerp(paints[ring], straw, worn);
            const f32 dark = 0.4f + 0.6f * sqrt(bulge);
            c = {c.r * dark, c.g * dark, c.b * dark, 1};
            const Vec3 n = normalize(Vec3{u / max(r, 0.01f) * -cos(coil * kPi) * 0.75f, -v / max(r, 0.01f) * -cos(coil * kPi) * 0.75f, 1.0f} + Vec3{0.25f * (stalks - 0.5f), 0.2f * (grain - 0.5f), 0});
            const f32 colors[] = {c.r, c.g, c.b}, values[] = {0.5f + 0.5f * bulge, 0.9f, 0.0f};
            for (u32 k = 0; k < 3; ++k) {
                front.color.at(x, y)[k] = static_cast<u8>(linearToSrgb(saturate(colors[k])) * 255.0f + 0.5f);
                front.normal.at(x, y)[k] = static_cast<u8>((n[k] * 0.5f + 0.5f) * 255.0f + 0.5f);
                front.metalRough.at(x, y)[k] = static_cast<u8>(values[k] * 255.0f + 0.5f);
            }
            for (asset::Image* image : images) image->at(x, y)[3] = 255;
        }
    }
    Mesh shape;
    constexpr u32 kSides = 48;
    for (u32 face = 0; face < 2; ++face) {
        Mesh disc;
        const f32 z = face ? -kDepth * 0.5f : kDepth * 0.5f, m = face ? -1.0f : 1.0f;
        disc.positions.push({0, 0, z + m * 0.012f}), disc.normals.push({0, 0, m}), disc.uvs.push({0.5f, 0.5f});
        for (u32 i = 0; i <= kSides; ++i) {
            const f32 a = kTwoPi * static_cast<f32>(i) / kSides, x = cos(a), y = sin(a);
            disc.positions.push({x * kRadius, y * kRadius, z}), disc.normals.push({0, 0, m}), disc.uvs.push({0.5f + 0.5f * m * x, 0.5f - 0.5f * y});
            if (i == kSides) break;
            if (face) disc.indices.pushAll(0u, i + 2, i + 1);
            else disc.indices.pushAll(0u, i + 1, i + 2);
        }
        add(shape, move(disc), face);
    }
    // Its rim: coils, one behind the other
    for (u32 i = 0; i < 4; ++i) add(shape, geometry::makeTorus(kRadius - 0.004f, kDepth * 0.135f, kSides, 8).toMesh(), 1, Mat4::translation({0, 0, kDepth * (-0.375f + 0.25f * static_cast<f32>(i))}) * Quat::fromAxisAngle({1, 0, 0}, kPi * 0.5f).toMat4());
    geometry::generateTangents(shape);
    round = scene.addMesh(shape);
    render::MaterialDesc plain;
    plain.baseColor = colorFromHex(0xA8894B), plain.roughness = 0.95f;
    roundMaterials.clear();
    roundMaterials.pushAll(basics::addMaterial(scene, front), scene.addMaterial(plain));

    Mesh legs;
    const auto pole = [&](Vec3 a, Vec3 b, f32 r) {
        const Vec3 points[] = {a, lerp(a, b, 0.5f), b};
        add(legs, geometry::makeTube(points, [&](f32 t) { return r * (1.0f - 0.15f * t); }, 10), 0);
    };
    const f32 behind = -kDepth * 0.5f - 0.035f;
    for (u32 i = 0; i < 2; ++i) {
        const f32 m = i ? 1.0f : -1.0f;
        pole({m * 0.62f, -kMiddle, behind + 0.12f}, {m * 0.1f, 0.78f, behind - 0.05f}, 0.032f);
    }
    pole({0, -kMiddle, behind - 0.85f}, {0, 0.76f, behind - 0.07f}, 0.032f);
    pole({-0.6f, -0.5f, behind + 0.03f}, {0.6f, -0.5f, behind + 0.03f}, 0.026f);
    pole({-0.42f, 0.32f, behind}, {0.42f, 0.32f, behind}, 0.024f);
    geometry::generateTangents(legs);
    stand = scene.addMesh(legs);
    standMaterials.clear();
    standMaterials.push(basics::addMaterial(scene, basics::makeWood(256, colorFromHex(0x8A6A44), colorFromHex(0x4A3220)), 3.0f));
}

ecs::Entity StrawTarget::place(runtime::Engine& engine, Vec3 at, f32 yaw, bool hangs) const {
    using namespace runtime;
    ecs::World& world = engine.world();
    MeshRenderer shape;
    shape.mesh = round, shape.materials = roundMaterials;
    const Quat turned = Quat::fromAxisAngle(kY, yaw) * (hangs ? Quat{} : Quat::fromAxisAngle({1, 0, 0}, -0.08f));
    Collider solid;
    solid.shape = physics::Shape::makeBox({kRadius * 0.88f, kRadius * 0.88f, kDepth * 0.5f});
    const ecs::Entity target = world.create(LocalTransform{Transform{at + Vec3{0, hangs ? 0.0f : kMiddle, 0}, turned, Vec3{1.0f}}}, move(shape), move(solid));
    if (hangs) {
        RigidBody body;
        body.mass = 14.0f, body.linearDamping = 0.15f, body.angularDamping = 0.35f;
        world.add(target, move(body));
        return target;
    }
    MeshRenderer legs;
    legs.mesh = stand, legs.materials = standMaterials;
    ecs::setParent(world, world.create(LocalTransform{}, move(legs)), target);
    return target;
}

u32 StrawTarget::score(const Transform& round, Vec3 hit) {
    const Vec3 at = inverse(round).transformPoint(hit);
    const f32 away = sqrt(at.x * at.x + at.y * at.y) / kRadius;
    return at.z < 0.0f || away >= 1.0f ? 0 : kRings - min(static_cast<u32>(away * kRings), kRings - 1);
}

} // namespace nt::packs::medieval
