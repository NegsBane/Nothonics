#include "FaceShape.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::models::face {

namespace {
// Averages of the triangles around each point. Points that were parted for the picture see one side only, before and after alike
Array<Vec3> normalsOf(const geometry::Mesh& mesh) {
    Array<Vec3> all;
    all.resize(mesh.positions.size());
    for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const u32 a = mesh.indices[t], b = mesh.indices[t + 1], c = mesh.indices[t + 2];
        const Vec3 n = cross(mesh.positions[b] - mesh.positions[a], mesh.positions[c] - mesh.positions[a]);
        all[a] = all[a] + n, all[b] = all[b] + n, all[c] = all[c] + n;
    }
    for (Vec3& n : all) n = normalize(n);
    return all;
}
// The light of a mesh follows its shape: each normal is turned as the triangles around it were
void turn(geometry::Mesh& mesh, const Array<Vec3>& before) {
    const Array<Vec3> after = normalsOf(mesh);
    for (u32 i = 0; i < mesh.normals.size(); ++i) {
        const Vec3 v = cross(before[i], after[i]);
        const f32 c = dot(before[i], after[i]);
        if (c < -0.5f) {
            mesh.normals[i] = after[i];
            continue;
        }
        const Vec3 n = mesh.normals[i];
        mesh.normals[i] = normalize(n * c + cross(v, n) + v * (dot(v, n) / (1.0f + c)));
    }
}

// Halves the edges that are too long for what is to be seen there. Neighbors share an edge, so nothing opens
void refine(geometry::Mesh& mesh, const Shaper& shaper) {
    struct Edge {
        u32 a, b, middle;
    };
    for (u32 round = 0; round < 3; ++round) {
        Array<Edge> edges;
        const auto add = [&](u32 a, u32 b) {
            const Vec3 p = mesh.positions[a], q = mesh.positions[b];
            const f32 fine = shaper.needs((p + q) * 0.5f);
            if (fine > 0.0f && distanceSquared(p, q) > fine * fine * 2.2f) edges.push(Edge{min(a, b), max(a, b), 0});
        };
        for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) add(mesh.indices[t], mesh.indices[t + 1]), add(mesh.indices[t + 1], mesh.indices[t + 2]), add(mesh.indices[t + 2], mesh.indices[t]);
        if (edges.empty()) return;
        const auto less = [](const Edge& x, const Edge& y) { return x.a != y.a ? x.a < y.a : x.b < y.b; };
        sort(edges.span(), less);
        u32 kept = 0;
        for (u32 i = 0; i < edges.size(); ++i) {
            if (kept && edges[kept - 1].a == edges[i].a && edges[kept - 1].b == edges[i].b) continue;
            Edge edge = edges[i];
            const geometry::Mesh& from = mesh;
            edge.middle = mesh.positions.size();
            const Vec3 p = (from.positions[edge.a] + from.positions[edge.b]) * 0.5f, n = from.normals.empty() ? Vec3{} : normalize(from.normals[edge.a] + from.normals[edge.b]);
            // On the arc between them, not on the straight line: the skin stays round
            const f32 sink = from.normals.empty() ? 0.0f : dot(from.positions[edge.b] - from.positions[edge.a], from.normals[edge.a] - from.normals[edge.b]) * 0.125f;
            mesh.positions.push(p + n * clamp(-sink, -0.0012f, 0.0012f));
            if (!mesh.normals.empty()) mesh.normals.push(n);
            if (!mesh.uvs.empty()) mesh.uvs.push((mesh.uvs[edge.a] + mesh.uvs[edge.b]) * 0.5f);
            if (!mesh.uvs2.empty()) mesh.uvs2.push((mesh.uvs2[edge.a] + mesh.uvs2[edge.b]) * 0.5f);
            if (!mesh.colors.empty()) mesh.colors.push((mesh.colors[edge.a] + mesh.colors[edge.b]) * 0.5f);
            if (!mesh.tangents.empty()) mesh.tangents.push(mesh.tangents[edge.a]);
            if (!mesh.joints.empty()) mesh.joints.push(mesh.joints[edge.a]);
            if (!mesh.weights.empty()) mesh.weights.push(mesh.weights[edge.a]);
            edges[kept++] = edge;
        }
        edges.resize(kept);
        const auto middleOf = [&](u32 a, u32 b) {
            const Edge wanted{min(a, b), max(a, b), 0};
            u32 low = 0, high = edges.size();
            while (low < high) {
                const u32 at = (low + high) / 2;
                if (less(edges[at], wanted)) low = at + 1;
                else high = at;
            }
            return low < edges.size() && edges[low].a == wanted.a && edges[low].b == wanted.b ? edges[low].middle : 0u;
        };
        Array<u32> indices;
        Array<geometry::Submesh> submeshes = mesh.resolvedSubmeshes();
        for (geometry::Submesh& part : submeshes) {
            const u32 first = indices.size();
            for (u32 t = part.firstIndex; t + 2 < part.firstIndex + part.indexCount; t += 3) {
                u32 v[3] = {mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2]};
                u32 m[3] = {middleOf(v[0], v[1]), middleOf(v[1], v[2]), middleOf(v[2], v[0])};
                const u32 cuts = (m[0] != 0) + (m[1] != 0) + (m[2] != 0);
                const auto put = [&](u32 a, u32 b, u32 c) { indices.pushAll(a, b, c); };
                // Turned so that the first edge is cut, and with two cuts the last one is not
                while (cuts && cuts < 3 && (!m[0] || (cuts == 2 && m[2]))) {
                    const u32 v0 = v[0], m0 = m[0];
                    v[0] = v[1], v[1] = v[2], v[2] = v0, m[0] = m[1], m[1] = m[2], m[2] = m0;
                }
                if (cuts == 0) put(v[0], v[1], v[2]);
                else if (cuts == 1) put(v[0], m[0], v[2]), put(m[0], v[1], v[2]);
                else if (cuts == 2) put(m[0], v[1], m[1]), put(v[0], m[0], m[1]), put(v[0], m[1], v[2]);
                else put(v[0], m[0], m[2]), put(m[0], v[1], m[1]), put(m[2], m[1], v[2]), put(m[0], m[1], m[2]);
            }
            part.firstIndex = first, part.indexCount = indices.size() - first;
        }
        mesh.indices = move(indices), mesh.submeshes = move(submeshes);
    }
}

bool isFacePart(const Part& part) {
    return part.kind.startsWith("Head") || part.kind.startsWith("Ears") || part.kind.startsWith("Beard") || part.kind.startsWith("Mustache") || part.kind.startsWith("Goatee") || part.kind.startsWith("Tusks") || part.kind.startsWith("Fangs") || part.kind.empty();
}
} // namespace

void choose(const custom::Traits& traits, const characters::FolkLook&, u32, Outfit& outfit) {
    u32 version = 1;
    const String head = headName(traits, version);
    outfit.exactly(head.cStr(), version); // ears are made by the program: FaceEars.cpp
}

bool shown(const Making& making, const Part& part) {
    if (part.kind.startsWith("Head") && part.node == "Mouth") return Shaper(making.traits, making.made).open() > 0.0009f;
    return true;
}

void apply(const Making& making, const Part& part, geometry::Mesh& mesh) {
    if (!part.head && !part.body) {
        bool near = false; // a collar, a hood that lies on the shoulders
        for (const Vec3 p : mesh.positions) near |= p.y > 1.535f;
        if (!near) return;
    }
    if (part.body && !part.head) return;
    const Shaper shaper(making.traits, making.made);
    const bool head = part.kind.startsWith("Head"), all = part.head && isFacePart(part);
    if (head && part.node.startsWith("Eyes")) {
        for (Vec3& p : mesh.positions) p = shaper.moveEye(p);
        return;
    }
    if (head && part.node == "Head") refine(mesh, shaper);
    const Array<Vec3> before = all ? normalsOf(mesh) : Array<Vec3>();
    if (head && !mesh.colors.empty()) { // these say which lip they belong to (People_OwnHeads.py), and are dark inside a closed mouth
        const f32 open = smoothstep(0.0f, 0.004f, shaper.open());
        for (u32 i = 0; i < mesh.positions.size(); ++i) {
            Vec4& c = mesh.colors[i];
            const i32 lip = c.w > 0.9f ? 0 : c.w > 0.62f ? 1 : -1;
            if (const f32 dark = shaper.shade(mesh.positions[i]); dark > 0.0f) c = {c.x * (1.0f - 0.74f * dark), c.y * (1.0f - 0.80f * dark), c.z * (1.0f - 0.80f * dark), c.w};
            mesh.positions[i] = shaper.move(mesh.positions[i], true, lip);
            if (lip && part.node == "Head") c = lerp(c, Vec4{0.85f, 0.85f, 0.85f, 1.0f}, open);
            c.w = 1.0f;
        }
    } else for (Vec3& p : mesh.positions) p = shaper.move(p, all);
    if (all) turn(mesh, before);
}

Face shapedFace(const Making& making) {
    const Shaper shaper(making.traits, making.made);
    Face face = shaper.shaped();
    return face;
}

Vec3 moved(const Making& making, Vec3 at, bool all) { return Shaper(making.traits, making.made).move(at, all); }

} // namespace nt::packs::models::face
