#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Editor/ModelWork.h>
#include <Nothonics/Geometry/Modeling.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Geometry/Subdivision.h>
#include <Nothonics/Geometry/Uv.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::editor {

using geometry::EditableMesh;
using geometry::kNone;

static u64 keyOf(ModelEdge edge) { return (static_cast<u64>(edge.a) << 32) | edge.b; }
static void sortNumbers(Array<u32>& numbers) {
    sort(numbers.span(), [](u32 a, u32 b) { return a < b; });
}
static Array<u8> marks(u32 count, Span<const u32> set) {
    Array<u8> out;
    out.resize(count);
    if (count > 0) __builtin_memset(out.data(), 0, count);
    for (const u32 i : set) out[i] = 1;
    return out;
}

const char* toolName(ModelTool tool) {
    static constexpr const char* names[] = {"Add a shape", "Extrude", "Inset", "Bevel", "Cut a loop", "Bridge", "Fill", "Merge", "Weld", "Mirror", "Flip", "Delete", "Dissolve", "Duplicate",
                                            "Subdivide", "Combine", "Shading", "Set the material", "Set the origin", "Unwrap", "Project", "Pack"};
    return names[static_cast<u32>(tool)];
}

ToolSettings ToolSettings::of(ModelTool tool) {
    ToolSettings s;
    s.tool = tool;
    switch (tool) {
    case ModelTool::Inset: s.amount = 0.1f; break;
    case ModelTool::Bevel: s.amount = 0.05f; break;
    case ModelTool::LoopCut: s.amount = 0.5f; break;
    case ModelTool::Weld: s.amount = 0.001f; break;
    case ModelTool::Unwrap: s.amount = 66.0f; break;
    case ModelTool::Project: s.amount = 1.0f; break;
    case ModelTool::Mirror: s.amount = 0.0f; break;
    default: break;
    }
    return s;
}

void ModelWork::reset(geometry::EditableModel model) {
    ModelState state;
    state.model = move(model);
    m_history.reset(move(state));
    m_moving = false;
    changed();
}

void ModelWork::changed() {
    m_lastValid = false;
    ++m_version;
    ++m_selectionVersion;
}

void ModelWork::undo() {
    if (m_moving) return cancelMove();
    if (m_history.undo()) changed();
}
void ModelWork::redo() {
    if (!m_moving && m_history.redo()) changed();
}

// --- Selection --------------------------------------------------------------------------------------------------------------

static void verticesOf(const EditableMesh& mesh, const ModelSelection& selection, Array<u32>& out) {
    out.clear();
    if (selection.element == Element::Vertex) {
        out = selection.items;
        sortNumbers(out);
        return;
    }
    Array<u8> in = marks(mesh.vertexCount(), {});
    for (const ModelEdge edge : selection.edges) in[edge.a] = in[edge.b] = 1;
    if (selection.element == Element::Face) {
        for (const u32 f : selection.items) {
            for (u32 i = 0; i < mesh.faceSize(f); ++i) in[mesh.faceVertex(f, i)] = 1;
        }
    }
    for (u32 v = 0; v < in.size(); ++v) {
        if (in[v]) out.push(v);
    }
}

static void facesOf(const EditableMesh& mesh, const ModelSelection& selection, Array<u32>& out) {
    out.clear();
    if (selection.element == Element::Face) {
        out = selection.items;
        sortNumbers(out);
        return;
    }
    Array<u32> vertices;
    verticesOf(mesh, selection, vertices);
    const Array<u8> in = marks(mesh.vertexCount(), vertices);
    for (u32 f = 0; f < mesh.faceCount(); ++f) {
        bool all = true;
        for (u32 i = 0; all && i < mesh.faceSize(f); ++i) all = in[mesh.faceVertex(f, i)] != 0;
        if (all) out.push(f);
    }
}

// One half-edge for each edge
static void halfEdgesOf(const EditableMesh& mesh, const ModelSelection& selection, Array<u32>& out) {
    out.clear();
    if (selection.element == Element::Edge) {
        for (const ModelEdge edge : selection.edges) {
            const u32 h = mesh.findHalfEdge(edge.a, edge.b), other = h != kNone ? h : mesh.findHalfEdge(edge.b, edge.a);
            if (other != kNone) out.push(other);
        }
        return;
    }
    Array<u8> faces, vertices;
    if (selection.element == Element::Face) faces = marks(mesh.faceCount(), selection.items);
    else vertices = marks(mesh.vertexCount(), selection.items);
    HashSet<u64> known;
    for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
        const bool in = selection.element == Element::Face ? faces[mesh.face(h)] != 0 : vertices[mesh.origin(h)] && vertices[mesh.target(h)];
        if (in && known.insert(keyOf(ModelEdge::of(mesh.origin(h), mesh.target(h))))) out.push(h);
    }
}

static void setEdges(const EditableMesh& mesh, Span<const u32> halfEdges, ModelSelection& out) {
    out.element = Element::Edge;
    out.items.clear();
    out.edges.clear();
    HashSet<u64> known;
    for (const u32 h : halfEdges) {
        const ModelEdge edge = ModelEdge::of(mesh.origin(h), mesh.target(h));
        if (known.insert(keyOf(edge))) out.edges.push(edge);
    }
}

void ModelWork::selectedVertices(Array<u32>& out) const { verticesOf(mesh(), selection(), out); }
void ModelWork::selectedFaces(Array<u32>& out) const { facesOf(mesh(), selection(), out); }
void ModelWork::selectedHalfEdges(Array<u32>& out) const { halfEdgesOf(mesh(), selection(), out); }

void ModelWork::select(ModelSelection selection) {
    m_history.current().selection = move(selection);
    selectionChanged();
}

void ModelWork::setElement(Element element) {
    if (element == selection().element) return;
    ModelSelection next;
    next.element = element;
    if (element == Element::Vertex) verticesOf(mesh(), selection(), next.items);
    else if (element == Element::Face) facesOf(mesh(), selection(), next.items);
    else {
        Array<u32> halfEdges;
        halfEdgesOf(mesh(), selection(), halfEdges);
        setEdges(mesh(), halfEdges, next);
    }
    select(move(next));
}

template <typename T>
static void pickOne(Array<T>& set, T item, ModelWork::Pick pick) {
    if (pick == ModelWork::Pick::Only) set.clear();
    const bool there = set.removeIf([&](const T& other) { return other == item; }) > 0;
    if (!there || pick != ModelWork::Pick::Toggle) set.push(item);
}

void ModelWork::select(u32 item, Pick pick) {
    ModelSelection& set = m_history.current().selection;
    if (item != kNone && set.element != Element::Edge) pickOne(set.items, item, pick);
    else if (pick == Pick::Only) set.items.clear(), set.edges.clear();
    selectionChanged();
}

void ModelWork::select(ModelEdge edge, Pick pick) {
    ModelSelection& set = m_history.current().selection;
    if (set.element == Element::Edge) pickOne(set.edges, edge, pick);
    selectionChanged();
}

static void everything(const EditableMesh& mesh, ModelSelection& set) {
    set.items.clear();
    set.edges.clear();
    if (set.element == Element::Edge) {
        Array<u32> all;
        for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) all.push(h);
        setEdges(mesh, all, set);
        return;
    }
    const u32 count = set.element == Element::Face ? mesh.faceCount() : mesh.vertexCount();
    for (u32 i = 0; i < count; ++i) set.items.push(i);
}

void ModelWork::selectAll() {
    everything(mesh(), m_history.current().selection);
    selectionChanged();
}

void ModelWork::invertSelection() {
    ModelSelection all;
    all.element = selection().element;
    everything(mesh(), all);
    HashSet<u64> now;
    for (const u32 i : selection().items) now.insert(i);
    for (const ModelEdge edge : selection().edges) now.insert(keyOf(edge));
    all.items.removeIf([&](u32 i) { return now.contains(static_cast<u64>(i)); });
    all.edges.removeIf([&](ModelEdge edge) { return now.contains(keyOf(edge)); });
    select(move(all));
}

// By way of the vertices: those of the faces around, or those without an unselected face
void ModelWork::growSelection() {
    const EditableMesh& m = mesh();
    Array<u32> vertices;
    selectedVertices(vertices);
    const Array<u8> in = marks(m.vertexCount(), vertices);
    ModelSelection next;
    next.element = Element::Face;
    for (u32 f = 0; f < m.faceCount(); ++f) {
        bool touches = false;
        for (u32 i = 0; i < m.faceSize(f); ++i) touches = touches || in[m.faceVertex(f, i)];
        if (touches) next.items.push(f);
    }
    const Element element = selection().element;
    select(move(next));
    setElement(element);
}

void ModelWork::shrinkSelection() {
    const EditableMesh& m = mesh();
    Array<u32> faces, vertices;
    selectedFaces(faces);
    const Array<u8> in = marks(m.faceCount(), faces);
    Array<u8> edge = marks(m.vertexCount(), {});
    for (u32 f = 0; f < m.faceCount(); ++f) {
        for (u32 i = 0; !in[f] && i < m.faceSize(f); ++i) edge[m.faceVertex(f, i)] = 1;
    }
    ModelSelection next;
    next.element = Element::Face;
    for (const u32 f : faces) {
        bool inside = true;
        for (u32 i = 0; i < m.faceSize(f); ++i) inside = inside && !edge[m.faceVertex(f, i)];
        if (inside) next.items.push(f);
    }
    const Element element = selection().element;
    select(move(next));
    setElement(element);
}

void ModelWork::selectConnected() {
    Array<u32> vertices, faces;
    selectedVertices(vertices);
    const Array<u8> in = marks(mesh().vertexCount(), vertices);
    for (u32 f = 0; f < mesh().faceCount(); ++f) {
        if (in[mesh().faceVertex(f, 0)]) faces.push(f);
        else {
            for (u32 i = 1; i < mesh().faceSize(f); ++i) {
                if (!in[mesh().faceVertex(f, i)]) continue;
                faces.push(f);
                break;
            }
        }
    }
    ModelSelection next;
    next.element = Element::Face;
    next.items = geometry::connectedFaces(mesh(), faces);
    const Element element = selection().element;
    select(move(next));
    setElement(element);
}

void ModelWork::selectLoop(bool ring) {
    if (selection().element != Element::Edge || selection().edges.empty()) return;
    const ModelEdge edge = selection().edges.back();
    u32 h = mesh().findHalfEdge(edge.a, edge.b);
    if (h == kNone || (!ring && mesh().findHalfEdge(edge.b, edge.a) == kNone)) h = h == kNone ? mesh().findHalfEdge(edge.b, edge.a) : h;
    if (h == kNone) return;
    ModelSelection next;
    setEdges(mesh(), ring ? geometry::edgeRing(mesh(), h) : geometry::edgeLoop(mesh(), h), next);
    select(move(next));
}

void ModelWork::selectMaterial(u32 material) {
    ModelSelection next;
    next.element = Element::Face;
    for (u32 f = 0; f < mesh().faceCount(); ++f) {
        if (mesh().faceMaterial(f) == material) next.items.push(f);
    }
    select(move(next));
}

Transform ModelWork::pivot(bool turned) const {
    Array<u32> vertices;
    selectedVertices(vertices);
    Aabb box = Aabb::empty();
    for (const u32 v : vertices) box.expand(mesh().position(v));
    Transform out;
    if (vertices.empty()) return out;
    out.translation = box.center();
    if (!turned) return out;
    Vec3 normal{};
    Array<u32> faces;
    selectedFaces(faces);
    for (const u32 f : faces) normal += mesh().faceNormal(f) * mesh().faceArea(f);
    if (faces.empty()) {
        const Array<u8> in = marks(mesh().vertexCount(), vertices);
        for (u32 h = 0; h < mesh().halfEdgeCount(); ++h) {
            if (in[mesh().origin(h)]) normal += mesh().faceNormal(mesh().face(h));
        }
    }
    if (length(normal) < 1e-6f) return out;
    normal = normalize(normal);
    // y along it, x level or along the first edge
    Vec3 x = cross(Vec3{0, 1, 0}, normal);
    if (length(x) < 1e-3f) x = {1, 0, 0};
    x = normalize(x - normal * dot(x, normal));
    out.rotation = normalize(Quat::fromMat3(Mat3{x, normal, cross(x, normal)}));
    return out;
}

// --- Tools ------------------------------------------------------------------------------------------------------------------------

static EditableMesh shapeOf(const ToolSettings& s) {
    const u32 n = clamp(s.segments, 3u, 512u);
    const Vec3 size = max(s.size, Vec3{1e-4f});
    EditableMesh mesh;
    Vec3 scale = size;
    switch (s.shape) {
    case ModelShape::Box: mesh = geometry::makeCube({1, 1, 1}, clamp(s.count, 1u, 64u)); break;
    case ModelShape::Sphere: mesh = geometry::makeUvSphere(0.5f, n, max(n / 2, 2u)); break;
    case ModelShape::Ball: mesh = geometry::makeIcoSphere(0.5f, clamp(s.count, 1u, 6u)); break;
    case ModelShape::Cylinder: mesh = geometry::makeCylinder(0.5f, 1.0f, n, clamp(s.count, 1u, 64u)); break;
    case ModelShape::Cone: mesh = geometry::makeCone(0.5f, 1.0f, n); break;
    case ModelShape::Torus: {
        const f32 tube = min(size.y, size.x * 0.49f) * 0.5f;
        mesh = geometry::makeTorus(size.x * 0.5f - tube, tube, n, max(n / 2, 3u));
        scale = {1, size.y * 0.5f / tube, size.z / size.x};
        break;
    }
    case ModelShape::Capsule:
        mesh = geometry::makeCapsule(size.x * 0.5f, max(size.y, size.x), n, max(n / 4, 2u));
        scale = {1, size.y / max(size.y, size.x), size.z / size.x};
        break;
    case ModelShape::Plane: {
        const u32 parts = clamp(s.count, 1u, 256u);
        mesh = geometry::makePlane({1, 1}, parts, parts);
        scale.y = 1.0f;
        break;
    }
    }
    const f32 up = s.shape == ModelShape::Plane ? 0.0f : size.y * 0.5f;
    for (u32 v = 0; v < mesh.vertexCount(); ++v) mesh.setPosition(v, mesh.position(v) * scale + s.place + Vec3{0, up, 0});
    for (u32 f = 0; f < mesh.faceCount(); ++f) mesh.setFaceMaterial(f, s.material);
    return mesh;
}

static void selectFacesFrom(ModelState& state, u32 first) {
    state.selection = {};
    for (u32 f = first; f < state.model.mesh.faceCount(); ++f) state.selection.items.push(f);
}

bool ModelWork::applyBoolean(ModelState& state, const ToolSettings& s) {
    EditableMesh& mesh = state.model.mesh;
    Array<u32> faces;
    facesOf(mesh, state.selection, faces);
    if (faces.empty()) return m_problem = "Select the part to combine with the others", false;
    faces = geometry::connectedFaces(mesh, faces);
    if (faces.size() == mesh.faceCount()) return m_problem = "There is only this one part: add another shape first", false;
    const EditableMesh part = geometry::copyFaces(mesh, faces);
    EditableMesh rest = mesh;
    rest.removeFaces(faces);
    rest.removeUnusedVertices();
    if (!part.isClosed() || !rest.isClosed()) return m_problem = "Both have to be closed, without holes", false;
    EditableMesh result = geometry::booleanOp(rest, part, s.op);
    if (result.faceCount() == 0) return m_problem = "Nothing would be left", false;
    mesh = move(result);
    state.selection = {};
    return true;
}

void ModelWork::applyUvs(ModelState& state, const ToolSettings& s) {
    EditableMesh& mesh = state.model.mesh;
    Array<u32> faces;
    facesOf(mesh, state.selection, faces);
    if (faces.empty()) {
        for (u32 f = 0; f < mesh.faceCount(); ++f) faces.push(f);
    }
    if (s.tool == ModelTool::Pack) {
        geometry::packUvs(mesh);
        return;
    }
    if (s.tool == ModelTool::Unwrap) {
        EditableMesh part = geometry::copyFaces(mesh, faces); // with the corners in the same order
        geometry::UnwrapSettings unwrap;
        unwrap.maxChartAngle = clamp(s.amount, 1.0f, 180.0f) * kDegreesToRadians;
        geometry::unwrapUvs(part, unwrap);
        for (u32 i = 0; i < faces.size() && i < part.faceCount(); ++i) {
            for (u32 c = 0; c < mesh.faceSize(faces[i]); ++c) mesh.setUv(mesh.faceHalfEdge(faces[i]) + c, part.uv(part.faceHalfEdge(i) + c));
        }
        return;
    }
    const f32 per = 1.0f / max(s.amount, 1e-4f); // tiles per meter
    Aabb box = Aabb::empty();
    for (const u32 f : faces) {
        for (u32 c = 0; c < mesh.faceSize(f); ++c) box.expand(mesh.position(mesh.faceVertex(f, c)));
    }
    for (const u32 f : faces) {
        const Vec3 n = mesh.faceNormal(f), a = abs(n);
        const u32 along = s.projection == UvProjection::Box ? (a.x >= a.y && a.x >= a.z ? 0u : a.y >= a.z ? 1u : 2u) : static_cast<u32>(s.projection);
        const Vec3 middle = mesh.faceCenter(f) - box.center();
        const f32 around = atan2(middle.x, middle.z);
        for (u32 c = 0; c < mesh.faceSize(f); ++c) {
            const Vec3 p = mesh.position(mesh.faceVertex(f, c)), q = p - box.center();
            Vec2 uv;
            if (along <= 2) {
                // Upright and not mirrored, seen from outside
                const f32 side = along == 0 ? n.x : along == 1 ? n.y : n.z;
                const f32 sign = side < 0.0f ? -1.0f : 1.0f;
                uv = along == 0 ? Vec2{-p.z * sign, -p.y} : along == 1 ? Vec2{p.x, p.z * sign} : Vec2{p.x * sign, -p.y};
                uv = uv * per;
            } else {
                // The seam goes where the face is, so that none is torn across the whole picture
                f32 angle = length(Vec2{q.x, q.z}) < 1e-6f ? around : atan2(q.x, q.z);
                while (angle - around > kPi) angle -= kTwoPi;
                while (angle - around < -kPi) angle += kTwoPi;
                const Vec3 size = box.size();
                uv.x = 0.5f + angle / kTwoPi;
                uv.y = s.projection == UvProjection::Cylinder ? 1.0f - (p.y - box.min.y) / max(size.y, 1e-6f) : acos(clamp(q.y / max(length(q), 1e-6f), -1.0f, 1.0f)) / kPi;
            }
            mesh.setUv(mesh.faceHalfEdge(f) + c, uv);
        }
    }
}

bool ModelWork::apply(ModelState& state, const ToolSettings& s) {
    EditableMesh& mesh = state.model.mesh;
    ModelSelection& selection = state.selection;
    Array<u32> faces, edges, vertices;
    const u32 faceCount = mesh.faceCount(), vertexCount = mesh.vertexCount();
    const auto no = [&](const char* why) { return m_problem = why, false; };
    // The selected edges after a tool that made new faces or vertices
    const auto edgesWhere = [&](auto&& chosen) {
        Array<u32> found;
        for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
            if (chosen(h)) found.push(h);
        }
        setEdges(mesh, found, selection);
    };
    switch (s.tool) {
    case ModelTool::Shape:
        mesh.append(shapeOf(s));
        selectFacesFrom(state, faceCount);
        return true;
    case ModelTool::Extrude: {
        if (selection.element == Element::Edge) {
            halfEdgesOf(mesh, selection, edges);
            edges.removeIf([&](u32 h) { return !mesh.isBoundaryEdge(h); });
            if (!edges.empty()) {
                const Array<u32> made = geometry::extrudeEdges(mesh, edges, s.amount);
                Array<u32> outer;
                for (const u32 f : made) outer.push(mesh.faceHalfEdge(f) + 2); // between the two copies
                setEdges(mesh, outer, selection);
                return true;
            }
        }
        facesOf(mesh, selection, faces);
        if (faces.empty()) return no("Select faces, or edges at a hole");
        if (s.each) geometry::insetFaces(mesh, faces, 0.0f, s.amount);
        else geometry::extrudeFaces(mesh, faces, s.amount);
        mesh.removeUnusedVertices();
        selection = {};
        selection.items = move(faces);
        return true;
    }
    case ModelTool::Inset:
        facesOf(mesh, selection, faces);
        if (faces.empty()) return no("Select faces");
        geometry::insetFaces(mesh, faces, s.amount, s.depth);
        selection = {};
        selection.items = move(faces);
        return true;
    case ModelTool::Bevel:
        halfEdgesOf(mesh, selection, edges);
        if (edges.empty()) return no("Select edges");
        geometry::bevelEdges(mesh, edges, max(s.amount, 1e-5f));
        if (mesh.faceCount() == faceCount) return no("Only edges between two faces that do not end at a hole can be beveled");
        edgesWhere([&](u32 h) { return mesh.face(h) >= faceCount; });
        return true;
    case ModelTool::LoopCut: {
        halfEdgesOf(mesh, selection, edges);
        if (selection.element != Element::Edge || edges.empty()) return no("Select an edge that the cut goes across");
        u32 a = mesh.origin(edges.back());
        const u32 b = mesh.target(edges.back()), count = clamp(s.count, 1u, 64u);
        for (u32 i = 0; i < count; ++i) {
            const f32 t = count == 1 ? clamp(s.amount, 0.001f, 0.999f) : 1.0f / static_cast<f32>(count + 1 - i);
            const u32 before = mesh.vertexCount(), h = mesh.findHalfEdge(a, b);
            if (h == kNone || geometry::loopCut(mesh, h, t) == 0) break;
            // What is left of the edge begins at the new vertex between its ends
            for (u32 v = before; v < mesh.vertexCount(); ++v) {
                if (mesh.findHalfEdge(a, v) == kNone || mesh.findHalfEdge(v, b) == kNone) continue;
                a = v;
                break;
            }
        }
        if (mesh.vertexCount() == vertexCount) return no("There is no ring of quads across this edge");
        // Those along the cuts, not between them
        const Array<u32> original = [&] {
            Array<u32> list;
            for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
                if (mesh.origin(h) >= vertexCount && mesh.target(h) >= vertexCount) list.push(h);
            }
            return list;
        }();
        const u32 perCut = (mesh.vertexCount() - vertexCount) / count;
        edgesWhere([&](u32 h) { return mesh.origin(h) >= vertexCount && mesh.target(h) >= vertexCount && (mesh.origin(h) - vertexCount) / max(perCut, 1u) == (mesh.target(h) - vertexCount) / max(perCut, 1u); });
        if (selection.edges.empty()) setEdges(mesh, original, selection);
        return true;
    }
    case ModelTool::Bridge:
        if (selection.element == Element::Face) {
            if (selection.items.size() != 2) return no("Select two faces, or the edges of two holes");
            if (!geometry::bridgeFaces(mesh, selection.items[0], selection.items[1])) return no("Both need the same number of corners");
        } else {
            halfEdgesOf(mesh, selection, edges);
            Array<Array<u32>> loops;
            geometry::boundaryLoops(mesh, loops);
            Array<u32> chosen;
            for (u32 l = 0; l < loops.size(); ++l) {
                bool ours = false;
                for (u32 i = 0; i < loops[l].size(); ++i) {
                    const ModelEdge edge = ModelEdge::of(loops[l][i], loops[l][(i + 1) % loops[l].size()]);
                    for (const u32 h : edges) ours = ours || ModelEdge::of(mesh.origin(h), mesh.target(h)) == edge;
                }
                if (ours) chosen.push(l);
            }
            if (chosen.size() != 2) return no("Select two faces, or the edges of two holes");
            if (!geometry::bridgeLoops(mesh, loops[chosen[0]], loops[chosen[1]])) return no("Both need the same number of corners");
        }
        mesh.removeUnusedVertices();
        selection = {};
        return true;
    case ModelTool::Fill:
        if (selection.element == Element::Vertex && selection.items.size() >= 3) {
            if (geometry::makeFace(mesh, selection.items, s.size) == kNone) return no("These vertices are all on one line");
        } else {
            halfEdgesOf(mesh, selection, edges);
            if (selection.element != Element::Edge || edges.empty()) {
                edges.clear();
                for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) edges.push(h);
            }
            for (const u32 h : edges) geometry::fillHole(mesh, h); // half-edges of what was there keep their numbers
        }
        if (mesh.faceCount() == faceCount) return no("There is no hole here");
        selectFacesFrom(state, faceCount);
        return true;
    case ModelTool::Merge: {
        verticesOf(mesh, selection, vertices);
        if (vertices.size() < 2) return no("Select two vertices or more");
        Vec3 center{};
        for (const u32 v : vertices) center += mesh.position(v);
        center = center / static_cast<f32>(vertices.size());
        geometry::mergeVertices(mesh, vertices);
        selection = {};
        selection.element = Element::Vertex;
        u32 nearest = kNone;
        for (u32 v = 0; v < mesh.vertexCount(); ++v) {
            if (nearest == kNone || distanceSquared(mesh.position(v), center) < distanceSquared(mesh.position(nearest), center)) nearest = v;
        }
        if (nearest != kNone) selection.items.push(nearest);
        return true;
    }
    case ModelTool::Weld:
        geometry::weldVertices(mesh, max(s.amount, 0.0f));
        selection = {.element = selection.element, .items = {}, .edges = {}};
        return true;
    case ModelTool::Mirror: {
        const Vec3 axes[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        geometry::mirror(mesh, axes[min(s.axis, 2u)], s.amount);
        selection = {.element = selection.element, .items = {}, .edges = {}};
        return true;
    }
    case ModelTool::Flip:
        facesOf(mesh, selection, faces);
        if (faces.empty()) mesh.flipFaces();
        else geometry::flipFaces(mesh, faces);
        return true;
    case ModelTool::Delete: {
        if (selection.empty()) return no("Nothing is selected");
        if (selection.element == Element::Face) {
            faces = selection.items;
        } else {
            const Array<u8> in = marks(vertexCount, selection.items);
            HashSet<u64> chosen;
            for (const ModelEdge edge : selection.edges) chosen.insert(keyOf(edge));
            for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
                if (selection.element == Element::Vertex ? in[mesh.origin(h)] != 0 : chosen.contains(keyOf(ModelEdge::of(mesh.origin(h), mesh.target(h))))) faces.push(mesh.face(h));
            }
        }
        mesh.removeFaces(faces);
        mesh.removeUnusedVertices();
        selection = {.element = selection.element, .items = {}, .edges = {}};
        return true;
    }
    case ModelTool::Dissolve:
        if (selection.element == Element::Vertex) {
            const Array<u8> in = marks(vertexCount, selection.items);
            for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
                if (in[mesh.origin(h)] || in[mesh.target(h)]) edges.push(h);
            }
        } else if (selection.element == Element::Face) {
            const Array<u8> in = marks(faceCount, selection.items);
            for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
                if (in[mesh.face(h)] && mesh.twin(h) != kNone && in[mesh.face(mesh.twin(h))]) edges.push(h);
            }
        } else {
            halfEdgesOf(mesh, selection, edges);
        }
        if (geometry::dissolveEdges(mesh, edges) == 0) return no("Select edges between two faces");
        selection = {.element = selection.element, .items = {}, .edges = {}};
        return true;
    case ModelTool::Duplicate:
        facesOf(mesh, selection, faces);
        if (faces.empty()) return no("Select faces");
        mesh.append(geometry::copyFaces(mesh, faces));
        selectFacesFrom(state, faceCount);
        return true;
    case ModelTool::Subdivide: {
        const u32 levels = clamp(s.count, 1u, geometry::EditableModel::kMaxSubdivisions);
        if ((static_cast<u64>(mesh.halfEdgeCount()) << (2 * (levels - 1))) > geometry::EditableModel::kMaxFaces) return no("That would be too many faces");
        mesh = geometry::subdivideCatmullClark(mesh, levels);
        selection = {.element = selection.element, .items = {}, .edges = {}};
        return true;
    }
    case ModelTool::Boolean: return applyBoolean(state, s);
    case ModelTool::Shading:
    case ModelTool::Material:
        facesOf(mesh, selection, faces);
        if (faces.empty() && s.tool == ModelTool::Material) return no("Select faces");
        if (faces.empty()) {
            for (u32 f = 0; f < faceCount; ++f) faces.push(f);
        }
        for (const u32 f : faces) s.tool == ModelTool::Shading ? mesh.setFaceSmooth(f, s.each) : mesh.setFaceMaterial(f, s.material);
        return true;
    case ModelTool::Origin: {
        if (vertexCount == 0) return no("There is nothing yet");
        const Aabb box = mesh.bounds();
        const Vec3 by = s.each ? box.center() : Vec3{box.center().x, box.min.y, box.center().z};
        for (u32 v = 0; v < vertexCount; ++v) mesh.setPosition(v, mesh.position(v) - by);
        return true;
    }
    case ModelTool::Unwrap:
    case ModelTool::Project:
    case ModelTool::Pack:
        if (faceCount == 0) return no("There is nothing yet");
        applyUvs(state, s);
        return true;
    default: return false;
    }
}

bool ModelWork::run(const ToolSettings& settings) {
    if (m_moving) endMove();
    m_problem.clear();
    ModelState next = m_history.now();
    if (!apply(next, settings)) return false;
    m_history.push(move(next), toolName(settings.tool));
    changed();
    m_last = settings;
    m_lastValid = true;
    return true;
}

bool ModelWork::again(const ToolSettings& settings) {
    if (!m_lastValid || m_moving) return false;
    m_history.undo();
    if (run(settings)) return true;
    m_history.redo(); // it stays as it was
    return false;
}

// --- Moving --------------------------------------------------------------------------------------------------------------------------

void ModelWork::beginMove() {
    if (m_moving) endMove();
    selectedVertices(m_movedVertices);
    m_moveStart.clear();
    for (const u32 v : m_movedVertices) m_moveStart.push(mesh().position(v));
    m_moving = !m_movedVertices.empty();
    m_moved = false;
}

void ModelWork::moveBy(const GizmoChange& change) {
    if (!m_moving) return;
    if (!m_moved) {
        m_history.push(m_history.now(), "Move");
        changed();
        m_moved = true;
    }
    EditableMesh& mesh = m_history.current().model.mesh;
    for (u32 i = 0; i < m_movedVertices.size(); ++i) mesh.setPosition(m_movedVertices[i], change.apply(Transform::fromTranslation(m_moveStart[i])).translation);
    ++m_version;
}

void ModelWork::endMove() { m_moving = false; }

void ModelWork::cancelMove() {
    if (m_moving && m_moved) m_history.undo(), changed();
    m_moving = false;
}

void ModelWork::setSelectedVertex(Vec3 position) {
    Array<u32> vertices;
    selectedVertices(vertices);
    if (vertices.size() != 1) return;
    ModelState next = m_history.now();
    next.model.mesh.setPosition(vertices[0], position);
    m_history.push(move(next), "Move", 0x5645000000000000ull + vertices[0]);
    changed();
}

// --- Other changes -----------------------------------------------------------------------------------------------------------------------

void ModelWork::setProperties(const geometry::EditableModel& like, StringView label, u64 merge) {
    ModelState next = m_history.now();
    next.model.materials = like.materials;
    next.model.smoothing = like.smoothing;
    next.model.subdivisions = like.subdivisions;
    m_history.push(move(next), label, merge);
    changed();
}

void ModelWork::removeMaterial(u32 material) {
    if (material >= model().materials.size() || model().materials.size() < 2) return;
    ModelState next = m_history.now();
    next.model.materials.removeAt(material);
    EditableMesh& mesh = next.model.mesh;
    for (u32 f = 0; f < mesh.faceCount(); ++f) {
        const u32 now = mesh.faceMaterial(f);
        if (now == material) mesh.setFaceMaterial(f, 0);
        else if (now > material) mesh.setFaceMaterial(f, now - 1);
    }
    m_history.push(move(next), "Remove a material");
    changed();
}

void ModelWork::transformUvs(Span<const u32> corners, Vec2 around, Vec2 moved, f32 turn, Vec2 scale, StringView label, u64 merge) {
    ModelState next = m_history.now();
    const f32 c = cos(turn), s = sin(turn);
    for (const u32 h : corners) {
        if (h >= next.model.mesh.halfEdgeCount()) continue;
        const Vec2 p = (next.model.mesh.uv(h) - around) * scale;
        next.model.mesh.setUv(h, around + moved + Vec2{p.x * c - p.y * s, p.x * s + p.y * c});
    }
    m_history.push(move(next), label, merge);
    changed();
}

// --- Rays --------------------------------------------------------------------------------------------------------------------------------

void ModelWork::prepareRays() {
    if (m_rayVersion == m_version) return;
    m_rayVersion = m_version;
    m_triangles.clear();
    m_triangleFace.clear();
    Array<Vec3> points;
    Array<u32> parts;
    for (u32 f = 0; f < mesh().faceCount(); ++f) {
        const u32 n = mesh().faceSize(f);
        if (n == 3) {
            for (u32 i = 0; i < 3; ++i) m_triangles.push(mesh().faceVertex(f, i));
            m_triangleFace.push(f);
            continue;
        }
        points.clear();
        parts.clear();
        for (u32 i = 0; i < n; ++i) points.push(mesh().position(mesh().faceVertex(f, i)));
        geometry::triangulatePolygon(points, parts);
        for (u32 i = 0; i < parts.size(); ++i) {
            m_triangles.push(mesh().faceVertex(f, parts[i]));
            if (i % 3 == 2) m_triangleFace.push(f);
        }
    }
    if (!m_triangles.empty()) geometry::buildTriangleBvh(m_bvh, mesh().positions(), m_triangles);
}

bool ModelWork::raycast(const Ray& ray, u32& face, f32& distance) {
    prepareRays();
    geometry::RayHit hit;
    if (m_triangles.empty() || !geometry::raycastTriangles(m_bvh, mesh().positions(), m_triangles, ray.origin, ray.direction, 1e6f, hit)) return false;
    face = m_triangleFace[hit.triangle];
    distance = hit.t;
    return true;
}

bool ModelWork::visible(Vec3 point, Vec3 eye, bool flat, Vec3 ahead) {
    prepareRays();
    if (m_triangles.empty()) return true;
    const Vec3 origin = flat ? point - ahead * 1000.0f : eye;
    const f32 way = length(point - origin);
    if (way < 1e-5f) return true;
    geometry::RayHit hit;
    return !geometry::raycastTriangles(m_bvh, mesh().positions(), m_triangles, origin, (point - origin) / way, way * 0.9995f - 1e-4f, hit);
}

} // namespace nt::editor
