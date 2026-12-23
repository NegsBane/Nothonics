#pragma once

// Shows a Document: keeps the entities of an engine in step with its nodes, and finds what is under the mouse.
//
//   SceneView view(engine, scene, assetFolder);        // an engine with EngineDesc::editing
//   each frame: view.update(); engine.update(dt);

#include <Nothonics/Editor/Document.h>
#include <Nothonics/Geometry/Bvh.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::editor {

using ecs::Entity;

// On the entities that stand for nodes
struct EditorNode {
    NodeId node = kNoNode;
};

struct Hit {
    NodeId node = kNoNode;
    Entity entity;
    f32 distance = 0.0f;
    Vec3 position{}, normal{0, 1, 0};
};

class SceneView {
public:
    SceneView(runtime::Engine& engine, Document& document, StringView assetFolder);
    ~SceneView();
    SceneView(const SceneView&) = delete;
    SceneView& operator=(const SceneView&) = delete;

    // Takes over what has changed in the document.
    void update();
    // A file of a prefab is another now.
    void prefabChanged(StringView path);

    Entity entityOf(NodeId node) const; // null: hidden
    // The one that the entity is part of; none for the editor's own
    NodeId nodeOf(Entity entity) const;
    // What a component of a prefab has, for comparison: its text; empty if the prefab does not have it
    String usualComponent(NodeId node, StringView type) const;
    void prefabComponents(NodeId node, Array<StringView>& types) const; // that are in it
    // What went wrong with the prefab or a component
    const Array<String>& problems(NodeId node) const;

    // The first thing along a ray. Locked nodes are not hit. `ignored`: nor these, with what is below them.
    bool pick(const Ray& ray, Hit& hit, Span<const NodeId> ignored = {});
    // In the world, with all that is below; empty if there is nothing to see
    Aabb boundsOf(NodeId node);
    // Lines around the nodes: in style 1 of render::Scene::outlines, and 2 for the last of them. After Engine::update.
    void outline(Span<const NodeId> nodes);

private:
    struct Shown {
        Entity entity;
        Node node; // as it is shown
        bool refers = false; // to other entities
        bool stale = false;  // its prefab has changed
        Array<NodeComponent> usual; // of the prefab
        Array<String> problems, ofPrefab; // the first has all of them
    };
    struct Shape { // to pick, relative to the entity
        geometry::Mesh mesh;
        geometry::Bvh bvh;
        Aabb bounds;
    };
    struct PrimitiveKey {
        runtime::PrimitiveShape shape = runtime::PrimitiveShape::Box;
        Vec3 size{};
        UniquePtr<Shape> made;
    };
    friend struct PickLoader;

    bool readFile(StringView path, Array<u8>& out) const;
    bool visible(NodeId node) const;
    void hide(NodeId node);
    void show(NodeId node);
    void showPrefab(NodeId id, Shown& shown);
    void showComponents(NodeId id, Shown& shown, bool all);
    void addComponent(NodeId id, Shown& shown, const NodeComponent& component);
    const Shape* shapeOf(const runtime::Primitive& primitive);
    // Every part of the scene that has a shape
    void eachShape(FunctionRef<void(Entity entity, const Shape& shape, const Mat3x4& world)> visit);

    runtime::Engine& m_engine;
    Document& m_document;
    String m_folder;
    HashMap<NodeId, UniquePtr<Shown>> m_shown;
    Array<PrimitiveKey> m_primitives;
    HashMap<Name, asset::AssetHandle<Shape>> m_models;
    u32 m_loadShapes = 0; // frames in which to look for models that are new
    Array<render::InstanceId> m_outlined;
    ecs::Query m_primitiveQuery, m_modelQuery, m_terrainQuery;
};

} // namespace nt::editor
