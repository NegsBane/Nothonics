#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Editor/SceneView.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Terrain/Heightfield.h>

namespace nt::editor {

using runtime::ComponentText;
using runtime::ComponentTypes;

static bool same(const Array<String>& a, const Array<String>& b) {
    if (a.size() != b.size()) return false;
    for (u32 i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

// The triangles of a model, for picking
struct PickLoader {
    static bool load(SceneView::Shape& shape, asset::LoadContext& context) {
        const auto file = [&](StringView path, Array<u8>& out) {
            Span<const u8> bytes;
            if (!context.file(path, bytes)) return false;
            out.resize(static_cast<u32>(bytes.size()));
            if (!bytes.empty()) copyMemory(out.data(), bytes.data(), bytes.size());
            return true;
        };
        geometry::ModelData model;
        String error;
        const bool read = geometry::readModel(context.path(), context.data(), file, model, &error);
        if (context.waiting()) return false;
        if (!read) return context.fail("%s", error.cStr());
        shape.mesh = model.flatten();
        finish(shape);
        return true;
    }
    static void finish(SceneView::Shape& shape) {
        geometry::buildTriangleBvh(shape.bvh, shape.mesh.positions.span(), shape.mesh.indices.span());
        shape.bounds = shape.mesh.positions.empty() ? Aabb{} : shape.mesh.bounds();
    }
};

SceneView::SceneView(runtime::Engine& engine, Document& document, StringView assetFolder) : m_engine(engine), m_document(document), m_folder(assetFolder) {
    engine.assets().registerLoader<Shape>({.load = &PickLoader::load});
    ecs::World& world = engine.world();
    m_primitiveQuery = world.query(ecs::QueryDesc().read<runtime::Primitive>().read<ecs::WorldTransform>());
    m_modelQuery = world.query(ecs::QueryDesc().read<runtime::ModelAsset>().read<ecs::WorldTransform>());
    m_terrainQuery = world.query(ecs::QueryDesc().read<runtime::TerrainSurface>());
}

SceneView::~SceneView() {
    for (const auto& shown : m_shown) {
        if (m_engine.world().alive(shown.value->entity)) m_engine.world().destroyRecursive(shown.value->entity);
    }
}

bool SceneView::readFile(StringView path, Array<u8>& out) const {
    if (path.startsWith("@")) path = path.substr(1);
    return platform::readFile(platform::pathJoin(m_folder, path).cStr(), out) == platform::FileError::None;
}

// --- Nodes to entities ------------------------------------------------------------------------------------------------

Entity SceneView::entityOf(NodeId node) const {
    const UniquePtr<Shown>* shown = m_shown.find(node);
    return shown ? (*shown)->entity : Entity{};
}

NodeId SceneView::nodeOf(Entity entity) const {
    const ecs::World& world = m_engine.world();
    for (; !entity.isNull(); entity = ecs::parentOf(world, entity)) {
        if (const EditorNode* node = world.get<EditorNode>(entity)) return node->node;
    }
    return kNoNode;
}

const Array<String>& SceneView::problems(NodeId node) const {
    static const Array<String> none;
    const UniquePtr<Shown>* shown = m_shown.find(node);
    return shown ? (*shown)->problems : none;
}

String SceneView::usualComponent(NodeId node, StringView type) const {
    if (const UniquePtr<Shown>* shown = m_shown.find(node)) {
        for (const NodeComponent& c : (*shown)->usual) {
            if (c.type == type) return c.json;
        }
    }
    return {};
}
void SceneView::prefabComponents(NodeId node, Array<StringView>& types) const {
    if (const UniquePtr<Shown>* shown = m_shown.find(node)) {
        for (const NodeComponent& c : (*shown)->usual) types.push(c.type);
    }
}

bool SceneView::visible(NodeId node) const {
    if (!m_document.find(node)) return false;
    for (; node != kNoNode; node = m_document.find(node)->parent) {
        if (m_document.find(node)->hidden) return false;
    }
    return true;
}

// With all that is below it
void SceneView::hide(NodeId node) {
    const Entity entity = entityOf(node);
    if (entity.isNull()) return;
    Array<NodeId> gone;
    const ecs::World& world = m_engine.world();
    const auto collect = [&](auto&& self, Entity e) -> void {
        if (const EditorNode* n = world.get<EditorNode>(e)) gone.push(n->node);
        for (const Entity child : ecs::childrenOf(world, e)) self(self, child);
    };
    collect(collect, entity);
    m_engine.world().destroyRecursive(entity);
    for (const NodeId id : gone) m_shown.remove(id);
}

void SceneView::addComponent(NodeId id, Shown& shown, const NodeComponent& component) {
    const ComponentTypes::Type* type = m_engine.components().find(component.type);
    if (!type) {
        shown.problems.push(String::format("There is no component '%s'", component.type.cStr()));
        return;
    }
    ComponentValue value(*type, component.json, m_document, &m_engine.assets(), usualComponent(id, component.type));
    const ecs::World& world = m_engine.world();
    ComponentText::eachEntity(*type, value.data(), [&](Entity& entity, String&) {
        shown.refers = true;
        const StringView other = value.foreign(entity);
        if (other.empty()) {
            entity = entityOf(ComponentValue::nodeOf(entity));
            return;
        }
        // "7/Arm/Hand": below a node
        const usize slash = other.find("/");
        entity = slash == StringView::kNotFound ? Entity{} : entityOf(m_document.byReference(other.substr(0, slash)));
        for (StringView path = slash == StringView::kNotFound ? StringView() : other.substr(slash + 1); !path.empty() && !entity.isNull();) {
            const usize next = path.find("/");
            const StringView name = path.substr(0, next == StringView::kNotFound ? path.size() : next);
            path = next == StringView::kNotFound ? StringView() : path.substr(next + 1);
            Entity found;
            for (const Entity child : ecs::childrenOf(world, entity)) {
                const runtime::EntityName* n = world.get<runtime::EntityName>(child);
                if (n && n->name.view() == name) found = child;
            }
            entity = found;
        }
    });
    for (const String& problem : value.problems()) shown.problems.push(String::format("%s: %s", component.type.cStr(), problem.cStr()));
    m_engine.world().addComponent(shown.entity, type->id, value.data());
}

// With a prefab, all of its components were made with it: only those that refer to others are new.
void SceneView::showComponents(NodeId id, Shown& shown, bool all) {
    const Node& node = *m_document.find(id);
    ecs::World& world = m_engine.world();
    shown.refers = false;
    if (node.prefab.empty()) {
        for (const NodeComponent& before : shown.node.components) {
            const ComponentTypes::Type* type = m_engine.components().find(before.type);
            if (type && !node.component(before.type)) world.removeComponent(shown.entity, type->id);
        }
    }
    shown.problems.clear();
    for (const String& p : shown.ofPrefab) shown.problems.push(p);
    for (const NodeComponent& c : node.components) {
        const NodeComponent* before = shown.node.component(c.type);
        if (all || !before || !(*before == c)) addComponent(id, shown, c);
        else if (c.json.view().find("\"") != StringView::kNotFound) { // it may still refer to others
            const ComponentTypes::Type* type = m_engine.components().find(c.type);
            void* const data = type ? world.getComponentMut(shown.entity, type->id) : nullptr;
            if (data) ComponentText::eachEntity(*type, data, [&](Entity&, String&) { shown.refers = true; });
        }
    }
}

void SceneView::showPrefab(NodeId id, Shown& shown) {
    const Node& node = *m_document.find(id);
    ecs::World& world = m_engine.world();
    shown.stale = false;
    // What the prefab alone has at its top, as text: to know what is different here
    const auto load = [&](StringView path, Array<u8>& out) { return readFile(path, out); };
    const auto sceneOf = [&](bool changed, runtime::SceneData& scene, Array<String>* warnings) {
        String text;
        JsonWriter json(text);
        json.beginObject().key("entities").beginArray().beginObject().key("prefab").string((String("@") + node.prefab.view()).view());
        if (changed) {
            JsonDocument part;
            if (!node.removed.empty()) {
                json.key("remove").beginArray();
                for (const String& name : node.removed) json.string(name);
                json.endArray();
            }
            if (part.parse(node.changes)) writeJson(json.key("changes"), part.root());
        }
        json.endObject().endArray().endObject();
        String error;
        const Span<const u8> bytes(reinterpret_cast<const u8*>(text.data()), text.size());
        if (scene.read(bytes, m_engine.components(), load, &m_engine.assets(), &error, warnings)) return true;
        shown.ofPrefab.push(String::format("The prefab cannot be read: %s", error.cStr()));
        return false;
    };
    runtime::SceneData scene;
    if (!sceneOf(true, scene, &shown.ofPrefab)) {
        shown.entity = world.create(ecs::LocalTransform{node.place});
        return;
    }
    shown.entity = scene.spawn(world);
    if (const ecs::LocalTransform* place = world.get<ecs::LocalTransform>(shown.entity)) m_document.settle(id, place->value);
    // Its own components, before this scene changes them
    shown.usual.clear();
    for (const UniquePtr<ComponentTypes::Type>& type : m_engine.components().all()) {
        if (!world.hasComponent(shown.entity, type->id) || ComponentText::isMade(world, shown.entity, *type)) continue;
        String text;
        JsonWriter json(text);
        ComponentText::write(json, *type, const_cast<void*>(world.getComponent(shown.entity, type->id)), [](Entity&, String&) {}, [](const String&) {});
        shown.usual.push({type->name, move(text)});
    }
}

void SceneView::show(NodeId id) {
    const Node* node = m_document.find(id);
    ecs::World& world = m_engine.world();
    UniquePtr<Shown>* known = m_shown.find(id);
    // Another prefab, or other things in it: all of it anew
    if (known && ((*known)->stale || (*known)->node.prefab != node->prefab || (!node->prefab.empty() && ((*known)->node.changes != node->changes || !same((*known)->node.removed, node->removed))))) {
        hide(id);
        known = nullptr;
    }
    // A component that is as in the prefab again
    if (known && !node->prefab.empty()) {
        for (const NodeComponent& before : (*known)->node.components) {
            if (node->component(before.type)) continue;
            hide(id);
            known = nullptr;
            break;
        }
    }
    const bool fresh = !known;
    if (fresh) {
        UniquePtr<Shown> made = makeUnique<Shown>();
        if (node->prefab.empty()) made->entity = world.create(ecs::LocalTransform{node->place});
        else showPrefab(id, *made);
        world.add(made->entity, EditorNode{id});
        m_shown.insert(NodeId(id), move(made));
        known = m_shown.find(id);
        node = m_document.find(id);
    }
    Shown& shown = **known;
    const Entity above = entityOf(node->parent), now = ecs::parentOf(world, shown.entity);
    if (above != now) {
        if (above.isNull()) ecs::removeParent(world, shown.entity);
        else ecs::setParent(world, shown.entity, above);
    }
    world.add(shown.entity, runtime::EntityName{Name(node->name)});
    if (const ecs::LocalTransform* local = world.get<ecs::LocalTransform>(shown.entity); !local || __builtin_memcmp(&local->value, &node->place, sizeof(Transform)) != 0) {
        world.add(shown.entity, ecs::LocalTransform{node->place});
    }
    showComponents(id, shown, fresh);
    shown.node = *node;
    if (fresh) {
        for (const NodeId child : m_document.children(id)) {
            if (!m_document.find(child)->hidden) show(child);
        }
    }
}

void SceneView::update() {
    Array<NodeId> changed;
    m_document.takeChanged(changed);
    for (const auto& shown : m_shown) {
        if (shown.value->stale) changed.push(shown.key);
    }
    // The triangles of models are there before the first click on them. New entities have their place a frame later.
    if (!changed.empty()) m_loadShapes = 3;
    if (m_loadShapes > 0) --m_loadShapes, eachShape([](Entity, const Shape&, const Mat3x4&) {});
    if (changed.empty()) return;
    // Those above first
    struct Ordered {
        NodeId id;
        u32 depth;
    };
    Array<Ordered> order;
    bool structure = false;
    for (const NodeId id : changed) {
        if (!visible(id)) {
            structure = structure || !entityOf(id).isNull();
            hide(id);
            continue;
        }
        u32 depth = 0;
        for (NodeId above = m_document.find(id)->parent; above != kNoNode; above = m_document.find(above)->parent) ++depth;
        order.push({id, depth});
    }
    sort(order.span(), [](const Ordered& a, const Ordered& b) { return a.depth != b.depth ? a.depth < b.depth : a.id < b.id; });
    for (const Ordered& next : order) {
        const Entity before = entityOf(next.id);
        show(next.id);
        structure = structure || before != entityOf(next.id);
    }
    if (!structure) return;
    // Others may refer to what is new or gone
    for (const auto& shown : m_shown) {
        if (shown.value->refers) showComponents(shown.key, *shown.value, true);
    }
    // ... and to what came after them
    for (const Ordered& next : order) {
        if (UniquePtr<Shown>* shown = m_shown.find(next.id)) showComponents(next.id, **shown, true);
    }
}

void SceneView::prefabChanged(StringView path) {
    // Prefabs can be in others: all that have one are made anew
    if (!path.endsWith(".prefab") && !path.endsWith(".scene")) return;
    for (const auto& shown : m_shown) shown.value->stale = shown.value->stale || !shown.value->node.prefab.empty();
}

// --- Picking ----------------------------------------------------------------------------------------------------------

const SceneView::Shape* SceneView::shapeOf(const runtime::Primitive& primitive) {
    for (const PrimitiveKey& known : m_primitives) {
        if (known.shape == primitive.shape && known.size == primitive.size) return known.made.get();
    }
    if (m_primitives.size() > 256) m_primitives.clear(); // while a size is being dragged
    PrimitiveKey& key = m_primitives.emplace();
    key.shape = primitive.shape;
    key.size = primitive.size;
    key.made = makeUnique<Shape>();
    key.made->mesh = runtime::primitiveMesh(primitive.shape, primitive.size);
    PickLoader::finish(*key.made);
    return key.made.get();
}

void SceneView::eachShape(FunctionRef<void(Entity entity, const Shape& shape, const Mat3x4& world)> visit) {
    m_primitiveQuery.each<const runtime::Primitive, const ecs::WorldTransform>([&](Entity entity, const runtime::Primitive& p, const ecs::WorldTransform& world) { visit(entity, *shapeOf(p), world.matrix); });
    m_modelQuery.each<const runtime::ModelAsset, const ecs::WorldTransform>([&](Entity entity, const runtime::ModelAsset& m, const ecs::WorldTransform& world) {
        if (!m.model) return;
        asset::AssetHandle<Shape>& handle = m_models[Name(m.model.path())];
        if (!handle) handle = m_engine.assets().load<Shape>(m.model.path());
        if (const Shape* shape = handle.get()) visit(entity, *shape, world.matrix);
    });
}

bool SceneView::pick(const Ray& ray, Hit& hit, Span<const NodeId> ignored) {
    f32 nearest = kMaxF32;
    const auto allowed = [&](NodeId node) {
        if (node == kNoNode) return false;
        for (NodeId n = node; n != kNoNode; n = m_document.find(n) ? m_document.find(n)->parent : kNoNode) {
            const Node* at = m_document.find(n);
            if (at && at->locked) return false;
            for (const NodeId other : ignored) {
                if (other == n) return false;
            }
        }
        return true;
    };
    eachShape([&](Entity entity, const Shape& shape, const Mat3x4& world) {
        if (shape.mesh.indices.empty()) return;
        const Mat3x4 inside = inverse(world);
        // Not normalized: then distances are those in the world
        const Vec3 origin = inside.transformPoint(ray.origin), direction = inside.transformVector(ray.direction);
        if (!(dot(direction, direction) > 0.0f)) return;
        geometry::RayHit found;
        if (!geometry::raycastTriangles(shape.bvh, shape.mesh.positions.span(), shape.mesh.indices.span(), origin, direction, nearest, found)) return;
        const NodeId node = nodeOf(entity);
        if (!allowed(node)) return;
        const u32* corner = &shape.mesh.indices[found.triangle * 3];
        const Vec3 a = world.transformPoint(shape.mesh.positions[corner[0]]), b = world.transformPoint(shape.mesh.positions[corner[1]]), c = world.transformPoint(shape.mesh.positions[corner[2]]);
        Vec3 normal = normalize(cross(b - a, c - a));
        if (dot(normal, ray.direction) > 0.0f) normal = -normal;
        nearest = found.t;
        hit = {node, entity, found.t, ray.at(found.t), normal};
    });
    m_terrainQuery.each<const runtime::TerrainSurface>([&](Entity entity, const runtime::TerrainSurface& terrain) {
        f32 t = 0.0f;
        Vec3 normal;
        const NodeId node = nodeOf(entity);
        if (!terrain.field || !allowed(node) || !terrain.field->raycast(ray.origin, ray.direction, min(nearest, 1e6f), t, normal) || t >= nearest) return;
        nearest = t;
        hit = {node, entity, t, ray.at(t), normal};
    });
    return nearest < kMaxF32;
}

Aabb SceneView::boundsOf(NodeId node) {
    Aabb box = Aabb::empty();
    const auto inside = [&](Entity entity) { return m_document.isBelow(nodeOf(entity), node); };
    eachShape([&](Entity entity, const Shape& shape, const Mat3x4& world) {
        if (shape.mesh.positions.empty() || !inside(entity)) return;
        for (u32 corner = 0; corner < 8; ++corner) {
            box.expand(world.transformPoint({corner & 1 ? shape.bounds.max.x : shape.bounds.min.x, corner & 2 ? shape.bounds.max.y : shape.bounds.min.y, corner & 4 ? shape.bounds.max.z : shape.bounds.min.z}));
        }
    });
    m_terrainQuery.each<const runtime::TerrainSurface>([&](Entity entity, const runtime::TerrainSurface& terrain) {
        if (!terrain.field || !inside(entity)) return;
        const Vec2 heights = terrain.field->range(), size = terrain.field->extent();
        box.expand(terrain.field->origin() + Vec3{0, heights.x, 0});
        box.expand(terrain.field->origin() + Vec3{size.x, heights.y, size.y});
    });
    return box;
}

void SceneView::outline(Span<const NodeId> nodes) {
    if (m_engine.headless()) return;
    render::Scene& scene = m_engine.scene();
    Array<render::InstanceId> now;
    const ecs::World& world = m_engine.world();
    const auto mark = [&](auto&& self, Entity entity, u32 style) -> void {
        if (const render::InstanceId id = m_engine.instanceOf(entity); id != render::kInvalidId) {
            scene.setInstanceOutline(id, style);
            now.push(id);
        }
        for (const Entity child : ecs::childrenOf(world, entity)) self(self, child, style);
    };
    for (const render::InstanceId id : m_outlined) {
        if (scene.instanceAlive(id)) scene.setInstanceOutline(id, 0);
    }
    for (u32 i = 0; i < nodes.size(); ++i) {
        if (const Entity entity = entityOf(nodes[i]); !entity.isNull()) mark(mark, entity, i + 1 == nodes.size() ? 2 : 1);
    }
    m_outlined = move(now);
}

} // namespace nt::editor
