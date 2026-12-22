#include <Nothonics/Animation/Import.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

namespace {

// The nodes that make up the skeleton, parents first: the skin's joints and any nodes between them.
bool skeletonNodes(const geometry::ModelData& model, i32 skin, Array<u32>& nodes) {
    const u32 count = model.nodes.size();
    Array<u8> used;
    used.resize(count);
    if (skin < 0) {
        for (u8& u : used) u = 1;
    } else {
        if (static_cast<u32>(skin) >= model.skins.size()) return false;
        const geometry::SkinInfo& info = model.skins[static_cast<u32>(skin)];
        for (const i32 j : info.joints) {
            if (j < 0 || static_cast<u32>(j) >= count) return false;
            used[static_cast<u32>(j)] = 1;
        }
        for (const i32 j : info.joints) {
            // Up to the next joint, if there is one.
            i32 above = model.nodes[static_cast<u32>(j)].parent;
            u32 steps = 0;
            while (above >= 0 && !used[static_cast<u32>(above)] && steps++ < count) above = model.nodes[static_cast<u32>(above)].parent;
            if (above < 0 || steps >= count) continue;
            for (i32 n = model.nodes[static_cast<u32>(j)].parent; n != above; n = model.nodes[static_cast<u32>(n)].parent) used[static_cast<u32>(n)] = 1;
        }
    }
    // Depth first from the roots, so that parents come before their children.
    Array<u32> stack;
    for (u32 i = count; i-- > 0;) {
        if (model.nodes[i].parent < 0) stack.push(i);
    }
    u32 visited = 0;
    while (!stack.empty()) {
        const u32 n = stack.back();
        stack.pop();
        if (++visited > count) return false; // a cycle
        if (used[n]) nodes.push(n);
        const Array<i32>& children = model.nodes[n].children;
        for (u32 c = children.size(); c-- > 0;) {
            if (children[c] >= 0 && static_cast<u32>(children[c]) < count) stack.push(static_cast<u32>(children[c]));
        }
    }
    return !nodes.empty();
}

} // namespace

bool importSkeleton(const geometry::ModelData& model, i32 skin, Skeleton& out, Array<u32>* jointOfSkin) {
    out = Skeleton{};
    Array<u32> nodes;
    if (!skeletonNodes(model, skin, nodes)) return false;
    Array<u32> jointOfNode;
    jointOfNode.resize(model.nodes.size());
    for (u32& j : jointOfNode) j = kNoJoint;
    for (const u32 n : nodes) {
        const geometry::NodeInfo& node = model.nodes[n];
        const u32 parent = node.parent >= 0 ? jointOfNode[static_cast<u32>(node.parent)] : kNoJoint;
        Mat4 local = node.local;
        // What lies above the first joint goes into it: poses stay in the scene's space.
        if (parent == kNoJoint && node.parent >= 0) local = model.worldMatrix(node.parent) * local;
        jointOfNode[n] = out.addJoint(Name(node.name.view()), parent == kNoJoint ? -1 : static_cast<i32>(parent), Transform::fromMat4(local));
    }
    if (jointOfSkin) *jointOfSkin = skin < 0 ? move(jointOfNode) : Array<u32>();
    if (skin < 0) return true;
    const geometry::SkinInfo& info = model.skins[static_cast<u32>(skin)];
    for (u32 j = 0; j < info.joints.size(); ++j) {
        const u32 joint = jointOfNode[static_cast<u32>(info.joints[j])];
        if (j < info.inverseBindMatrices.size()) out.inverseBind[joint] = info.inverseBindMatrices[j];
        if (jointOfSkin) jointOfSkin->push(joint);
    }
    return true;
}

void remapJoints(geometry::Mesh& mesh, Span<const u32> jointOfSkin) {
    for (geometry::JointIndices& j : mesh.joints) {
        for (u16& index : j.index) index = index < jointOfSkin.size() ? static_cast<u16>(jointOfSkin[index]) : static_cast<u16>(0);
    }
}

bool importClip(const geometry::ModelData& model, u32 animation, i32 skin, const Skeleton& skeleton, KeyframeClip& out, i32 morphNode) {
    out = KeyframeClip{};
    Array<u32> nodes;
    if (animation >= model.animations.size() || !skeletonNodes(model, skin, nodes) || nodes.size() != skeleton.jointCount()) return false;
    Array<u32> jointOfNode;
    jointOfNode.resize(model.nodes.size());
    for (u32& j : jointOfNode) j = kNoJoint;
    for (u32 j = 0; j < nodes.size(); ++j) jointOfNode[nodes[j]] = j;
    const geometry::AnimationInfo& info = model.animations[animation];
    out.name = info.name;
    out.joints.resize(skeleton.jointCount());
    using Path = geometry::AnimationChannel::Path;
    for (const geometry::AnimationChannel& c : info.channels) {
        const Interpolation interpolation = c.interpolation == geometry::AnimationChannel::Interpolation::Step    ? Interpolation::Step
                                            : c.interpolation == geometry::AnimationChannel::Interpolation::Cubic ? Interpolation::Cubic
                                                                                                                  : Interpolation::Linear;
        const u32 perKey = interpolation == Interpolation::Cubic ? 3 : 1, count = c.times.size() * perKey;
        if (c.path == Path::Weights) {
            if (morphNode < 0) morphNode = c.node;
            if (c.node != morphNode || count == 0) continue;
            const u32 targets = c.values.size() / count;
            out.morphs.resize(targets);
            for (u32 m = 0; m < targets; ++m) {
                Track<f32>& track = out.morphs[m];
                track.interpolation = interpolation;
                track.times = c.times;
                // Cubic: all in-tangents of a key, then all values, then all out-tangents.
                for (u32 k = 0; k < count; ++k) track.values.push(c.values[k * targets + m]);
            }
            continue;
        }
        const u32 joint = c.node >= 0 && static_cast<u32>(c.node) < jointOfNode.size() ? jointOfNode[static_cast<u32>(c.node)] : kNoJoint;
        if (joint == kNoJoint) continue;
        // The first joint also carries the nodes above the skeleton.
        const i32 above = model.nodes[static_cast<u32>(c.node)].parent;
        const bool top = skeleton.parents[joint] < 0 && above >= 0;
        const Transform outer = top ? Transform::fromMat4(model.worldMatrix(above)) : Transform{};
        JointTracks& tracks = out.joints[joint];
        if (c.path == Path::Rotation) {
            if (c.values.size() < count * 4) return false;
            tracks.rotation.interpolation = interpolation;
            tracks.rotation.times = c.times;
            for (u32 k = 0; k < count; ++k) tracks.rotation.values.push(outer.rotation * Quat{c.values[k * 4], c.values[k * 4 + 1], c.values[k * 4 + 2], c.values[k * 4 + 3]});
            continue;
        }
        if (c.values.size() < count * 3) return false;
        Track<Vec3>& track = c.path == Path::Translation ? tracks.translation : tracks.scale;
        track.interpolation = interpolation;
        track.times = c.times;
        for (u32 k = 0; k < count; ++k) {
            const Vec3 v{c.values[k * 3], c.values[k * 3 + 1], c.values[k * 3 + 2]};
            const bool tangent = perKey == 3 && k % 3 != 1;
            if (c.path == Path::Scale) track.values.push(v * outer.scale);
            else track.values.push(tangent ? outer.transformVector(v) : outer.transformPoint(v));
        }
    }
    out.updateDuration();
    return true;
}

} // namespace nt::animation
