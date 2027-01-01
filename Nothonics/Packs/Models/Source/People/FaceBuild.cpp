#include "FaceBuild.h"

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Model.h>

namespace nt::packs::models::face {

Skin::Skin(const Making& making) {
    u32 version = 1;
    const String name = headName(making.traits, version);
    const u32 kind = findKind(String::format("People/%s", name.cStr()).view());
    if (kind == kNoKind) return;
    m_file = making.library.load(kind, clamp(version, 1u, versionsOf(kind)));
    const runtime::Model* const model = m_file ? m_file.get() : nullptr;
    if (model) model->forEachSkinnedPart([&](StringView node, u32, const geometry::Mesh& mesh, Span<const render::MaterialId>) {
        if (node == "Head") m_mesh = &mesh;
    });
}
void Skin::near(Vec3 low, Vec3 high) {
    m_some.clear();
    if (!m_mesh) return;
    for (u32 t = 0; t + 2 < m_mesh->indices.size(); t += 3) {
        const Vec3 a = m_mesh->positions[m_mesh->indices[t]], b = m_mesh->positions[m_mesh->indices[t + 1]], c = m_mesh->positions[m_mesh->indices[t + 2]];
        const Vec3 least = min(a, min(b, c)), most = max(a, max(b, c));
        if (least.x <= high.x && most.x >= low.x && least.y <= high.y && most.y >= low.y && least.z <= high.z && most.z >= low.z) m_some.push(t);
    }
}
bool Skin::hit(Vec3 from, Vec3 way, Spot& spot) const {
    f32 best = 1e9f;
    way = normalize(way);
    for (const u32 t : m_some) {
        const u32 ia = m_mesh->indices[t], ib = m_mesh->indices[t + 1], ic = m_mesh->indices[t + 2];
        const Vec3 a = m_mesh->positions[ia], e = m_mesh->positions[ib] - a, f = m_mesh->positions[ic] - a, h = cross(way, f);
        const f32 det = dot(e, h);
        if (det < 1e-12f) continue; // only from outside
        const Vec3 s = from - a, q = cross(s, e);
        const f32 u = dot(s, h) / det, v = dot(way, q) / det, far = dot(f, q) / det;
        if (u < -1e-4f || v < -1e-4f || u + v > 1.0002f || far < 0.0f || far >= best) continue;
        best = far;
        const f32 w = 1.0f - u - v;
        spot.at = from + way * far;
        spot.out = normalize(m_mesh->normals[ia] * w + m_mesh->normals[ib] * u + m_mesh->normals[ic] * v);
        spot.uv = m_mesh->uvs.empty() ? Vec2{} : m_mesh->uvs[ia] * w + m_mesh->uvs[ib] * u + m_mesh->uvs[ic] * v;
    }
    return best < 1e8f;
}

Clay::Clay(const Making& making) {
    const u32 head = making.kit.skeleton.find(Name("head"));
    joint = static_cast<u16>(head == animation::kNoJoint ? 0u : head);
}
u32 Clay::point(Vec3 at, Vec3 out, Vec2 uv, Vec3 shade) {
    mesh.positions.push(at), mesh.normals.push(out), mesh.uvs.push(uv), mesh.colors.push(Vec4{shade.x, shade.y, shade.z, 1.0f});
    geometry::JointIndices joints;
    joints.index[0] = joint;
    mesh.joints.push(joints), mesh.weights.push(Vec4{1.0f, 0.0f, 0.0f, 0.0f});
    return mesh.positions.size() - 1;
}
void Clay::sheet(u32 first, u32 wide, u32 rows, bool turned, bool closed) {
    for (u32 r = 0; r + 1 < rows; ++r) {
        for (u32 i = 0; i + (closed ? 0 : 1) < wide; ++i) {
            const u32 j = (i + 1) % wide, a = first + r * wide + i, b = first + r * wide + j, c = a + wide, d = b + wide;
            if (turned) mesh.indices.pushAll(a, c, b), mesh.indices.pushAll(b, c, d);
            else mesh.indices.pushAll(a, b, c), mesh.indices.pushAll(b, d, c);
        }
    }
}
void Clay::part(u32 material) {
    if (mesh.indices.size() == m_done) return;
    geometry::Submesh one;
    one.firstIndex = m_done, one.indexCount = mesh.indices.size() - m_done, one.material = material;
    mesh.submeshes.push(one);
    m_done = mesh.indices.size();
}
void Clay::light(u32 first) {
    for (u32 i = first; i < mesh.normals.size(); ++i) mesh.normals[i] = {};
    for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const u32 a = mesh.indices[t], b = mesh.indices[t + 1], c = mesh.indices[t + 2];
        if (a < first) continue;
        const Vec3 n = cross(mesh.positions[b] - mesh.positions[a], mesh.positions[c] - mesh.positions[a]);
        mesh.normals[a] = mesh.normals[a] + n, mesh.normals[b] = mesh.normals[b] + n, mesh.normals[c] = mesh.normals[c] + n;
    }
    for (u32 i = first; i < mesh.normals.size(); ++i) mesh.normals[i] = lengthSquared(mesh.normals[i]) > 0.0f ? normalize(mesh.normals[i]) : Vec3{0.0f, 0.0f, -1.0f};
}
void Clay::tube(Span<const Vec3> way, Span<const f32> radii, u32 sides, Vec3 across, f32 flat, Span<const Vec3> shades) {
    const u32 first = mesh.positions.size(), rows = static_cast<u32>(way.size());
    f32 along = 0.0f;
    for (u32 i = 0; i < rows; ++i) {
        const Vec3 forward = normalize(way[min(i + 1, rows - 1)] - way[i ? i - 1 : 0]);
        Vec3 b = across - forward * dot(across, forward);
        b = lengthSquared(b) > 1e-8f ? normalize(b) : Vec3{1.0f, 0.0f, 0.0f};
        const Vec3 a = cross(b, forward);
        if (i) along += distance(way[i], way[i - 1]);
        for (u32 s = 0; s < sides; ++s) {
            const f32 angle = kTwoPi * static_cast<f32>(s) / static_cast<f32>(sides), x = cos(angle), y = sin(angle) * flat;
            point(way[i] + (a * x + b * y) * radii[i], normalize(a * x + b * y), {static_cast<f32>(s) / static_cast<f32>(sides) * 0.02f, along}, shades[min<usize>(i, shades.size() - 1)]);
        }
    }
    sheet(first, sides, rows, false, true);
    const u32 tip = point(way[rows - 1], normalize(way[rows - 1] - way[rows - 2]), {0.01f, along}, shades[min<usize>(rows - 1, shades.size() - 1)]), last = first + (rows - 1) * sides;
    for (u32 s = 0; s < sides; ++s) mesh.indices.pushAll(last + s, last + (s + 1) % sides, tip);
}

bool hasFace(const Making& making) {
    for (const Choice& part : making.outfit.parts) {
        if (part.name.view().startsWith("Head") && !part.name.view().startsWith("Headband")) return true;
    }
    return false; // a closed helmet
}
u32 hatBits(const Making& making) {
    u32 bits = 0;
    for (const Choice& part : making.outfit.parts) bits |= part.bits;
    return bits;
}
render::MaterialId skinMaterial(const Making& making, StringView kind, StringView node, const char* named) {
    const Part part{kind, 1, node, true, true};
    const render::MaterialId known = skin::material(making, part, named);
    if (known != kNotMine) return known;
    const bool scales = making.traits.isSpecies("cinderscale");
    const Tint tints[] = {{Name("skin"), scales ? making.traits.color("skin.scaleColor") : making.traits.color("skin.tone")}, {Name("light"), making.traits.color("skin.scaleBelly")}, {Name("horn"), making.traits.color("species.hornColor")}, {Name("teeth"), making.traits.color("eyes.toothColor")}, {Name("tongue"), making.traits.isSpecies("cinderscale") || making.traits.isSpecies("fenhorn") ? making.traits.color("eyes.tongueColor") : 0xB85A5E}, {Name("gums"), 0xB0565A}};
    return making.library.materialFor(named, making.luck, tints);
}

} // namespace nt::packs::models::face
