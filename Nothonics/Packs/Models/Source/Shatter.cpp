#include "Shatter.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::models {

namespace {

constexpr f32 kGap = 0.012f; // parts this near to each other hold together

u32 rootOf(Array<u32>& parent, u32 i) {
    while (parent[i] != i) i = parent[i] = parent[parent[i]];
    return i;
}

// What only lies there, apples in a crate or gold in a chest, hangs on whatever is next to it until the thing breaks.
void holdTogether(geometry::Fracture& broken) {
    const u32 count = broken.pieces.size();
    Array<u32> parent;
    for (u32 i = 0; i < count; ++i) parent.push(i);
    for (const geometry::FractureBond& bond : broken.bonds) parent[rootOf(parent, bond.a)] = rootOf(parent, bond.b);
    Array<Aabb> boxes;
    for (const geometry::FracturePiece& piece : broken.pieces) {
        Aabb box = piece.mesh.bounds();
        box.min += piece.center, box.max += piece.center;
        boxes.push(box);
    }
    for (;;) {
        u32 a = 0, b = 0;
        f32 nearest = 1e30f;
        for (u32 i = 0; i < count; ++i) {
            for (u32 j = i + 1; j < count; ++j) {
                if (rootOf(parent, i) == rootOf(parent, j)) continue;
                const Vec3 apart = max(max(boxes[i].min - boxes[j].max, boxes[j].min - boxes[i].max), Vec3{0.0f});
                const f32 far = length(apart) + 0.01f * distance(broken.pieces[i].center, broken.pieces[j].center);
                if (far < nearest) nearest = far, a = i, b = j;
            }
        }
        if (nearest > 1e29f) return;
        geometry::FractureBond bond;
        bond.a = a, bond.b = b;
        bond.center = (max(boxes[a].min, boxes[b].min) + min(boxes[a].max, boxes[b].max)) * 0.5f;
        const Vec3 way = broken.pieces[b].center - broken.pieces[a].center;
        bond.normal = length(way) > 1e-5f ? normalize(way) : Vec3{0, 1, 0};
        bond.area = 4e-4f;
        broken.bonds.push(bond);
        parent[rootOf(parent, a)] = rootOf(parent, b);
    }
}

} // namespace

bool shatter(const geometry::ModelData& data, const geometry::ModelData* shards, BreakableShape& out, String* error) {
    out.materials.clear();
    geometry::Mesh whole;
    Array<geometry::Mesh> meshes;
    const auto take = [&](const geometry::ModelData& from, bool pieces) {
        // Both files have their own list of materials
        Array<u32> number;
        for (const geometry::MaterialInfo& material : from.materials) {
            u32 known = 0;
            while (known < out.materials.size() && !(out.materials[known] == material.name)) ++known;
            if (known == out.materials.size()) out.materials.push(material.name);
            number.push(known);
        }
        for (u32 n = 0; n < from.nodes.size(); ++n) {
            const geometry::NodeInfo& node = from.nodes[n];
            const Mat4 place = from.worldMatrix(static_cast<i32>(n));
            if (node.mesh < 0) {
                if (node.name.view().startsWith("fire")) out.fires.push(place.columns[3].xyz());
                continue;
            }
            geometry::Mesh mesh = from.meshes[static_cast<u32>(node.mesh)];
            mesh.submeshes = mesh.resolvedSubmeshes();
            for (geometry::Submesh& s : mesh.submeshes) s.material = s.material < number.size() ? number[s.material] : 0;
            mesh.transform(place);
            if (pieces) meshes.push(move(mesh));
            else whole.append(mesh);
        }
    };
    if (shards) take(data, false);
    take(shards ? *shards : data, true);
    Array<geometry::FracturePart> parts;
    for (const geometry::Mesh& mesh : meshes) {
        geometry::FracturePart& part = parts.emplace();
        part.mesh = &mesh;
    }
    geometry::Fracture broken;
    if (parts.empty() || !geometry::assembleFracture(parts.span(), {}, kGap, broken, shards ? nullptr : &whole)) {
        if (error) *error = parts.empty() ? "It has no meshes" : "A part of it is not closed";
        return false;
    }
    holdTogether(broken);
    return out.model.prepare(move(broken), move(whole));
}

} // namespace nt::packs::models
