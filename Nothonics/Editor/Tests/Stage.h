#pragma once

#include <Nothonics/Core/Log.h>
#include <Nothonics/Editor/Workspace.h>
#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Geometry/Primitives.h>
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
};

inline void startEngine(runtime::Engine& engine, const TestFolder& folder) {
    runtime::EngineDesc desc;
    desc.editing = true;
    desc.audio.device = false;
    if (!engine.initialize(nullptr, desc) || !engine.assets().mountDirectory(folder.path)) NT_LOG_ERROR("EditorTests", "could not start");
}

} // namespace nt::editor
