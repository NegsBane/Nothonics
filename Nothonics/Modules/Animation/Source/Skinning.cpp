#include <Nothonics/Animation/Skinning.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

void skinLinear(const geometry::Mesh& mesh, Span<const Mat4> joints, const SkinnedVertices& out) {
    for (u32 v = 0; v < mesh.vertexCount(); ++v) {
        const f32 total = mesh.weights[v].x + mesh.weights[v].y + mesh.weights[v].z + mesh.weights[v].w;
        const Vec4 w = total > 0.0f ? mesh.weights[v] / total : Vec4{1, 0, 0, 0};
        Mat4 m;
        for (Vec4& c : m.columns) c = Vec4{};
        for (u32 k = 0; k < 4; ++k) {
            if (w[k] == 0.0f) continue;
            const Mat4& j = joints[mesh.joints[v].index[k]];
            for (u32 c = 0; c < 4; ++c) m.columns[c] = m.columns[c] + j.columns[c] * w[k];
        }
        out.positions[v] = (m * Vec4{mesh.positions[v], 1.0f}).xyz();
        if (!out.normals.empty() && !mesh.normals.empty()) out.normals[v] = normalize((m * Vec4{mesh.normals[v], 0.0f}).xyz());
        if (!out.tangents.empty() && !mesh.tangents.empty()) out.tangents[v] = Vec4{normalize((m * Vec4{mesh.tangents[v].xyz(), 0.0f}).xyz()), mesh.tangents[v].w};
    }
}

void skinDualQuat(const geometry::Mesh& mesh, Span<const DualQuat> joints, const SkinnedVertices& out) {
    for (u32 v = 0; v < mesh.vertexCount(); ++v) {
        DualQuat used[4];
        f32 weights[4];
        f32 total = 0.0f;
        for (u32 k = 0; k < 4; ++k) {
            used[k] = joints[mesh.joints[v].index[k]];
            weights[k] = mesh.weights[v][k];
            total += weights[k];
        }
        if (total <= 0.0f) weights[0] = 1.0f;
        const DualQuat d = blend(used, weights, 4);
        out.positions[v] = d.transformPoint(mesh.positions[v]);
        if (!out.normals.empty() && !mesh.normals.empty()) out.normals[v] = d.transformVector(mesh.normals[v]);
        if (!out.tangents.empty() && !mesh.tangents.empty()) out.tangents[v] = Vec4{d.transformVector(mesh.tangents[v].xyz()), mesh.tangents[v].w};
    }
}

void applyMorphs(const geometry::MeshMorphs& morphs, Span<const f32> weights, Span<Vec3> positions, Span<Vec3> normals) {
    bool turned = false;
    for (u32 s = 0; s < morphs.shapes.size() && s < weights.size(); ++s) {
        const geometry::MorphShape& shape = morphs.shapes[s];
        const f32 w = weights[s];
        if (w == 0.0f) continue;
        for (u32 v = 0; v < shape.positions.size(); ++v) positions[v] += shape.positions[v] * w;
        if (normals.empty() || shape.normals.empty()) continue;
        turned = true;
        for (u32 v = 0; v < shape.normals.size(); ++v) normals[v] += shape.normals[v] * w;
    }
    for (u32 v = 0; turned && v < normals.size(); ++v) normals[v] = normalize(normals[v]);
}

} // namespace nt::animation
