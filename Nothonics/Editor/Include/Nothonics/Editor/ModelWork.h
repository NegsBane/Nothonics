#pragma once

// A model while it is made: its polygons, what of them is selected, and all that can be done with that. Needs no window and
// no picture; ModelEditor is what the user sees of it.

#include <Nothonics/Editor/Gizmo.h>
#include <Nothonics/Editor/History.h>
#include <Nothonics/Geometry/Boolean.h>
#include <Nothonics/Geometry/Bvh.h>
#include <Nothonics/Geometry/EditableModel.h>

namespace nt::editor {

enum class Element : u8 { Vertex, Edge, Face };

struct ModelEdge {
    u32 a = 0, b = 0; // a < b
    static ModelEdge of(u32 x, u32 y) { return x < y ? ModelEdge{x, y} : ModelEdge{y, x}; }
    bool operator==(const ModelEdge&) const = default;
};

struct ModelSelection {
    Element element = Element::Face;
    Array<u32> items;       // vertices or faces
    Array<ModelEdge> edges; // with Element::Edge
    bool empty() const { return items.empty() && edges.empty(); }
    u32 size() const { return items.size() + edges.size(); }
};

struct ModelState {
    geometry::EditableModel model;
    ModelSelection selection;
    u64 bytes() const { return static_cast<u64>(model.mesh.vertexCount()) * 16 + model.mesh.halfEdgeCount() * 20ull + model.mesh.faceCount() * 9ull + selection.size() * 8ull + 256; }
};

enum class ModelShape : u8 { Box, Sphere, Ball, Cylinder, Cone, Torus, Capsule, Plane };
enum class ModelTool : u8 {
    Shape, Extrude, Inset, Bevel, LoopCut, Bridge, Fill, Merge, Weld, Mirror, Flip, Delete, Dissolve, Duplicate, Subdivide, Boolean,
    Shading, Material, Origin, Unwrap, Project, Pack
};
enum class UvProjection : u8 { X, Y, Z, Box, Cylinder, Sphere };

// What a tool does; each uses some of them.
struct ToolSettings {
    ModelTool tool = ModelTool::Extrude;
    ModelShape shape = ModelShape::Box;
    Vec3 size{1, 1, 1};
    Vec3 place{0, 0, 0};   // of the bottom of a shape
    u32 segments = 24;
    f32 amount = 0.25f;    // meters; degrees for Unwrap; the share of the edge for LoopCut
    f32 depth = 0.0f;
    u32 count = 1;
    u32 axis = 0;          // x, y, z
    bool each = false;     // faces one by one, not as a region; Origin: the middle, not the bottom; Shading: smooth
    u32 material = 0;
    geometry::BooleanOp op = geometry::BooleanOp::Subtract;
    UvProjection projection = UvProjection::Box;

    static ToolSettings of(ModelTool tool); // that make sense to begin with
};
const char* toolName(ModelTool tool);

class ModelWork {
public:
    void reset(geometry::EditableModel model);
    const geometry::EditableModel& model() const { return m_history.now().model; }
    const geometry::EditableMesh& mesh() const { return model().mesh; }
    History<ModelState>& history() { return m_history; }
    const History<ModelState>& history() const { return m_history; }
    void undo();
    void redo();
    // Go up when the model or the selection changes
    u32 version() const { return m_version; }
    u32 selectionVersion() const { return m_selectionVersion; }

    // --- Selection ------------------------------------------------------------------------------------------------------
    const ModelSelection& selection() const { return m_history.now().selection; }
    void setElement(Element element); // selects what belongs to that which was selected
    enum class Pick : u8 { Only, Add, Toggle };
    void select(u32 item, Pick pick = Pick::Only); // a vertex or face; kNone with Only: nothing
    void select(ModelEdge edge, Pick pick = Pick::Only);
    void select(ModelSelection selection);
    void selectAll();
    void invertSelection();
    void growSelection();
    void shrinkSelection();
    void selectConnected();
    void selectLoop(bool ring);      // of the last selected edge
    void selectMaterial(u32 material);
    void selectedVertices(Array<u32>& out) const; // sorted
    void selectedFaces(Array<u32>& out) const;    // faces with all of their corners selected
    void selectedHalfEdges(Array<u32>& out) const;
    // The middle of the selection; `turned`: with the normal of what is selected as y
    Transform pivot(bool turned) const;

    // --- Tools. Each is one step to undo. -------------------------------------------------------------------------------
    bool run(const ToolSettings& settings); // false: problem() says why, and nothing has changed
    // The last tool once more in place of what it did: while its settings are changed. Null: something else happened since
    const ToolSettings* last() const { return m_lastValid ? &m_last : nullptr; }
    bool again(const ToolSettings& settings);
    const String& problem() const { return m_problem; }

    // --- Moving what is selected ------------------------------------------------------------------------------------------
    void beginMove();
    void moveBy(const GizmoChange& change);
    void endMove();
    void cancelMove(); // as it was
    bool moving() const { return m_moving; }
    void setSelectedVertex(Vec3 position); // of a single one

    // --- Other changes ----------------------------------------------------------------------------------------------------
    // The materials, the smoothing, the subdivisions; the polygons stay as they are.
    void setProperties(const geometry::EditableModel& like, StringView label, u64 merge = 0);
    void removeMaterial(u32 material); // its faces get the first one
    // Texture coordinates of these corners (half-edges)
    void transformUvs(Span<const u32> corners, Vec2 around, Vec2 moved, f32 turn, Vec2 scale, StringView label, u64 merge = 0);

    // --- What is under the mouse -------------------------------------------------------------------------------------------
    bool raycast(const Ray& ray, u32& face, f32& distance);
    bool visible(Vec3 point, Vec3 eye, bool flat, Vec3 ahead); // from there; flat views look ahead everywhere

private:
    bool apply(ModelState& state, const ToolSettings& settings);
    bool applyBoolean(ModelState& state, const ToolSettings& settings);
    void applyUvs(ModelState& state, const ToolSettings& settings);
    void changed();
    void selectionChanged() { ++m_selectionVersion; }
    void prepareRays();

    History<ModelState> m_history;
    ToolSettings m_last;
    bool m_lastValid = false;
    String m_problem;
    u32 m_version = 1, m_selectionVersion = 1;

    bool m_moving = false, m_moved = false;
    Array<u32> m_movedVertices;
    Array<Vec3> m_moveStart;

    // For rays
    u32 m_rayVersion = 0;
    geometry::Bvh m_bvh;
    Array<u32> m_triangles, m_triangleFace;
};

} // namespace nt::editor
