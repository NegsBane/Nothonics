#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Editor/ModelEditor.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Geometry/Uv.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

namespace nt::editor {

using geometry::EditableMesh;
using geometry::EditableModel;
using geometry::kNone;
using platform::Key;
using ui::Color;
using ui::Rect;

static constexpr LinearColor kChosen{1.0f, 0.45f, 0.05f, 1}, kWire{0.03f, 0.035f, 0.05f, 0.85f};

String newModel() {
    EditableModel model;
    model.mesh = geometry::makeCube();
    for (u32 v = 0; v < model.mesh.vertexCount(); ++v) model.mesh.setPosition(v, model.mesh.position(v) + Vec3{0, 0.5f, 0});
    for (u32 f = 0; f < model.mesh.faceCount(); ++f) model.mesh.setFaceSmooth(f, false);
    model.materials.emplace().name = "Material";
    return geometry::writeEditableModel(model);
}

ModelEditor::~ModelEditor() = default;
void ModelEditor::dispose() { deleteObject(heapAllocator(), this); }

bool ModelEditor::read(Span<const u8> file, String* error) {
    EditableModel model;
    if (!geometry::readEditableModel(file, model, error)) return false;
    if (model.materials.empty()) model.materials.emplace().name = "Material";
    work.reset(move(model));
    m_uvCorners.clear();
    return true;
}

bool ModelEditor::write(Array<u8>& file, String*) {
    const String text = geometry::writeEditableModel(work.model());
    file.resize(text.size());
    __builtin_memcpy(file.data(), text.cStr(), text.size());
    return true;
}

Aabb ModelEditor::bounds() const {
    Array<u32> chosen;
    work.selectedVertices(chosen);
    if (chosen.empty()) return work.mesh().vertexCount() > 0 ? work.mesh().bounds() : Aabb{{-1, 0, -1}, {1, 1, 1}};
    Aabb box = Aabb::empty();
    for (const u32 v : chosen) box.expand(work.mesh().position(v));
    return box;
}

// --- On the stage ----------------------------------------------------------------------------------------------------------------

void ModelEditor::show() {
    m_entity = m_stage.world().create(ecs::LocalTransform{});
    m_seenVersion = 0;
}

void ModelEditor::releaseMeshes() {
    if (m_stage.headless()) return;
    render::Scene& scene = m_stage.engine().scene();
    if (m_mesh != render::kInvalidMesh) scene.meshes().remove(m_mesh);
    m_mesh = render::kInvalidMesh;
}

void ModelEditor::hide() {
    dropUvImage();
    if (m_stage.world().alive(m_entity)) m_stage.world().destroy(m_entity);
    if (!m_stage.headless()) {
        m_stage.update(0.0); // which lets go of the materials
        for (const render::MaterialId id : m_own) m_stage.engine().scene().removeMaterial(id);
    }
    releaseMeshes();
    m_own.clear();
    m_files.clear();
    m_entity = {};
}

void ModelEditor::rebuild() {
    m_seenVersion = work.version();
    if (m_stage.headless()) return;
    render::Scene& scene = m_stage.engine().scene();
    geometry::ModelData data;
    geometry::makeModelData(work.model(), data);
    const render::MeshId before = m_mesh;
    m_mesh = data.meshes[0].indices.empty() ? render::kInvalidMesh : scene.addMesh(data.meshes[0], "Edited model");
    runtime::MeshRenderer shown;
    shown.mesh = m_mesh;
    m_files.resize(data.materials.size());
    while (m_own.size() < data.materials.size()) m_own.push(scene.addMaterial({}));
    for (u32 i = 0; i < data.materials.size(); ++i) {
        const geometry::MaterialInfo& info = data.materials[i];
        render::MaterialDesc desc;
        desc.baseColor = info.baseColor;
        desc.metallic = info.metallic;
        desc.roughness = info.roughness;
        scene.setMaterial(m_own[i], desc);
        if (info.file.empty()) m_files[i] = {};
        else if (m_files[i].path() != info.file.view()) m_files[i] = m_stage.engine().assets().load<runtime::RenderMaterial>(info.file.view());
        shown.materials.push(m_own[i]);
    }
    ecs::World& world = m_stage.world();
    if (m_mesh == render::kInvalidMesh) world.remove<runtime::MeshRenderer>(m_entity);
    else world.add(m_entity, move(shown));
    if (before != render::kInvalidMesh) scene.meshes().remove(before);
}

void ModelEditor::update(f64 deltaSeconds) {
    m_time += deltaSeconds;
    if (m_seenVersion != work.version()) rebuild();
    const render::Camera camera = view.camera();
    m_eye = camera.position;
    m_ahead = camera.forward();
    m_flat = view.kind != ViewKind::Perspective;
    if (m_stage.headless()) return;
    // Those from files take their place when they are there
    if (auto* shown = m_stage.world().getMut<runtime::MeshRenderer>(m_entity)) {
        for (u32 i = 0; i < shown->materials.size() && i < m_files.size(); ++i) {
            const runtime::RenderMaterial* const file = m_files[i].get();
            shown->materials[i] = file && file->id != render::kInvalidId ? file->id : m_own[i];
        }
    }
    drawLines();
}

void ModelEditor::drawLines() {
    render::DebugDraw& lines = m_stage.engine().debugDraw();
    const EditableMesh& mesh = work.mesh();
    const bool depth = !m_xray;
    // A little nearer than the surface that they lie on
    const auto near = [&](Vec3 p) { return m_flat ? p - m_ahead * 0.01f : p + (m_eye - p) * 0.003f; };
    const auto edgeOf = [&](u32 h, LinearColor color, bool tested) { lines.line(near(mesh.position(mesh.origin(h))), near(mesh.position(mesh.target(h))), color, 0.0f, tested); };
    const ModelSelection& chosen = work.selection();
    static constexpr u32 kMostLines = 250000;
    if ((m_wire || chosen.element != Element::Face || work.model().subdivisions > 0) && mesh.halfEdgeCount() < kMostLines * 2) {
        LinearColor color = kWire;
        if (m_xray) color.a = 0.35f;
        for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
            const u32 twin = mesh.twin(h);
            if (twin != kNone && twin < h) continue;
            edgeOf(h, twin == kNone ? LinearColor{0.85f, 0.15f, 0.2f, 1} : color, depth); // open ones in red
        }
    }
    if (chosen.element == Element::Face) {
        Array<Vec3> points;
        Array<u32> triangles;
        u32 drawn = 0;
        for (const u32 f : chosen.items) {
            const u32 n = mesh.faceSize(f);
            if ((drawn += n) > 200000) break;
            points.clear();
            triangles.clear();
            for (u32 i = 0; i < n; ++i) points.push(near(mesh.position(mesh.faceVertex(f, i))));
            geometry::triangulatePolygon(points, triangles);
            for (u32 i = 0; i + 2 < triangles.size(); i += 3) lines.triangle(points[triangles[i]], points[triangles[i + 1]], points[triangles[i + 2]], {kChosen.r, kChosen.g, kChosen.b, 0.45f}, 0.0f, depth);
            for (u32 i = 0; i < n; ++i) edgeOf(mesh.faceHalfEdge(f) + i, kChosen, depth);
        }
    } else if (chosen.element == Element::Edge) {
        for (const ModelEdge edge : chosen.edges) lines.line(near(near(mesh.position(edge.a))), near(near(mesh.position(edge.b))), kChosen, 0.0f, depth);
    } else {
        // Little squares toward the eye
        const render::Camera camera = view.camera();
        const auto point = [&](u32 v, LinearColor color, f32 pixels) {
            const Vec3 p = near(near(mesh.position(v)));
            const f32 size = view.unitsPerPixel(p) * pixels * view.scale;
            const Vec3 x = camera.right() * size, y = camera.up() * size;
            lines.triangle(p - x - y, p + x - y, p + x + y, color, 0.0f, depth);
            lines.triangle(p - x - y, p + x + y, p - x + y, color, 0.0f, depth);
        };
        if (mesh.vertexCount() < 40000) {
            for (u32 v = 0; v < mesh.vertexCount(); ++v) point(v, {0.05f, 0.06f, 0.09f, 1}, 2.2f);
        }
        for (u32 i = 0; i < min(chosen.items.size(), 40000u); ++i) point(chosen.items[i], kChosen, 3.2f);
    }
}

// --- The mouse ---------------------------------------------------------------------------------------------------------------------

u32 ModelEditor::vertexAt(Vec2 mouse) {
    u32 best = kNone;
    f32 nearest = 12.0f * view.scale;
    for (u32 v = 0; v < work.mesh().vertexCount(); ++v) {
        Vec2 at;
        const Vec3 p = work.mesh().position(v);
        if (!view.project(p, at)) continue;
        const f32 distance = length(at - mouse);
        if (distance >= nearest || (!m_xray && !work.visible(p, m_eye, m_flat, m_ahead))) continue;
        nearest = distance;
        best = v;
    }
    return best;
}

bool ModelEditor::edgeAt(Vec2 mouse, ModelEdge& edge) {
    const EditableMesh& mesh = work.mesh();
    f32 nearest = 10.0f * view.scale;
    bool found = false;
    Array<Vec2> pixels;
    Array<u8> there;
    for (u32 v = 0; v < mesh.vertexCount(); ++v) there.push(view.project(mesh.position(v), pixels.emplace()) ? 1 : 0);
    for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
        const u32 a = mesh.origin(h), b = mesh.target(h);
        if (!there[a] || !there[b] || (mesh.twin(h) != kNone && mesh.twin(h) < h)) continue;
        const Vec2 along = pixels[b] - pixels[a];
        const f32 t = clamp(dot(mouse - pixels[a], along) / max(lengthSquared(along), 1e-6f), 0.0f, 1.0f);
        const f32 distance = length(pixels[a] + along * t - mouse);
        if (distance >= nearest || (!m_xray && !work.visible(lerp(mesh.position(a), mesh.position(b), clamp(t, 0.02f, 0.98f)), m_eye, m_flat, m_ahead))) continue;
        nearest = distance;
        edge = ModelEdge::of(a, b);
        found = true;
    }
    return found;
}

void ModelEditor::click(Vec2 mouse, u8 modifiers) {
    const bool add = modifiers & (platform::kModifierShift | platform::kModifierControl);
    const bool twice = m_time - m_lastClick < 0.35 && length(mouse - m_lastClickAt) < 5.0f * view.scale;
    m_lastClick = twice ? -1.0 : m_time;
    m_lastClickAt = mouse;
    const ModelWork::Pick pick = add ? ModelWork::Pick::Toggle : ModelWork::Pick::Only;
    const Ray ray = view.ray(mouse);
    f32 distance = 0.0f;
    u32 face = kNone;
    switch (work.selection().element) {
    case Element::Vertex:
        if (const u32 v = vertexAt(mouse); v != kNone || !add) work.select(v, pick);
        break;
    case Element::Edge: {
        ModelEdge edge;
        if (edgeAt(mouse, edge)) {
            // Again: the whole loop of it
            work.select(edge, twice ? ModelWork::Pick::Add : pick);
            if (twice) work.selectLoop(false);
        } else if (!add) {
            work.select(kNone);
        }
        return;
    }
    case Element::Face:
        if (work.raycast(ray, face, distance)) work.select(face, twice ? ModelWork::Pick::Add : pick);
        else if (!add) work.select(kNone);
        break;
    }
    if (twice && !work.selection().empty()) work.selectConnected();
}

void ModelEditor::selectBox(Vec2 from, Vec2 to, bool add) {
    const Rect box{min(from, to), max(from, to)};
    const EditableMesh& mesh = work.mesh();
    Array<u8> in;
    for (u32 v = 0; v < mesh.vertexCount(); ++v) {
        Vec2 at;
        const Vec3 p = mesh.position(v);
        in.push(view.project(p, at) && box.contains(at) && (m_xray || work.visible(p, m_eye, m_flat, m_ahead)) ? 1 : 0);
    }
    ModelSelection next;
    next.element = work.selection().element;
    if (add) next = work.selection();
    if (next.element == Element::Vertex) {
        for (u32 v = 0; v < in.size(); ++v) {
            if (in[v]) next.items.push(v);
        }
    } else if (next.element == Element::Edge) {
        for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
            if (in[mesh.origin(h)] && in[mesh.target(h)]) next.edges.push(ModelEdge::of(mesh.origin(h), mesh.target(h)));
        }
    } else {
        for (u32 f = 0; f < mesh.faceCount(); ++f) {
            Vec2 at;
            const Vec3 center = mesh.faceCenter(f);
            if (view.project(center, at) && box.contains(at) && (m_xray || work.visible(center + mesh.faceNormal(f) * 1e-4f, m_eye, m_flat, m_ahead))) next.items.push(f);
        }
    }
    // Each once
    HashSet<u64> known;
    next.items.removeIf([&](u32 i) { return !known.insert(i); });
    known.clear();
    next.edges.removeIf([&](ModelEdge edge) { return !known.insert((static_cast<u64>(edge.a) << 32) | edge.b); });
    work.select(move(next));
}

bool ModelEditor::press(Vec2 mouse, u8 modifiers) {
    m_mouse = m_pressed = mouse;
    m_modifiers = modifiers;
    m_moved = false;
    if (!work.selection().empty() && m_gizmo.begin(view, mouse, tools->mode, work.pivot(tools->local))) {
        // With Shift something new is pulled out, once the mouse moves
        m_pulls = (modifiers & platform::kModifierShift) && work.selection().element != Element::Vertex;
        if (!m_pulls) work.beginMove();
        return true;
    }
    m_box = true;
    return true;
}

void ModelEditor::drag(Vec2 mouse, u8 modifiers) {
    m_mouse = mouse;
    if (!m_moved && length(mouse - m_pressed) < 3.0f * view.scale) return;
    m_moved = true;
    if (!m_gizmo.held()) return;
    if (m_pulls) {
        ToolSettings settings = ToolSettings::of(ModelTool::Extrude);
        settings.amount = 0.0f;
        m_pulls = false;
        if (!work.run(settings)) m_work.say(work.problem());
        work.beginMove();
    }
    GizmoSnap snap = tools->snap;
    if (modifiers & platform::kModifierControl) snap.on = !snap.on;
    work.moveBy(m_gizmo.drag(mouse, snap));
}

void ModelEditor::release(Vec2 mouse, u8) {
    m_mouse = mouse;
    if (m_gizmo.held()) {
        m_gizmo.end();
        work.endMove();
    } else if (m_box) {
        if (m_moved) selectBox(m_pressed, mouse, m_modifiers & (platform::kModifierShift | platform::kModifierControl));
        else click(mouse, m_modifiers);
    }
    m_box = m_moved = m_pulls = false;
}

void ModelEditor::cancel() {
    if (m_gizmo.held()) work.cancelMove();
    m_gizmo.end();
    m_box = m_moved = m_pulls = false;
}

void ModelEditor::run(const ToolSettings& settings) {
    if (!work.run(settings)) m_work.say(work.problem());
}

bool ModelEditor::key(Key key, u8 modifiers) {
    const bool control = modifiers & platform::kModifierControl, shift = modifiers & platform::kModifierShift, alt = modifiers & platform::kModifierAlt;
    if (control) {
        switch (key) {
        case Key::A: work.selectAll(); return true;
        case Key::I: work.invertSelection(); return true;
        case Key::D: run(ModelTool::Duplicate); return true;
        case Key::B: run(ModelTool::Bevel); return true;
        case Key::R: run(ModelTool::LoopCut); return true;
        case Key::E: run(ModelTool::Extrude); return true;
        default: return false;
        }
    }
    switch (key) {
    case Key::Num1: work.setElement(Element::Vertex); return true;
    case Key::Num2: work.setElement(Element::Edge); return true;
    case Key::Num3: work.setElement(Element::Face); return true;
    case Key::I: run(ModelTool::Inset); return true;
    case Key::M: run(ModelTool::Merge); return true;
    case Key::P: run(ModelTool::Fill); return true;
    case Key::B: run(ModelTool::Bridge); return true;
    case Key::L: alt ? work.selectLoop(shift) : work.selectConnected(); return true;
    case Key::Z: m_xray = !m_xray; return true;
    case Key::U: showUvs = !showUvs; return true;
    case Key::Period:
    case Key::NumpadAdd: work.growSelection(); return true;
    case Key::Comma:
    case Key::NumpadSubtract: work.shrinkSelection(); return true;
    case Key::Delete: run(shift ? ModelTool::Dissolve : ModelTool::Delete); return true;
    case Key::Escape: work.select(kNone); return true;
    default: return false;
    }
}

// --- What the user sees ---------------------------------------------------------------------------------------------------------------

void ModelEditor::overlay(ui::Context& ui, ui::DrawList& list) {
    if (!work.selection().empty() && !m_pulls) m_gizmo.draw(list, view, m_mouse, tools->mode, work.pivot(tools->local));
    if (m_box && m_moved) list.box({min(m_pressed, m_mouse), max(m_pressed, m_mouse)}, {.fill = ui.style().accent.faded(0.15f), .border = ui.style().accent, .borderWidth = view.scale});
    const EditableMesh& mesh = work.mesh();
    const String text = String::format("%u vertices, %u faces, %u selected%s", mesh.vertexCount(), mesh.faceCount(), work.selection().size(), mesh.isClosed() ? "" : ", with holes");
    const ui::TextStyle style{ui.fontFamily(), 13.0f * view.scale};
    const Vec2 at{view.rect.min.x + 8.0f * view.scale, view.rect.max.y - 24.0f * view.scale};
    list.text(at + Vec2{view.scale}, style, text, Color::hex(0x000000, 160));
    list.text(at, style, text, ui.style().text);
}

// Those that its tool uses
bool ModelEditor::settingsOf(ui::Context& ui, ToolSettings& s) {
    bool changed = false;
    static constexpr StringView axes[] = {"X", "Y", "Z"};
    const auto whole = [&](StringView label, u32& value, u32 low, u32 high) {
        i32 number = static_cast<i32>(value);
        if (ui.slider(label, number, static_cast<i32>(low), static_cast<i32>(high))) value = static_cast<u32>(number), changed = true;
    };
    switch (s.tool) {
    case ModelTool::Shape:
        changed |= ui.drag("Size", s.size, 0.01f);
        changed |= ui.drag("Place", s.place, 0.01f);
        if (s.shape == ModelShape::Box || s.shape == ModelShape::Plane) whole("Parts", s.count, 1, 32);
        else if (s.shape == ModelShape::Ball) whole("Fineness", s.count, 1, 5);
        else whole("Segments", s.segments, 3, 128);
        if (s.shape == ModelShape::Cylinder) whole("Parts", s.count, 1, 32);
        break;
    case ModelTool::Extrude:
        changed |= ui.drag("Distance", s.amount, 0.005f, -1e4f, 1e4f, "%.4g m");
        changed |= ui.checkbox("Each face by itself", s.each);
        break;
    case ModelTool::Inset:
        changed |= ui.drag("Width", s.amount, 0.002f, 0.0f, 1e4f, "%.4g m");
        changed |= ui.drag("Out", s.depth, 0.005f, -1e4f, 1e4f, "%.4g m");
        break;
    case ModelTool::Bevel: changed |= ui.drag("Width", s.amount, 0.001f, 0.0001f, 1e4f, "%.4g m"); break;
    case ModelTool::LoopCut:
        whole("Cuts", s.count, 1, 32);
        if (s.count == 1) changed |= ui.slider("Where", s.amount, 0.01f, 0.99f);
        break;
    case ModelTool::Weld: changed |= ui.drag("Within", s.amount, 0.0005f, 0.0f, 100.0f, "%.4g m"); break;
    case ModelTool::Mirror:
        changed |= ui.combo("Along", s.axis, axes);
        changed |= ui.drag("At", s.amount, 0.005f, -1e4f, 1e4f, "%.4g m");
        break;
    case ModelTool::Subdivide: whole("Times", s.count, 1, 3); break;
    case ModelTool::Boolean: {
        static constexpr StringView names[] = {"Both together", "Cut it out", "What both share"};
        u32 op = static_cast<u32>(s.op);
        if (ui.combo("Selected part", op, names)) s.op = static_cast<geometry::BooleanOp>(op), changed = true;
        break;
    }
    case ModelTool::Origin: changed |= ui.checkbox("In the middle, not below", s.each); break;
    case ModelTool::Unwrap: changed |= ui.slider("Angle of a chart", s.amount, 5.0f, 180.0f, "%.0f deg"); break;
    case ModelTool::Project: {
        static constexpr StringView names[] = {"From the side (x)", "From above (y)", "From the front (z)", "Box", "Cylinder", "Sphere"};
        u32 kind = static_cast<u32>(s.projection);
        if (ui.combo("How", kind, names)) s.projection = static_cast<UvProjection>(kind), changed = true;
        if (kind <= 3) changed |= ui.drag("Size of the picture", s.amount, 0.01f, 0.001f, 1e4f, "%.4g m");
        break;
    }
    default: ui.label("Nothing to set", ui.style().textDim); break;
    }
    return changed;
}

void ModelEditor::toolButtons(ui::Context& ui) {
    struct Button {
        const char* label;
        ModelTool tool;
        const char* tip;
    };
    static constexpr Button faces[] = {
        {"Extrude", ModelTool::Extrude, "Ctrl+E, or drag a handle with Shift: pulls faces out, or edges at a hole"},
        {"Inset", ModelTool::Inset, "I: a smaller face in each"},
        {"Bevel", ModelTool::Bevel, "Ctrl+B: takes the sharpness off edges"},
        {"Cut a loop", ModelTool::LoopCut, "Ctrl+R: across the selected edge, all around"},
        {"Bridge", ModelTool::Bridge, "B: joins two faces, or the edges of two holes"},
        {"Fill", ModelTool::Fill, "P: a face for a hole, or between vertices"},
        {"Merge", ModelTool::Merge, "M: all selected vertices into one"},
        {"Dissolve", ModelTool::Dissolve, "Shift+Del: one face of two"},
        {"Delete", ModelTool::Delete, "Del"},
        {"Duplicate", ModelTool::Duplicate, "Ctrl+D"},
        {"Flip", ModelTool::Flip, "The other side out: what is selected, or all"},
        {"Combine", ModelTool::Boolean, "The selected part with the others: together, cut out, or what both share"},
    };
    static constexpr Button whole[] = {
        {"Mirror", ModelTool::Mirror, "Adds the other half"},
        {"Weld", ModelTool::Weld, "Makes one of vertices at the same place"},
        {"Subdivide", ModelTool::Subdivide, "Finer and rounder, for good"},
        {"Origin", ModelTool::Origin, "Puts the model on the ground, around the middle"},
    };
    const auto grid = [&](Span<const Button> buttons, u32 across) {
        for (u32 i = 0; i < buttons.size(); ++i) {
            if (i % across == 0) ui.row(across);
            if (ui.button(buttons[i].label)) run(buttons[i].tool);
            ui.tooltip(buttons[i].tip);
        }
    };
    if (ui.section("Tools")) {
        grid(faces, 3);
        ui.row(2);
        ToolSettings shading = ToolSettings::of(ModelTool::Shading);
        if (ui.button("Smooth")) shading.each = true, run(shading);
        if (ui.button("Flat")) shading.each = false, run(shading);
    }
    if (ui.section("Whole model")) grid(whole, 2);
}

void ModelEditor::materials(ui::Context& ui) {
    const EditableModel& model = work.model();
    m_slot = min(m_slot, model.materials.size() - 1);
    for (u32 i = 0; i < model.materials.size(); ++i) {
        ui.pushId(static_cast<u64>(i));
        const EditableModel::Material& material = model.materials[i];
        if (ui.selectable(String::format("%u  %s", i, material.name.empty() ? "Material" : material.name.cStr()), i == m_slot)) m_slot = i;
        ui.popId();
    }
    EditableModel next;
    next.materials = model.materials;
    next.smoothing = model.smoothing;
    next.subdivisions = model.subdivisions;
    ui.row(3);
    if (ui.button("New")) {
        next.materials.emplace().name = String::format("Material %u", next.materials.size() - 1);
        m_slot = next.materials.size() - 1;
        return work.setProperties(next, "New material");
    }
    ui.beginDisabled(model.materials.size() < 2);
    const bool removes = ui.button("Remove");
    ui.endDisabled();
    if (removes) return work.removeMaterial(m_slot);
    if (ui.button("Select##material")) work.selectMaterial(m_slot);
    ui.tooltip("The faces that have it");
    ui.beginDisabled(work.selection().empty());
    const bool assigns = ui.primaryButton("Give it to the selected faces");
    ui.endDisabled();
    if (assigns) {
        ToolSettings settings = ToolSettings::of(ModelTool::Material);
        settings.material = m_slot;
        return run(settings);
    }
    EditableModel::Material& material = next.materials[m_slot];
    bool changed = ui.textField("Name", material.name);
    if (ui.beginCombo("File", material.file.empty() ? StringView("None: a color") : platform::pathFileName(material.file))) {
        if (ui.selectable("None: a color", material.file.empty())) material.file.clear(), changed = true;
        Array<StringView> files;
        m_work.files.find(".material", {}, files);
        for (const StringView file : files) {
            if (ui.selectable(file, file == material.file.view())) material.file = file, changed = true;
        }
        ui.endCombo();
    }
    String dropped;
    if (ui.dropTarget("file", dropped) && dropped.view().endsWith(".material")) material.file = dropped, changed = true;
    if (material.file.empty()) {
        changed |= ui.colorEdit("Color", material.color);
        changed |= ui.slider("Metal", material.metallic, 0.0f, 1.0f);
        changed |= ui.slider("Roughness", material.roughness, 0.0f, 1.0f);
    }
    if (changed) work.setProperties(next, "Material", 0x4D61740000000000ull + m_slot);
}

void ModelEditor::exportGlb() {
    geometry::ModelData data;
    geometry::makeModelData(work.model(), data);
    Array<u8> file;
    String path = platform::pathJoin(m_work.folder(), m_path.view().removeSuffix(6));
    path += ".glb";
    if (!geometry::exportGltf(data, geometry::GltfFormat::Binary, file) || platform::writeFileAtomic(path.cStr(), file.data(), file.size()) != platform::FileError::None) return m_work.say("The .glb file cannot be written");
    m_work.say(String::format("Exported %s", path.cStr()));
}

void ModelEditor::panel(ui::Context& ui) {
    static constexpr StringView elements[] = {"Vertices##element", "Edges##element", "Faces##element"};
    static constexpr const char* keys[] = {"1", "2", "3"};
    ui.row(3);
    for (u32 i = 0; i < 3; ++i) {
        const Element element = static_cast<Element>(i);
        if (work.selection().element == element ? ui.primaryButton(elements[i]) : ui.button(elements[i])) work.setElement(element);
        ui.tooltip(keys[i]);
    }
    ui.row(3);
    if (ui.button("Connected")) work.selectConnected();
    ui.tooltip("L, or a double click: the whole part");
    ui.beginDisabled(work.selection().element != Element::Edge);
    if (ui.button("Loop")) work.selectLoop(false);
    ui.tooltip("Alt+L, or a double click: the edges that go on from this one");
    if (ui.button("Ring")) work.selectLoop(true);
    ui.tooltip("Shift+Alt+L: the edges beside this one");
    ui.endDisabled();
    ui.row(3);
    if (ui.button("Grow")) work.growSelection();
    if (ui.button("Shrink")) work.shrinkSelection();
    if (ui.button("Invert")) work.invertSelection();
    Array<u32> vertices;
    work.selectedVertices(vertices);
    if (vertices.size() == 1) {
        Vec3 place = work.mesh().position(vertices[0]);
        if (ui.drag("Place##vertex", place, 0.005f)) work.setSelectedVertex(place);
    }

    if (const ToolSettings* last = work.last()) {
        ui.separator();
        ui.label(toolName(last->tool), ui.style().accent);
        ToolSettings settings = *last;
        ui.pushId("last");
        if (settingsOf(ui, settings) && !work.again(settings)) m_work.say(work.problem());
        ui.popId();
    }
    if (ui.section("Shapes")) {
        static constexpr const char* names[] = {"Box", "Sphere", "Ball", "Cylinder", "Cone", "Torus", "Capsule", "Plane"};
        for (u32 i = 0; i < 8; ++i) {
            if (i % 4 == 0) ui.row(4);
            if (!ui.button(names[i])) continue;
            m_shape = ToolSettings::of(ModelTool::Shape);
            m_shape.shape = static_cast<ModelShape>(i);
            m_shape.material = min(m_slot, work.model().materials.size() - 1);
            if (m_shape.shape == ModelShape::Torus) m_shape.size = {1, 0.3f, 1};
            if (m_shape.shape == ModelShape::Capsule) m_shape.size = {0.5f, 1, 0.5f};
            if (m_shape.shape == ModelShape::Ball) m_shape.count = 2;
            run(m_shape);
        }
    }
    toolButtons(ui);
    if (ui.section("Materials")) materials(ui);
    if (ui.section("Surface")) {
        EditableModel next;
        next.materials = work.model().materials;
        next.smoothing = work.model().smoothing;
        next.subdivisions = work.model().subdivisions;
        i32 levels = static_cast<i32>(next.subdivisions);
        if (ui.slider("Subdivisions", levels, 0, 4)) {
            next.subdivisions = static_cast<u32>(levels);
            work.setProperties(next, "Subdivisions", 0x5375620000000001ull);
        }
        ui.tooltip("The model in the game is finer and rounder; here one works on the few faces that it is made from");
        if (ui.slider("Smooth up to", next.smoothing, 0.0f, 180.0f, "%.0f deg")) work.setProperties(next, "Smoothing", 0x5375620000000002ull);
        ui.tooltip("Sharper edges between smooth faces stay visible");
        ui.checkbox("Lines", m_wire);
        ui.checkbox("See through (Z)", m_xray);
        ui.tooltip("Also what is behind can be selected");
        ui.checkbox("Texture coordinates (U)", showUvs);
    }
    if (ui.button("Export as .glb")) exportGlb();
    ui.tooltip("For other programs. The game takes the .model file itself");
}

// --- Texture coordinates -------------------------------------------------------------------------------------------------------------------

void ModelEditor::dropUvImage() {
    if (m_uvImage != 0) m_work.engine().uiRenderer().removeImage(m_uvImage);
    if (m_uvView) rhi::destroyTextureView(m_stage.engine().device(), m_uvView);
    m_uvImage = 0;
    m_uvView = nullptr;
    m_uvTexture = nullptr;
}

// The base color of the material that is shown
void ModelEditor::uvImage(ui::Context&) {
    if (m_stage.headless()) return;
    const runtime::RenderMaterial* const material = m_slot < m_files.size() ? m_files[m_slot].get() : nullptr;
    const render::TexturePool& textures = m_stage.engine().scene().textures();
    rhi::Texture* texture = nullptr;
    u32 layer = 0;
    if (material && textures.alive(material->desc.baseColorTexture)) texture = textures.gpuTexture(material->desc.baseColorTexture, layer);
    if (texture == m_uvTexture && layer == m_uvLayer) return;
    dropUvImage();
    if (!texture) return;
    m_uvTexture = texture;
    m_uvLayer = layer;
    rhi::TextureViewDesc desc;
    desc.baseLayer = layer;
    desc.layerCount = 1;
    m_uvView = rhi::createTextureView(m_stage.engine().device(), texture, desc);
    m_uvImage = m_work.engine().uiRenderer().addImage(m_uvView);
}

// All corners that lie there
void ModelEditor::uvCornersAt(Vec2 uv, f32 reach, Array<u32>& out) const {
    const EditableMesh& mesh = work.mesh();
    f32 nearest = reach;
    Vec2 at{};
    bool found = false;
    for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
        const f32 distance = length(mesh.uv(h) - uv);
        if (distance >= nearest) continue;
        nearest = distance;
        at = mesh.uv(h);
        found = true;
    }
    for (u32 h = 0; found && h < mesh.halfEdgeCount(); ++h) {
        if (length(mesh.uv(h) - at) < 1e-5f) out.push(h);
    }
}

static bool insideUv(const EditableMesh& mesh, u32 face, Vec2 p) {
    bool inside = false;
    const u32 first = mesh.faceHalfEdge(face), n = mesh.faceSize(face);
    for (u32 i = 0, j = n - 1; i < n; j = i++) {
        const Vec2 a = mesh.uv(first + i), b = mesh.uv(first + j);
        if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) inside = !inside;
    }
    return inside;
}

void ModelEditor::uvWindow(ui::Context& ui) {
    const EditableMesh& mesh = work.mesh();
    if (m_uvVersion != work.version()) {
        m_uvVersion = work.version();
        m_uvCorners.removeIf([&](u32 h) { return h >= mesh.halfEdgeCount(); });
    }
    const auto button = [&](StringView label, StringView tip) {
        const bool pressed = ui.button(label);
        ui.tooltip(tip);
        return pressed;
    };
    ui.row(6);
    if (button("Unwrap", "Lays the selected faces out flat, or all")) run(ModelTool::Unwrap);
    if (button("Project", "Texture coordinates by the place in the model")) run(ModelTool::Project);
    if (button("Pack", "Fits all parts into the picture")) run(ModelTool::Pack);
    Vec2 low{kMaxF32, kMaxF32}, high{-kMaxF32, -kMaxF32};
    for (const u32 h : m_uvCorners) low = min(low, mesh.uv(h)), high = max(high, mesh.uv(h));
    const Vec2 middle = m_uvCorners.empty() ? Vec2{} : (low + high) * 0.5f;
    ui.beginDisabled(m_uvCorners.empty());
    if (button("Turn", "By 90 degrees")) work.transformUvs(m_uvCorners, middle, {}, kHalfPi, {1, 1}, "Turn");
    if (button("Mirror##uv", "Left and right")) work.transformUvs(m_uvCorners, middle, {}, 0.0f, {-1, 1}, "Mirror");
    if (button("Fit", "As large as the picture")) {
        const Vec2 size = max(high - low, Vec2{1e-6f});
        work.transformUvs(m_uvCorners, middle, Vec2{0.5f, 0.5f} - middle, 0.0f, {1.0f / size.x, 1.0f / size.y}, "Fit");
    }
    ui.endDisabled();
    ui.paragraph(m_uvCorners.empty() ? "Click on a corner or a part. Wheel: nearer. Middle button: moves the view" : "Drag: moves it. With Ctrl: turns it. With Shift: its size");

    const f32 side = max(ui.remainingHeight(), 120.0f * ui.scale());
    const Rect area = ui.allocate({0, side});
    const ui::Response response = ui.interact("uv canvas", area);
    const f32 pixels = min(area.width(), area.height()) / m_uvScale;
    const auto toScreen = [&](Vec2 uv) { return area.center() + (uv - m_uvMiddle) * pixels; };
    const auto toUv = [&](Vec2 p) { return m_uvMiddle + (p - area.center()) / pixels; };
    const Vec2 mouse = ui.mouse(), at = toUv(mouse);
    ui::DrawList& list = ui.windowList();
    list.pushClip(area);
    list.fill(area, Color::hex(0x15171C));
    uvImage(ui);
    if (m_uvImage != 0) list.image(m_uvImage, {toScreen({0, 0}), toScreen({1, 1})});
    for (u32 i = 0; i <= 8; ++i) {
        const f32 t = static_cast<f32>(i) / 8.0f;
        const Color color = i == 0 || i == 8 ? Color::hex(0x8A93A8) : Color::hex(0x8A93A8, 50);
        list.line(toScreen({t, 0}), toScreen({t, 1}), color);
        list.line(toScreen({0, t}), toScreen({1, t}), color);
    }
    // Faces selected in the picture are strong, the others pale. All, if none is.
    Array<u32> faces;
    work.selectedFaces(faces);
    Array<u8> strong;
    strong.resize(mesh.faceCount());
    for (u8& s : strong) s = faces.empty() ? 1 : 0;
    for (const u32 f : faces) strong[f] = 1;
    if (mesh.halfEdgeCount() < 60000) {
        for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
            const Vec2 a = toScreen(mesh.uv(h)), b = toScreen(mesh.uv(mesh.next(h)));
            if (!area.overlaps(Rect{min(a, b), max(a, b)}.grown(1.0f))) continue;
            if (strong[mesh.face(h)]) list.line(a, b, Color::hex(0x000000, 130), 3.0f * ui.scale()); // to be seen on bright pictures too
            list.line(a, b, strong[mesh.face(h)] ? Color::hex(0xFFFFFF, 230) : Color::hex(0xDCE3F0, 50), ui.scale());
        }
    }
    for (const u32 h : m_uvCorners) list.circle(toScreen(mesh.uv(h)), 3.0f * ui.scale(), Color::hex(0xFF9A2E));

    if (response.hovered) {
        if (const f32 wheel = ui.wheel(); wheel != 0.0f) {
            m_uvScale = clamp(m_uvScale * pow(0.85f, wheel), 0.02f, 50.0f);
            m_uvMiddle += at - (m_uvMiddle + (mouse - area.center()) * (m_uvScale / min(area.width(), area.height())));
        }
    }
    const bool pans = ui.mouseDown(platform::MouseButton::Middle) && (m_uvPans || response.hovered);
    if (pans && m_uvPans) m_uvMiddle -= (mouse - m_uvPan) / pixels;
    m_uvPans = pans;
    m_uvPan = mouse;
    if (response.pressed) {
        const bool add = ui.modifiers() & platform::kModifierShift, turns = ui.modifiers() & platform::kModifierControl;
        const f32 reach = 8.0f * ui.scale() / pixels;
        Array<u32> there;
        uvCornersAt(at, reach, there);
        const auto chosen = [&](u32 h) {
            for (const u32 c : m_uvCorners) {
                if (c == h) return true;
            }
            return false;
        };
        bool grabs = !there.empty() && chosen(there[0]);
        if (there.empty()) {
            // A whole part, by the face under the mouse
            for (u32 f = 0; f < mesh.faceCount() && there.empty(); ++f) {
                if (!strong[f] || !insideUv(mesh, f, at)) continue;
                Array<u32> chart;
                geometry::findUvCharts(mesh, chart);
                for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
                    if (chart[mesh.face(h)] == chart[f]) there.push(h);
                }
                grabs = chosen(there[0]) && chosen(there.back());
            }
        }
        if (!grabs && !turns) {
            if (!add) m_uvCorners.clear();
            for (const u32 h : there) {
                if (!chosen(h)) m_uvCorners.push(h);
            }
        }
        m_uvHold = there.empty() && !turns ? UvHold::Box : turns ? UvHold::Turn : add && grabs ? UvHold::Scale : UvHold::Move;
        m_uvStart = m_uvLast = at;
        m_uvAround = middle;
        ++m_uvMerge;
    }
    if (response.held && m_uvHold != UvHold::Nothing && (at.x != m_uvLast.x || at.y != m_uvLast.y)) {
        const u64 merge = 0x5556000000000000ull + m_uvMerge;
        if (m_uvHold == UvHold::Move) {
            work.transformUvs(m_uvCorners, {}, at - m_uvLast, 0.0f, {1, 1}, "Move texture coordinates", merge);
        } else if (m_uvHold == UvHold::Turn && !m_uvCorners.empty()) {
            const Vec2 now = at - m_uvAround, before = m_uvLast - m_uvAround;
            const f32 angle = atan2(now.y, now.x) - atan2(before.y, before.x);
            if (length(now) > 1e-5f && length(before) > 1e-5f) work.transformUvs(m_uvCorners, m_uvAround, {}, angle, {1, 1}, "Turn texture coordinates", merge);
        } else if (m_uvHold == UvHold::Scale) {
            const f32 now = length(at - m_uvAround), before = length(m_uvLast - m_uvAround);
            if (now > 1e-5f && before > 1e-5f) work.transformUvs(m_uvCorners, m_uvAround, {}, 0.0f, Vec2{now / before}, "Size of texture coordinates", merge);
        }
        m_uvLast = at;
    }
    if (m_uvHold == UvHold::Box && response.held) {
        const Rect box{toScreen(min(m_uvStart, at)), toScreen(max(m_uvStart, at))};
        list.box(box, {.fill = ui.style().accent.faded(0.15f), .border = ui.style().accent, .borderWidth = ui.scale()});
    }
    if (!response.held && m_uvHold != UvHold::Nothing) {
        if (m_uvHold == UvHold::Box && length(m_uvLast - m_uvStart) > 1e-6f) {
            const Rect box{min(m_uvStart, m_uvLast), max(m_uvStart, m_uvLast)};
            for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
                if (box.contains(mesh.uv(h)) && strong[mesh.face(h)]) m_uvCorners.push(h);
            }
        }
        m_uvHold = UvHold::Nothing;
    }
    list.popClip();
}

void ModelEditor::windows(ui::Context& ui) {
    if (!showUvs) return;
    if (ui.beginWindow("Texture coordinates", {.size = {460, 540}, .open = &showUvs})) uvWindow(ui);
    ui.endWindow();
}

} // namespace nt::editor
