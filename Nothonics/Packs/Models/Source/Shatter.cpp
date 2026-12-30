#include "Shatter.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::models {

namespace {

constexpr f32 kGap = 0.012f; // parts this near to each other hold together
constexpr f32 kLifts = 1.36f; // radians that a lid goes up: not quite upright, so that it stays there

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

// What lies on the water or the straw: smaller than it, over it, and with its foot on its upper half. Staves and hoops
// are around it, and lids are wider.
void findResting(const geometry::Fracture& broken, BreakableShape& out) {
    const auto on = [](const Aabb& box, Vec3 middle, const Aabb& bed) {
        if (bed.min.x > bed.max.x) return false; // (there is none)
        const Vec3 size = box.max - box.min, wide = (bed.max - bed.min) * 0.7f;
        return box.min.y >= bed.center().y && box.min.y <= bed.max.y + kGap && middle.x > bed.min.x && middle.x < bed.max.x && middle.z > bed.min.z && middle.z < bed.max.z && size.x <= wide.x && size.z <= wide.z;
    };
    for (u32 i = 0; i < broken.pieces.size(); ++i) {
        Aabb box = broken.pieces[i].mesh.bounds();
        box.min += broken.pieces[i].center, box.max += broken.pieces[i].center;
        if (on(box, box.center(), out.liquid) || on(box, box.center(), out.straw)) out.rests.push(i);
    }
}

} // namespace

Filling fillingOf(StringView node, Span<const StringView> materials) {
    if (node.startsWith("liquid") || node.startsWith("water")) return Filling::Liquid;
    if (node.startsWith("straw") || node.startsWith("hay")) return Filling::Straw;
    for (const StringView material : materials) {
        const usize slot = material.find("@");
        const StringView base = slot == StringView::kNotFound ? material : material.substr(0, static_cast<u32>(slot));
        if (base != "Water" && base != "Works_Water") return Filling::None;
    }
    return materials.empty() ? Filling::None : Filling::Liquid;
}

bool shatter(const geometry::ModelData& data, const geometry::ModelData* shards, BreakableShape& out, String* error) {
    out.materials.clear();
    out.holds = false, out.liquid = out.straw = Aabb::empty(), out.rests.clear();
    geometry::Mesh whole, filling; // filling: seen with the whole, and no piece
    Array<geometry::Mesh> meshes;
    constexpr u32 kNone = 0xFFFFFFFFu;
    u32 lid = kNone, loot = kNone; // which of the pieces
    Mat4 lidAt = Mat4::identity();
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
            Array<StringView> made;
            for (const geometry::Submesh& s : mesh.submeshes) made.push(out.materials[s.material].view());
            if (const Filling fills = fillingOf(node.name.view(), made.span()); fills != Filling::None) {
                const Aabb box = mesh.bounds();
                Aabb& where = fills == Filling::Liquid ? out.liquid : out.straw;
                out.holds = true, where.expand(box.min), where.expand(box.max);
                if (!pieces) whole.append(mesh);
                else if (!shards) filling.append(mesh); // (with shards, the file of the whole has it)
                continue;
            }
            if (pieces && !shards && node.name.view() == "lid") lid = meshes.size(), lidAt = place;
            if (pieces && !shards && node.name.view() == "loot") loot = meshes.size();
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
    if (out.holds) findResting(broken, out);
    holdTogether(broken);
    whole.append(filling);
    if (!out.model.prepare(move(broken), move(whole))) return false;
    if (lid == kNone) return true;
    // With a lid: the same thing again with the lid up and nothing in it. The lid is shown alone, so that it can turn
    out.lidPiece = lid, out.lootPiece = loot;
    out.hinge = lidAt.transformPoint({}), out.axis = normalize(lidAt.transformPoint({1, 0, 0}) - out.hinge), out.lifts = kLifts;
    const Mat4 up = Transform{out.hinge, Quat::fromAxisAngle(out.axis, -kLifts), Vec3{1.0f}}.toMat4() * Mat4::translation(-out.hinge);
    geometry::Mesh raised = meshes[lid];
    raised.transform(up);
    Array<geometry::FracturePart> open;
    geometry::Mesh body;
    for (u32 i = 0; i < meshes.size(); ++i) {
        if (i == loot) continue;
        open.emplace().mesh = i == lid ? &raised : &meshes[i];
        if (i != lid) body.append(meshes[i]);
    }
    body.append(filling);
    out.lidShape = meshes[lid];
    out.lidShape.transform(Mat4::translation(-out.hinge));
    geometry::Fracture lifted;
    if (!geometry::assembleFracture(open.span(), {}, kGap, lifted)) {
        if (error) *error = "A part of it is not closed";
        return false;
    }
    holdTogether(lifted);
    return out.opens = out.open.prepare(move(lifted), move(body));
}

void BreakableShape::show(render::Scene* scene) {
    model.show(scene, {});
    if (!opens) return;
    open.show(scene, {});
    const geometry::Mesh alone = move(lidShape);
    lidShape = {};
    if (scene) lid = scene->addMesh(alone, "Lid");
}

} // namespace nt::packs::models
