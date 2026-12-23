#include <Nothonics/Characters/Figure.h>

#include <Nothonics/Core/Number.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using geometry::Mesh;
using geometry::ModelData;

namespace {

// The bones: from the joint, in its space, and how thick the body is there.
struct Bone {
    u32 joint;
    Vec3 end;
    f32 radius;
};
constexpr Bone kBones[] = {
    {kHips, {0, 0.1f, 0}, 0.14f}, {kSpine, {0, 0.17f, 0}, 0.14f}, {kChest, {0, 0.2f, 0}, 0.16f}, {kNeck, {0, 0.08f, 0}, 0.06f}, {kHead, {0, 0.2f, 0}, 0.075f},
    {kShoulderL, {0, -0.285f, 0}, 0.052f}, {kElbowL, {0, -0.255f, 0}, 0.042f}, {kWristL, {0, -0.12f, 0}, 0.034f},
    {kShoulderR, {0, -0.285f, 0}, 0.052f}, {kElbowR, {0, -0.255f, 0}, 0.042f}, {kWristR, {0, -0.12f, 0}, 0.034f},
    {kThighL, {0, -0.42f, 0}, 0.082f}, {kKneeL, {0, -0.415f, 0}, 0.052f}, {kAnkleL, {0, -0.05f, -0.08f}, 0.05f},
    {kThighR, {0, -0.42f, 0}, 0.082f}, {kKneeR, {0, -0.415f, 0}, 0.052f}, {kAnkleR, {0, -0.05f, -0.08f}, 0.05f},
};

StringView trimmed(StringView text) {
    usize from = 0, to = text.size();
    while (from < to && (text[from] == ' ' || text[from] == '\t' || text[from] == '\r')) ++from;
    while (to > from && (text[to - 1] == ' ' || text[to - 1] == '\t' || text[to - 1] == '\r')) --to;
    return {text.data() + from, to - from};
}
// Up to one of the separators, which is taken away too
StringView next(StringView& rest, StringView separators) {
    usize end = 0;
    const auto separates = [&](char c) {
        for (usize i = 0; i < separators.size(); ++i) {
            if (separators[i] == c) return true;
        }
        return false;
    };
    while (end < rest.size() && !separates(rest[end])) ++end;
    const StringView word(rest.data(), end);
    rest = end < rest.size() ? StringView(rest.data() + end + 1, rest.size() - end - 1) : StringView();
    return word;
}

bool failed(String* error, String what) {
    if (error) *error = move(what);
    return false;
}

void weighSkirt(Vec3 at, geometry::JointIndices& indices, Vec4& weights) {
    // Below the hips the legs take over, each on its side, and the cloth between them goes with both
    const f32 low = smoothstep(0.98f, 0.55f, at.y) * 0.8f, right = smoothstep(-0.13f, 0.13f, at.x);
    indices.index[0] = kHips, indices.index[1] = kThighL, indices.index[2] = kThighR, indices.index[3] = 0;
    weights = {1.0f - low, low * (1.0f - right), low * right, 0.0f};
}

// Texture coordinates around a line: u along the way around, v along the line. Vertices are doubled where the ends meet.
void wrapAround(Mesh& mesh, const Mat4& toBone, Vec3 along, bool once) {
    const Vec3 up = normalize(along), side = normalize(abs(up.x) < 0.9f ? cross(up, Vec3{1, 0, 0}) : cross(up, Vec3{0, 0, 1})), front = cross(side, up);
    const u32 count = mesh.positions.size();
    f32 radius = 0.0f;
    Array<f32> angles;
    for (const Vec3 p : mesh.positions) {
        const Vec3 q = toBone.transformPoint(p);
        const f32 x = dot(q, side), z = dot(q, front);
        // The seam is where the angle is 0 or 1: at the back
        angles.push(once ? atan2(-p.x, -p.z) / kTwoPi + 0.5f : atan2(x, z) / kTwoPi + 0.5f);
        radius += sqrt(x * x + z * z) / static_cast<f32>(max(count, 1u));
    }
    // Textures that repeat every 20, 10 or 5 cm have no seam
    const f32 around = once ? 1.0f : max(floor(kTwoPi * radius / 0.2f + 0.5f), 1.0f) * 0.2f;
    mesh.uvs.resize(count);
    for (u32 i = 0; i < count; ++i) {
        const f32 v = once ? (mesh.positions[i].y - 1.48f) / 0.4f : dot(toBone.transformPoint(mesh.positions[i]), up);
        mesh.uvs[i] = {angles[i] * around, once ? 1.0f - v : -v};
    }
    Array<u32> twin; // of a vertex, one whole round farther
    twin.resize(count);
    for (u32& t : twin) t = 0xFFFFFFFFu;
    for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
        f32 low = 1e9f, high = -1e9f;
        for (u32 k = 0; k < 3; ++k) low = min(low, mesh.uvs[mesh.indices[t + k]].x), high = max(high, mesh.uvs[mesh.indices[t + k]].x);
        if (high - low < 0.5f * around) continue;
        for (u32 k = 0; k < 3; ++k) {
            const u32 v = mesh.indices[t + k];
            if (mesh.uvs[v].x > 0.5f * around) continue;
            if (twin[v] == 0xFFFFFFFFu) {
                twin[v] = mesh.copyVertex(mesh, v);
                mesh.uvs[twin[v]].x += around;
            }
            mesh.indices[t + k] = twin[v];
        }
    }
}

// From the side that each triangle looks to
void layOn(Mesh& mesh) {
    const u32 count = mesh.positions.size();
    mesh.uvs.resize(count);
    Array<u32> copies; // by vertex and side
    copies.resize(count * 3);
    for (u32& c : copies) c = 0xFFFFFFFFu;
    Array<bool> taken;
    taken.resize(count);
    for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const Vec3 a = mesh.positions[mesh.indices[t]], n = cross(mesh.positions[mesh.indices[t + 1]] - a, mesh.positions[mesh.indices[t + 2]] - a);
        const u32 side = abs(n.x) > abs(n.y) && abs(n.x) > abs(n.z) ? 0 : abs(n.y) > abs(n.z) ? 1 : 2;
        for (u32 k = 0; k < 3; ++k) {
            const u32 v = mesh.indices[t + k];
            u32& copy = copies[v * 3 + side];
            if (copy == 0xFFFFFFFFu) {
                copy = taken[v] ? mesh.copyVertex(mesh, v) : v;
                taken[v] = true;
                const Vec3 p = mesh.positions[v];
                mesh.uvs[copy] = side == 0 ? Vec2{p.z, p.y} : side == 1 ? Vec2{p.x, p.z} : Vec2{p.x, p.y};
            }
            mesh.indices[t + k] = copy;
        }
    }
}

} // namespace

void weighHuman(Span<const Mat4> inverseBind, Vec3 at, u32 joints, geometry::JointIndices& indices, Vec4& weights) {
    if (joints == 0) joints = 0xFFFFFFFFu;
    // Each bone holds what is near it, compared with how thick the body is there.
    f32 best[4] = {};
    u16 which[4] = {};
    for (const Bone& bone : kBones) {
        if (!(joints & 1u << bone.joint)) continue;
        const Vec3 q = inverseBind[bone.joint].transformPoint(at);
        const f32 t = saturate(dot(q, bone.end) / lengthSquared(bone.end)), d = length(q - bone.end * t) / bone.radius;
        const f32 d2 = d * d, d4 = d2 * d2;
        f32 w = 1.0f / (0.05f + d4 * d4);
        if (bone.joint >= kThighL) w *= smoothstep(-0.02f, 0.02f, bone.joint >= kThighR ? at.x : -at.x);
        else if (bone.joint >= kShoulderL) w *= smoothstep(0.05f, 0.12f, bone.joint >= kShoulderR ? at.x : -at.x);
        for (u32 i = 0; i < 4; ++i) {
            if (w <= best[i]) continue;
            for (u32 j = 3; j > i; --j) best[j] = best[j - 1], which[j] = which[j - 1];
            best[i] = w, which[i] = static_cast<u16>(bone.joint);
            break;
        }
    }
    const f32 sum = best[0] + best[1] + best[2] + best[3];
    for (u32 i = 0; i < 4; ++i) indices.index[i] = which[i];
    if (sum > 0.0f) return void(weights = Vec4{best[0], best[1], best[2], best[3]} / sum);
    // Beyond all that may hold it: the first one does
    u32 only = 0;
    while (only + 1 < kJointCount && !(joints & 1u << only)) ++only;
    indices.index[0] = static_cast<u16>(only), weights = {1, 0, 0, 0};
}

bool parseFigureParts(StringView text, Array<FigurePart>& out, String* error) {
    const animation::Skeleton skeleton = makeHumanSkeleton();
    out.clear();
    u32 number = 0;
    while (!text.empty()) {
        StringView line = next(text, "\n");
        ++number;
        line = trimmed(next(line, "#"));
        if (line.empty()) continue;
        FigurePart part;
        part.name = next(line, " \t");
        line = trimmed(line);
        const StringView kind = next(line, " \t");
        if (kind == "limb") part.kind = FigurePart::Kind::Limb;
        else if (kind == "skirt") part.kind = FigurePart::Kind::Skirt;
        else if (kind == "piece") part.kind = FigurePart::Kind::Piece;
        else if (kind == "plain") part.kind = FigurePart::Kind::Plain;
        else if (kind == "head") part.kind = FigurePart::Kind::Head;
        else return failed(error, String::format("line %u: limb, skirt, piece, plain or head must come after the name", number));
        line = trimmed(line);
        StringView joints = next(line, " \t");
        while (!joints.empty()) {
            const StringView joint = next(joints, ",");
            const u32 index = skeleton.find(Name(joint));
            if (index == animation::kNoJoint) return failed(error, String::format("line %u: there is no joint '%.*s'", number, static_cast<int>(joint.size()), joint.data()));
            part.joints |= 1u << index;
        }
        line = trimmed(line);
        if (!line.empty() && (!parseF32(line, part.coarse) || !(part.coarse > 0.0f))) return failed(error, String::format("line %u: after the joints there can only be a number", number));
        out.push(part);
    }
    return true;
}

const FigurePart* findFigurePart(Span<const FigurePart> parts, StringView name) {
    for (const FigurePart& each : parts) {
        if (name.startsWith(each.name)) return &each;
    }
    return nullptr;
}

bool bindFigure(const ModelData& model, Span<const FigurePart> parts, ModelData& out, String* error) {
    const animation::Skeleton skeleton = makeHumanSkeleton();
    out = {};
    Mesh whole;
    for (u32 n = 0; n < model.nodes.size(); ++n) {
        const geometry::NodeInfo& node = model.nodes[n];
        if (node.mesh < 0) continue;
        const FigurePart* const part = findFigurePart(parts, node.name);
        if (!part) return failed(error, String::format("nothing says what moves the part '%s'", node.name.cStr()));
        Mesh mesh = model.meshes[static_cast<u32>(node.mesh)];
        if (mesh.positions.empty()) continue;
        mesh.transform(model.worldMatrix(static_cast<i32>(n)));
        if (mesh.normals.empty()) geometry::generateNormals(mesh, 0.7f);
        mesh.tangents.clear(), mesh.uvs2.clear(), mesh.colors.clear();
        // Which bone holds most of it: the texture goes around that one
        f32 much[kJointCount] = {};
        mesh.joints.clear(), mesh.weights.clear();
        for (const Vec3 p : mesh.positions) {
            geometry::JointIndices joints;
            Vec4 weights;
            if (part->kind == FigurePart::Kind::Skirt) weighSkirt(p, joints, weights);
            else weighHuman(skeleton.inverseBind.span(), p, part->joints, joints, weights);
            mesh.joints.push(joints), mesh.weights.push(weights);
            for (u32 k = 0; k < 4; ++k) much[joints.index[k]] += weights[k];
        }
        if (mesh.uvs.empty()) {
            u32 most = 0;
            for (u32 i = 1; i < kJointCount; ++i) most = much[i] > much[most] ? i : most;
            if (part->kind == FigurePart::Kind::Plain) mesh.uvs.resize(mesh.positions.size());
            else if (part->kind == FigurePart::Kind::Piece) layOn(mesh);
            else if (part->kind == FigurePart::Kind::Head) wrapAround(mesh, skeleton.inverseBind[kHead], {0, 1, 0}, true);
            else wrapAround(mesh, skeleton.inverseBind[part->kind == FigurePart::Kind::Skirt ? kHips : most], {0, 1, 0}, false);
        }
        mesh.submeshes.clear();
        mesh.submeshes.push(geometry::Submesh{0, mesh.indices.size(), 0});
        const Array<geometry::Submesh> source = model.meshes[static_cast<u32>(node.mesh)].resolvedSubmeshes();
        geometry::MaterialInfo material;
        if (!source.empty() && source[0].material < model.materials.size()) material = model.materials[source[0].material];
        material.name = node.name;
        mesh.submeshes[0].material = out.materials.size();
        out.materials.push(move(material));
        whole.append(mesh);
    }
    if (whole.positions.empty()) return failed(error, "there is nothing in the model");
    // The joints as nodes in their rest pose, and the mesh beside them
    geometry::SkinInfo skin;
    skin.name = "human", skin.skeleton = 0;
    for (u32 i = 0; i < kJointCount; ++i) {
        geometry::NodeInfo& node = out.nodes.emplace();
        node.name = String(skeleton.names[i].view());
        node.parent = skeleton.parents[i];
        node.local = skeleton.rest[i].toMat4();
        if (node.parent >= 0) out.nodes[static_cast<u32>(node.parent)].children.push(static_cast<i32>(i));
        else out.roots.push(static_cast<i32>(i));
        skin.joints.push(static_cast<i32>(i));
        skin.inverseBindMatrices.push(skeleton.inverseBind[i]);
    }
    geometry::NodeInfo& figure = out.nodes.emplace();
    figure.name = "figure", figure.mesh = 0, figure.skin = 0;
    out.roots.push(static_cast<i32>(out.nodes.size() - 1));
    out.skins.push(move(skin));
    out.meshes.push(move(whole));
    String problem;
    if (!out.meshes[0].validate(&problem)) return failed(error, move(problem));
    return true;
}

} // namespace nt::characters
