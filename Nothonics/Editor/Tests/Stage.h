#pragma once

#include <Nothonics/Core/Log.h>
#include <Nothonics/Editor/Workspace.h>
#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

namespace nt::editor {

// A folder with some assets, and an engine without a GPU that shows a scene of it
struct TestFolder {
    String path;
    explicit TestFolder(const char* name) {
        String base;
        platform::knownFolderPath(platform::KnownFolder::Temp, base);
        path = platform::pathJoin(base, name);
        platform::deleteDirectory(path.cStr(), true); // of the last run
        platform::createDirectory(path.cStr(), false);
    }
    void write(StringView name, Span<const u8> data) {
        const String file = platform::pathJoin(path, name);
        platform::createDirectory(String(platform::pathParent(file)).cStr());
        platform::writeFile(file.cStr(), data.data(), data.size());
    }
    void write(StringView name, StringView text) { write(name, Span<const u8>(reinterpret_cast<const u8*>(text.data()), text.size())); }
    String read(StringView name) {
        String text;
        platform::readTextFile(platform::pathJoin(path, name).cStr(), text);
        return text;
    }
    // A cube of 2 meters, 4 meters above its origin
    void writeCrate(StringView name) {
        geometry::ModelData crate;
        crate.meshes.push(geometry::makeCube(Vec3{2.0f}).toMesh());
        geometry::NodeInfo& node = crate.nodes.emplace();
        node.mesh = 0;
        node.local = Mat4::translation({0, 4, 0});
        crate.roots.push(0);
        Array<u8> model;
        geometry::encodeModel(crate, model);
        write(name, model.span());
    }
    // An arm of 3 meters with 3 joints and two animations of a second: "Wave" and "Bow"
    void writeArm(StringView name) {
        geometry::ModelData arm;
        geometry::Mesh mesh = geometry::makeCylinder(0.25f, 3.0f, 24, 24).toMesh();
        for (Vec3& p : mesh.positions) {
            p.y += 1.5f;
            const f32 along = clamp(p.y, 0.0f, 2.999f);
            const u16 joint = static_cast<u16>(along);
            const f32 next = joint < 2 ? clamp((along - static_cast<f32>(joint) - 0.75f) * 2.0f, 0.0f, 0.5f) : 0.0f;
            geometry::JointIndices& joints = mesh.joints.emplace();
            joints.index[0] = joint;
            joints.index[1] = static_cast<u16>(joint < 2 ? joint + 1 : 2);
            mesh.weights.push({1.0f - next, next, 0, 0});
        }
        arm.meshes.push(move(mesh));
        geometry::SkinInfo& skin = arm.skins.emplace();
        for (i32 i = 0; i < 3; ++i) {
            geometry::NodeInfo& node = arm.nodes.emplace();
            node.name = String::format("Bone%d", i);
            node.parent = i - 1;
            node.local = Mat4::translation({0, i ? 1.0f : 0.0f, 0});
            if (i) arm.nodes[static_cast<u32>(i) - 1].children.push(i);
            skin.joints.push(i);
            skin.inverseBindMatrices.push(Mat4::translation({0, -static_cast<f32>(i), 0}));
        }
        geometry::NodeInfo& body = arm.nodes.emplace();
        body.name = "Body";
        body.mesh = body.skin = 0;
        arm.roots.push(0);
        arm.roots.push(3);
        const char* const names[] = {"Wave", "Bow"};
        for (const char* animation : names) {
            geometry::AnimationInfo& info = arm.animations.emplace();
            info.name = animation;
            for (i32 bone = 1; bone < 3; ++bone) {
                geometry::AnimationChannel& channel = info.channels.emplace();
                channel.node = bone;
                channel.path = geometry::AnimationChannel::Path::Rotation;
                for (u32 k = 0; k <= 30; ++k) {
                    const f32 t = static_cast<f32>(k) / 30.0f;
                    const Quat q = animation[0] == 'W' ? Quat::fromAxisAngle({0, 0, 1}, sin(t * kTwoPi) * 0.6f) : Quat::fromAxisAngle({1, 0, 0}, sin(t * kTwoPi * 0.5f) * 0.8f);
                    channel.times.push(t);
                    channel.values.pushAll(q.x, q.y, q.z, q.w);
                }
            }
        }
        Array<u8> model;
        geometry::encodeModel(arm, model);
        write(name, model.span());
    }
};

inline void startEngine(runtime::Engine& engine, const TestFolder& folder) {
    runtime::EngineDesc desc;
    desc.editing = true;
    desc.audio.device = false;
    if (!engine.initialize(nullptr, desc) || !engine.assets().mountDirectory(folder.path)) NT_LOG_ERROR("EditorTests", "could not start");
}

} // namespace nt::editor
