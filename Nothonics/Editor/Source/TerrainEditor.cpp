#include <Nothonics/Asset/Image.h>
#include <Nothonics/Editor/TerrainEditor.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Terrain/Paths.h>
#include <Nothonics/Terrain/TerrainFile.h>

namespace nt::editor {

using namespace terrain;
using platform::Key;
using ui::Color;

static constexpr f32 kAny = 1e30f; // a limit that there is not
static constexpr LinearColor kChosen{1.0f, 0.45f, 0.05f, 1}, kLine{0.9f, 0.85f, 0.7f, 0.8f}, kWater{0.2f, 0.65f, 1.0f, 0.9f};
static constexpr u64 kMerge = 0x5465724500000000ull;

String newTerrain() {
    TerrainData land;
    land.field.resize(513, 513, 1.0f, {-256, 0, -256});
    land.lowest = -20.0f;
    land.highest = 120.0f;
    MaterialLayer& grass = land.layers.emplace();
    grass.name = "Grass";
    grass.color = {0.13f, 0.2f, 0.06f, 1};
    grass.roughness = 0.9f;
    MaterialLayer& dirt = land.layers.emplace();
    dirt.name = "Dirt";
    dirt.color = {0.24f, 0.17f, 0.1f, 1};
    dirt.roughness = 0.95f;
    dirt.strength = 0.0f; // only painted, and for roads
    MaterialLayer& rock = land.layers.emplace();
    rock.name = "Rock";
    rock.color = {0.26f, 0.24f, 0.22f, 1};
    rock.minSlope = 0.6f;
    rock.slopeTransition = 0.15f;
    String text;
    JsonWriter writer(text, true);
    writer.beginObject();
    writeTerrainText(writer, land, {});
    writer.endObject();
    text += "\n";
    return text;
}

TerrainEditor::~TerrainEditor() = default;
void TerrainEditor::dispose() { deleteObject(heapAllocator(), this); }

bool TerrainEditor::read(Span<const u8> file, String* error) {
    if (!work.read(file, path().view(), m_work.folder(), error)) return false;
    clampSelection();
    return true;
}

bool TerrainEditor::write(Array<u8>& file, String*) {
    work.write(file);
    return true;
}

void TerrainEditor::clampSelection() {
    const TerrainData& land = work.land();
    layer = min(layer, max(land.layers.size(), 1u) - 1);
    plant = min(plant, max(land.plants.size(), 1u) - 1);
    if (selectedPath >= land.paths.size()) selectedPath = selectedPoint = kNone;
    else if (selectedPoint != kNone && selectedPoint >= land.paths[selectedPath].points.size()) selectedPoint = kNone;
    m_noise = min(m_noise, max(work.recipe().layers.size(), 1u) - 1);
}

void TerrainEditor::seal() {
    if (!work.working()) work.history().seal(); // what a slider began is not there yet
}

Aabb TerrainEditor::bounds() const {
    const Heightfield& field = work.ground.land.field;
    if (mode == TerrainMode::Paths && selectedPath != kNone && selectedPoint != kNone) {
        const Vec3 at = pointPlace(work.land().paths[selectedPath], selectedPoint), reach{30, 10, 30};
        return {at - reach, at + reach};
    }
    const Vec2 heights = field.range(), size = field.extent();
    return {field.origin() + Vec3{0, heights.x, 0}, field.origin() + Vec3{size.x, heights.y, size.y}};
}

// --- On the stage ------------------------------------------------------------------------------------------------------------------

void TerrainEditor::show() {
    m_entity = m_stage.world().create(ecs::LocalTransform{});
    m_seenLook = m_seenDetails = kNone;
    m_detailsAt = -1.0;
    view.speed = max(view.speed, work.size() * 0.06f);
}

void TerrainEditor::hide() {
    cancel();
    if (m_stage.world().alive(m_entity)) m_stage.world().destroy(m_entity);
    m_stage.update(0.0); // which lets go of the ground
    m_entity = {};
    work.ground.layers.clear();
    work.ground.plants.clear();
    work.ground.paths.clear();
    m_layerFiles.clear();
    m_plantFiles.clear();
    m_pathFiles.clear();
}

void TerrainEditor::loadAssets() {
    if (m_stage.headless()) return;
    asset::AssetManager& assets = m_stage.engine().assets();
    runtime::GroundAsset& ground = work.ground;
    const TerrainData& land = work.land();
    const auto fit = [](auto& handles, Array<String>& names, u32 count, u32 each) {
        handles.resize(count);
        names.resize(count * each);
    };
    const auto changed = [&](String& known, const String& reference) {
        if (known == reference) return false;
        known = reference;
        return true;
    };
    fit(ground.layers, m_layerFiles, land.layers.size(), 2);
    for (u32 i = 0; i < land.layers.size(); ++i) {
        const MaterialLayer& l = land.layers[i];
        if (changed(m_layerFiles[i * 2], l.colorTexture)) ground.layers[i].color = l.colorTexture.empty() ? asset::AssetHandle<runtime::ColorTexture>() : assets.load<runtime::ColorTexture>(work.assetOf(l.colorTexture).view());
        if (changed(m_layerFiles[i * 2 + 1], l.normalTexture)) ground.layers[i].normal = l.normalTexture.empty() ? asset::AssetHandle<runtime::DataTexture>() : assets.load<runtime::DataTexture>(work.assetOf(l.normalTexture).view());
    }
    fit(ground.plants, m_plantFiles, land.plants.size(), 1);
    for (u32 i = 0; i < land.plants.size(); ++i) {
        const String& model = land.plants[i].model;
        if (changed(m_plantFiles[i], model)) ground.plants[i].model = model.empty() ? asset::AssetHandle<runtime::Model>() : assets.load<runtime::Model>(work.assetOf(model).view());
    }
    fit(ground.paths, m_pathFiles, land.paths.size(), 1);
    for (u32 i = 0; i < land.paths.size(); ++i) {
        const String& material = land.paths[i].material;
        if (changed(m_pathFiles[i], material)) ground.paths[i] = material.empty() ? asset::AssetHandle<runtime::RenderMaterial>() : assets.load<runtime::RenderMaterial>(work.assetOf(material).view());
    }
}

void TerrainEditor::showGround() {
    loadAssets();
    runtime::GroundAsset& ground = work.ground;
    ecs::World& world = m_stage.world();
    u64 textures = 0; // changes when one of them comes
    for (const runtime::GroundAsset::Layer& l : ground.layers) {
        textures = textures * 31 + l.color.version() * 2 + (l.color.get() ? 1 : 0);
        textures = textures * 31 + l.normal.version() * 2 + (l.normal.get() ? 1 : 0);
    }
    if (m_seenLook != work.lookVersion() || m_seenTextures != textures) {
        m_seenLook = work.lookVersion();
        m_seenTextures = textures;
        runtime::TerrainSurface surface;
        surface.field = &ground.land.field;
        surface.lowest = ground.land.lowest;
        surface.highest = ground.land.highest;
        if (!ground.land.splat.data().empty()) {
            surface.splat = &ground.land.splat;
            runtime::groundLayers(ground, surface.look.layers);
        }
        surface.collides = false;
        world.add(m_entity, move(surface));
    }
    // Plants grow again a few times per second while the ground below them changes.
    if (m_seenDetails == work.detailVersion() || (m_seenDetails != kNone && m_time - m_detailsAt < 0.2)) return;
    m_seenDetails = work.detailVersion();
    m_detailsAt = m_time;
    runtime::TerrainDetails details;
    details.ground = &ground;
    details.collides = false;
    world.add(m_entity, details);
}

void TerrainEditor::update(f64 deltaSeconds) {
    m_time += deltaSeconds;
    m_onGround = m_seesMouse && view.rect.contains(m_mouse) && work.raycast(view.ray(m_mouse), m_hit);
    if (work.stroking() && m_onGround) work.stroke({m_hit.x, m_hit.z}, static_cast<f32>(min(deltaSeconds, 0.1)));
    work.update();
    clampSelection();
    if (!work.message.empty()) {
        m_work.say(work.message);
        work.message.clear();
    }
    showGround();
    if (m_stage.headless()) return;
    if (brushes() && (m_onGround || work.stroking())) drawBrush();
    if (mode == TerrainMode::Paths) drawPaths();
}

// A ring on the ground
void TerrainEditor::drawBrush() {
    render::DebugDraw& lines = m_stage.engine().debugDraw();
    const Heightfield& field = work.ground.land.field;
    const f32 lift = max(field.spacing() * 0.1f, 0.05f);
    const auto ring = [&](f32 radius, LinearColor color) {
        constexpr u32 kParts = 64;
        Vec3 last;
        for (u32 i = 0; i <= kParts; ++i) {
            const f32 a = static_cast<f32>(i) * kTwoPi / static_cast<f32>(kParts);
            Vec3 p{m_hit.x + cos(a) * radius, 0, m_hit.z + sin(a) * radius};
            p.y = field.sample(p.x, p.z) + lift;
            if (i > 0) lines.line(last, p, color, 0.0f, false);
            last = p;
        }
    };
    ring(brush.radius, kChosen);
    if (brush.falloff != Falloff::Constant) ring(brush.radius * 0.5f, {kChosen.r, kChosen.g, kChosen.b, 0.35f});
}

Vec3 TerrainEditor::pointPlace(const TerrainPath& p, u32 index) const {
    const Heightfield& field = work.ground.land.field;
    Vec3 at = field.origin() + p.points[index];
    if (!p.level || p.kind == TerrainPath::Kind::River) at.y = field.sample(at.x, at.z);
    return at;
}

void TerrainEditor::drawPaths() {
    render::DebugDraw& lines = m_stage.engine().debugDraw();
    const TerrainData& land = work.ground.land;
    Array<Vec3> along;
    for (u32 i = 0; i < land.paths.size(); ++i) {
        const TerrainPath& p = land.paths[i];
        if (p.points.size() < 2) continue;
        Spline spline;
        spline.closed = p.closed;
        for (const Vec3& at : p.points) spline.points.push(land.field.origin() + at);
        spline.sample(max(land.field.spacing(), 1.0f), along);
        const LinearColor color = i == selectedPath ? kChosen : p.kind == TerrainPath::Kind::River ? kWater : kLine;
        for (u32 s = 0; s < along.size(); ++s) {
            along[s].y = land.field.sample(along[s].x, along[s].z) + 0.15f;
            if (s > 0) lines.line(along[s - 1], along[s], color, 0.0f, false);
        }
    }
}

// --- The mouse and the keyboard ---------------------------------------------------------------------------------------------------------

bool TerrainEditor::pointAt(Vec2 mouse, u32& foundPath, u32& foundPoint) const {
    const TerrainData& land = work.land();
    f32 nearest = 10.0f * view.scale;
    bool found = false;
    for (u32 i = 0; i < land.paths.size(); ++i) {
        for (u32 k = 0; k < land.paths[i].points.size(); ++k) {
            Vec2 pixel;
            if (!view.project(pointPlace(land.paths[i], k), pixel)) continue;
            const f32 d = length(pixel - mouse) - (i == selectedPath ? 2.0f : 0.0f); // rather one of the selected path
            if (d >= nearest) continue;
            nearest = d;
            foundPath = i;
            foundPoint = k;
            found = true;
        }
    }
    return found;
}

bool TerrainEditor::lineAt(Vec2 mouse, u32& foundPath, u32& after) const {
    const TerrainData& land = work.ground.land;
    f32 nearest = 8.0f * view.scale;
    bool found = false;
    for (u32 i = 0; i < land.paths.size(); ++i) {
        const TerrainPath& p = land.paths[i];
        Spline spline;
        spline.closed = p.closed;
        for (const Vec3& at : p.points) spline.points.push(land.field.origin() + at);
        for (u32 s = 0; p.points.size() >= 2 && s < spline.segments(); ++s) {
            constexpr u32 kParts = 16;
            Vec2 last;
            bool seen = false;
            for (u32 k = 0; k <= kParts; ++k) {
                Vec3 at = spline.evaluate(static_cast<f32>(s) + static_cast<f32>(k) / static_cast<f32>(kParts));
                at.y = land.field.sample(at.x, at.z);
                Vec2 pixel;
                const bool sees = view.project(at, pixel);
                if (sees && seen) {
                    const Vec2 way = pixel - last;
                    const f32 t = clamp(dot(mouse - last, way) / max(dot(way, way), 1e-6f), 0.0f, 1.0f);
                    const f32 d = length(last + way * t - mouse) - (i == selectedPath ? 2.0f : 0.0f);
                    if (d < nearest) {
                        nearest = d;
                        foundPath = i;
                        after = s;
                        found = true;
                    }
                }
                last = pixel;
                seen = sees;
            }
        }
    }
    return found;
}

void TerrainEditor::setPoint(Vec3 place) {
    if (selectedPath == kNone || selectedPoint == kNone) return;
    TerrainPath next = work.land().paths[selectedPath];
    const Vec3 origin = work.land().field.origin();
    const Vec2 size = work.land().field.extent();
    Vec3& p = next.points[selectedPoint];
    const f32 before = p.y;
    p = place - origin;
    p.x = clamp(p.x, 0.0f, size.x);
    p.z = clamp(p.z, 0.0f, size.y);
    p.y = next.level ? before : work.land().field.sample(origin.x + p.x, origin.z + p.z) - origin.y;
    work.setPath(selectedPath, next, "Move a point", kMerge + 0x100000 + m_drags);
}

void TerrainEditor::removePoint() {
    if (selectedPath == kNone) return;
    if (selectedPoint == kNone) {
        work.removePath(selectedPath);
        selectedPath = kNone;
        return;
    }
    TerrainPath next = work.land().paths[selectedPath];
    next.points.removeAt(selectedPoint);
    work.setPath(selectedPath, next, "Remove a point");
    selectedPoint = next.points.empty() ? kNone : min(selectedPoint, next.points.size() - 1);
}

bool TerrainEditor::press(Vec2 mouse, u8 modifiers) {
    m_mouse = m_pressed = mouse;
    m_seesMouse = true;
    m_modifiers = modifiers;
    m_onGround = work.raycast(view.ray(mouse), m_hit);
    const bool control = modifiers & platform::kModifierControl, shift = modifiers & platform::kModifierShift;
    if (brushes()) {
        if (!m_onGround) return false;
        TerrainBrush now = brush;
        if (mode == TerrainMode::Ground) now.tool = TerrainTool::Paint, now.layer = layer;
        else if (mode == TerrainMode::Plants) now.tool = TerrainTool::Grow, now.plant = plant;
        else if (shift) now.tool = TerrainTool::Smooth;
        return work.beginStroke(now, {m_hit.x, m_hit.z}, control);
    }
    if (mode != TerrainMode::Paths) return false;
    ++m_drags;
    m_moved = false;
    if (pointAt(mouse, selectedPath, selectedPoint)) return m_dragsPoint = true;
    u32 onPath = 0, after = 0;
    if (lineAt(mouse, onPath, after) && onPath != selectedPath) { // another one is only selected
        selectedPath = onPath;
        selectedPoint = kNone;
        return true;
    }
    if (selectedPath == kNone) {
        m_work.say("Click on a path, or make a new one first");
        return true;
    }
    if (!m_onGround) return true;
    // A new point: between two, before the first if that is selected, or at the end
    TerrainPath next = work.land().paths[selectedPath];
    const u32 count = next.points.size();
    const bool between = count >= 2 && lineAt(mouse, onPath, after) && onPath == selectedPath;
    const u32 at = between ? after + 1 : selectedPoint == 0 && count > 1 && !next.closed ? 0 : count;
    if (count >= TerrainData::kMaxPathPoints) return true;
    Array<Vec3> points;
    for (u32 i = 0; i <= count; ++i) {
        if (i == at) points.push(m_hit - work.land().field.origin());
        if (i < count) points.push(next.points[i]);
    }
    if (next.level && count > 0) points[at].y = points[at > 0 ? at - 1 : 1].y;
    next.points = move(points);
    work.setPath(selectedPath, next, "New point", kMerge + 0x100000 + m_drags); // which can be moved at once
    selectedPoint = at;
    return m_dragsPoint = true;
}

void TerrainEditor::drag(Vec2 mouse, u8 modifiers) {
    if (length(mouse - m_pressed) >= 3.0f * view.scale) m_moved = true; // not a mere click
    m_mouse = mouse;
    m_modifiers = modifiers;
    Vec3 hit;
    if (m_dragsPoint && m_moved && work.raycast(view.ray(mouse), hit)) setPoint(hit);
}

void TerrainEditor::release(Vec2 mouse, u8) {
    m_mouse = mouse;
    work.endStroke();
    m_dragsPoint = false;
}

void TerrainEditor::cancel() {
    work.cancelStroke();
    if (m_dragsPoint && m_moved) work.undo();
    m_dragsPoint = m_moved = false;
}

bool TerrainEditor::key(Key key, u8 modifiers) {
    if (modifiers & (platform::kModifierControl | platform::kModifierAlt)) return false;
    const bool shift = modifiers & platform::kModifierShift;
    switch (key) {
    case Key::Num1: mode = TerrainMode::Land; return true;
    case Key::Num2: mode = TerrainMode::Shape; return true;
    case Key::Num3: mode = TerrainMode::Ground; return true;
    case Key::Num4: mode = TerrainMode::Plants; return true;
    case Key::Num5: mode = TerrainMode::Paths; return true;
    case Key::LeftBracket:
    case Key::RightBracket: {
        const f32 by = key == Key::LeftBracket ? 0.85f : 1.0f / 0.85f;
        if (shift) brush.strength = clamp(brush.strength * by, 0.02f, 1.0f);
        else brush.radius = clamp(brush.radius * by, 0.5f, 1000.0f);
        return true;
    }
    case Key::Delete:
        if (mode != TerrainMode::Paths) return false;
        removePoint();
        return true;
    case Key::Escape:
        if (mode != TerrainMode::Paths || selectedPath == kNone) return false;
        if (selectedPoint != kNone) selectedPoint = kNone;
        else selectedPath = kNone;
        return true;
    default: return false;
    }
}

// --- What the user sees ---------------------------------------------------------------------------------------------------------------------

void TerrainEditor::overlay(ui::Context& ui, ui::DrawList& list) {
    const TerrainData& land = work.land();
    if (mode == TerrainMode::Paths) {
        for (u32 i = 0; i < land.paths.size(); ++i) {
            for (u32 k = 0; k < land.paths[i].points.size(); ++k) {
                Vec2 pixel;
                if (!view.project(pointPlace(land.paths[i], k), pixel) || !view.rect.contains(pixel)) continue;
                const bool chosen = i == selectedPath && k == selectedPoint;
                const f32 radius = (chosen ? 6.0f : i == selectedPath ? 5.0f : 3.5f) * view.scale;
                list.circle(pixel, radius + 1.5f * view.scale, Color::hex(0x000000, 170));
                list.circle(pixel, radius, chosen ? ui.style().accent : Color::hex(i == selectedPath ? 0xFFFFFF : 0xC0C0C0));
            }
        }
    }
    String text = String::format("%u x %u samples, %.0f m", land.field.columns(), land.field.rows(), static_cast<f64>(work.size()));
    if (m_onGround) text += String::format(", height %.2f m", static_cast<f64>(m_hit.y));
    if (work.working()) text += ", being made...";
    const ui::TextStyle style{ui.fontFamily(), 13.0f * view.scale};
    const Vec2 at{view.rect.min.x + 8.0f * view.scale, view.rect.max.y - 24.0f * view.scale};
    list.text(at + Vec2{view.scale}, style, text, Color::hex(0x000000, 160));
    list.text(at, style, text, ui.style().text);
}

bool TerrainEditor::pickFile(ui::Context& ui, StringView label, String& reference, StringView endings) {
    bool changed = false;
    if (ui.beginCombo(label, reference.empty() ? StringView("None") : platform::pathFileName(reference))) {
        if (ui.selectable("None", reference.empty())) reference.clear(), changed = true;
        Array<StringView> files;
        m_work.files.find(endings, {}, files);
        for (const StringView file : files) {
            if (platform::pathFileName(file).startsWith("_")) continue; // ours
            if (!ui.selectable(file, reference.view().removePrefix(1) == file)) continue;
            reference = "@";
            reference += file;
            changed = true;
        }
        ui.endCombo();
    }
    String dropped;
    if (ui.dropTarget("file", dropped)) {
        Array<StringView> fitting;
        m_work.files.find(endings, dropped, fitting);
        if (!fitting.empty()) {
            reference = "@";
            reference += dropped;
            changed = true;
        }
    }
    return changed;
}

bool TerrainEditor::pickLayer(ui::Context& ui, StringView label, i32& chosen, StringView none) {
    const Array<MaterialLayer>& layers = work.land().layers;
    const auto nameOf = [&](i32 i) { return i < 0 || static_cast<u32>(i) >= layers.size() ? none : layers[static_cast<u32>(i)].name.view(); };
    bool changed = false;
    if (!ui.beginCombo(label, nameOf(chosen))) return false;
    for (i32 i = -1; i < static_cast<i32>(layers.size()); ++i) {
        ui.pushId(static_cast<u64>(i) + 1);
        if (ui.selectable(nameOf(i), i == chosen)) chosen = i, changed = true;
        ui.popId();
    }
    ui.endCombo();
    return changed;
}

// From one height to another, or everywhere
static bool heightLimits(ui::Context& ui, f32& low, f32& high, f32 lowest, f32 highest) {
    bool limited = low > -kAny || high < kAny, changed = false;
    if (ui.checkbox("Only between heights", limited)) {
        low = limited ? lowest : -kAny;
        high = limited ? highest : kAny;
        changed = true;
    }
    if (!limited) return changed;
    Vec2 both{max(low, -1e6f), min(high, 1e6f)};
    if (ui.drag("Lowest, highest##limits", both, 0.1f)) low = both.x, high = max(both.y, both.x), changed = true;
    return changed;
}
static bool slopeLimits(ui::Context& ui, f32& low, f32& high) {
    f32 from = low * kRadiansToDegrees, to = high * kRadiansToDegrees;
    bool changed = false;
    if (ui.slider("Steep from", from, 0.0f, 90.0f, "%.0f deg")) low = from * kDegreesToRadians, high = max(high, low), changed = true;
    if (ui.slider("Steep up to", to, 0.0f, 90.0f, "%.0f deg")) high = to >= 90.0f ? 1.5708f : to * kDegreesToRadians, low = min(low, high), changed = true;
    return changed;
}
static bool wholeNumber(ui::Context& ui, StringView label, u32& value, u32 low, u32 high) {
    i32 number = static_cast<i32>(value);
    if (!ui.slider(label, number, static_cast<i32>(low), static_cast<i32>(high))) return false;
    value = static_cast<u32>(number);
    return true;
}
static bool seedOf(ui::Context& ui, u64& seed) {
    i32 number = static_cast<i32>(seed & 0x7FFFFFFF);
    const bool changed = ui.drag("Seed", number, 0.1f, 0, 0x7FFFFFFF);
    ui.tooltip("Another number, another land of the same kind");
    if (changed) seed = static_cast<u64>(number);
    return changed;
}

void TerrainEditor::recipePanel(ui::Context& ui) {
    TerrainRecipe next = work.recipe();
    bool changed = false;
    if (ui.section("Begin with")) {
        const Span<const LandPreset> presets = landPresets();
        for (u32 i = 0; i < presets.size(); ++i) {
            if (i % 3 == 0) ui.row(3);
            if (ui.button(presets[i].name)) next = presets[i].make(work.size()), changed = true;
        }
        ui.checkbox("Keep what was sculpted", m_keep);
        ui.tooltip("What was done by hand is put on top of the new land");
    }
    if (ui.section("Noise")) {
        static constexpr StringView kinds[] = {"Hills", "Soft hills", "Ridges", "Bubbles", "Cells"};
        static constexpr StringView blends[] = {"Add", "Take away", "Multiply", "The higher one", "The lower one", "Replace"};
        for (u32 i = 0; i < next.layers.size(); ++i) {
            ui.pushId(static_cast<u64>(i));
            ui.row(2);
            if (ui.selectable(String::format("%u  %.*s", i + 1, static_cast<int>(kinds[static_cast<u32>(next.layers[i].type)].size()), kinds[static_cast<u32>(next.layers[i].type)].data()), i == m_noise)) m_noise = i;
            changed |= ui.checkbox("On", next.layers[i].enabled);
            ui.popId();
        }
        ui.row(2);
        if (ui.button("New##noise")) {
            NoiseLayer& added = next.layers.emplace();
            added.frequency = 5.0f / work.size();
            added.amplitude = work.size() * 0.03f;
            added.seed = next.layers.size() * 7;
            m_noise = next.layers.size() - 1;
            changed = true;
        }
        ui.beginDisabled(next.layers.empty());
        if (ui.button("Remove##noise")) next.layers.removeAt(m_noise), changed = true;
        ui.endDisabled();
        if (m_noise < next.layers.size()) {
            NoiseLayer& n = next.layers[m_noise];
            u32 kind = static_cast<u32>(n.type), blend = static_cast<u32>(n.blend);
            if (ui.combo("Kind", kind, kinds)) n.type = static_cast<NoiseType>(kind), changed = true;
            if (ui.combo("With those above", blend, blends)) n.blend = static_cast<LayerBlend>(blend), changed = true;
            f32 across = 1.0f / max(n.frequency, 1e-6f);
            if (ui.drag("From hill to hill", across, across * 0.01f, 1.0f, 100000.0f, "%.0f m")) n.frequency = 1.0f / across, changed = true;
            changed |= ui.drag("Height##noise", n.amplitude, max(abs(n.amplitude), 1.0f) * 0.01f, 0.0f, 10000.0f, "%.1f m");
            changed |= ui.drag("Raised by", n.offset, 0.1f, -10000.0f, 10000.0f, "%.1f m");
            changed |= wholeNumber(ui, "Details", n.octaves, 1, 10);
            changed |= ui.slider("Roughness##noise", n.gain, 0.1f, 0.8f);
            changed |= ui.slider("Sharpness", n.exponent, 0.3f, 6.0f);
            ui.tooltip("More: flat valleys and pointed mountains");
            changed |= ui.drag("Winding", n.warp, 0.2f, 0.0f, 10000.0f, "%.0f m");
            bool limited = n.maskMin > -kAny || n.maskMax < kAny;
            if (ui.checkbox("Only where the land is between##noise", limited)) n.maskMin = limited ? 0.0f : -kAny, n.maskMax = limited ? work.land().highest : kAny, changed = true;
            if (limited) {
                Vec2 both{max(n.maskMin, -1e6f), min(n.maskMax, 1e6f)};
                if (ui.drag("Lowest, highest##mask", both, 0.1f)) n.maskMin = both.x, n.maskMax = max(both.x, both.y), changed = true;
                changed |= ui.drag("Soft over", n.maskFade, 0.1f, 0.0f, 10000.0f, "%.1f m");
            }
            changed |= seedOf(ui, n.seed);
        }
    }
    if (ui.section("Island", next.island)) {
        changed |= ui.checkbox("Sea on all sides", next.island);
        ui.beginDisabled(!next.island);
        changed |= ui.slider("Size of the island", next.islandSize, 0.05f, 1.0f);
        changed |= ui.slider("Shore", next.shore, 0.01f, 1.0f);
        changed |= ui.drag("Ground of the sea", next.sea, 0.05f, -10000.0f, 10000.0f, "%.1f m");
        ui.endDisabled();
    }
    if (ui.section("Wear")) {
        changed |= ui.checkbox("Rain", next.rain);
        ui.tooltip("Water runs down, digs gullies and leaves sand in the valleys");
        ui.pushId("rain");
        changed |= ui.slider("How much", next.rainfall, 0.05f, 6.0f);
        changed |= ui.slider("Digs", next.water.erosion, 0.02f, 1.0f);
        changed |= ui.slider("Leaves behind", next.water.deposition, 0.02f, 1.0f);
        changed |= ui.slider("Carries", next.water.capacity, 0.5f, 12.0f);
        changed |= wholeNumber(ui, "Width of gullies", next.water.radius, 1, 8);
        ui.popId();
        changed |= ui.checkbox("Slides", next.slides);
        ui.tooltip("Ground that is too steep comes down");
        ui.pushId("slides");
        f32 steepest = next.loose.talusAngle * kRadiansToDegrees;
        if (ui.slider("Steepest", steepest, 5.0f, 80.0f, "%.0f deg")) next.loose.talusAngle = steepest * kDegreesToRadians, changed = true;
        changed |= wholeNumber(ui, "How long", next.loose.iterations, 1, 300);
        ui.popId();
        ui.beginDisabled((!next.rain && !next.slides) || work.working());
        if (ui.button("Wear down the land as it is")) work.wear(next);
        ui.endDisabled();
        ui.tooltip("Also what was sculpted, once; each time again");
    }
    if (changed) work.make(next, m_keep);
}

void TerrainEditor::sizePanel(ui::Context& ui) {
    const TerrainData& land = work.land();
    if (m_samples == 0) m_samples = static_cast<i32>(land.field.columns()), m_size = work.size();
    if (ui.beginCombo("Samples a side", String::format("%d", m_samples))) {
        for (u32 s = TerrainWork::kSmallest; s <= TerrainWork::kLargest; s = (s - 1) * 2 + 1) {
            if (ui.selectable(String::format("%u", s), static_cast<i32>(s) == m_samples)) m_samples = static_cast<i32>(s);
        }
        ui.endCombo();
    }
    ui.drag("Meters a side", m_size, max(m_size, 1.0f) * 0.005f, 8.0f, 100000.0f, "%.0f m");
    ui.value("Between samples", String::format("%.3g m", static_cast<f64>(m_size) / static_cast<f64>(max(m_samples - 1, 1))));
    ui.checkbox("Stretch what is there", m_stretch);
    ui.tooltip("Otherwise land is cut off, or added, on all sides");
    const bool other = m_samples != static_cast<i32>(land.field.columns()) || abs(m_size - work.size()) > 0.01f;
    ui.beginDisabled(!other);
    if (ui.button("Apply")) {
        work.resize(static_cast<u32>(m_samples), m_size, m_stretch);
        view.speed = max(view.speed, work.size() * 0.06f);
        m_samples = 0;
    }
    ui.endDisabled();
    Vec2 heights{land.lowest, land.highest};
    if (ui.drag("Lowest, highest", heights, 0.1f) && heights.y > heights.x) work.setHeights(heights.x, heights.y);
    ui.tooltip("The land cannot be sculpted beyond them");
}

void TerrainEditor::heightmapPanel(ui::Context& ui) {
    if (m_pictureHighest <= m_pictureLowest) m_pictureHighest = m_pictureLowest + 1.0f;
    pickFile(ui, "Picture", m_picture, ".png .r16 .r32 .pgm");
    ui.tooltip("The brighter, the higher. .r16 and .r32 are raw numbers of 16 and 32 bits");
    Vec2 range{m_pictureLowest, m_pictureHighest};
    if (ui.drag("Black, white", range, 0.1f)) m_pictureLowest = range.x, m_pictureHighest = range.y;
    ui.beginDisabled(m_picture.empty());
    if (ui.button("Take these heights")) {
        Array<u8> file;
        String error;
        const String picture = work.assetOf(m_picture);
        if (platform::readFile(platform::pathJoin(m_work.folder(), picture).cStr(), file) != platform::FileError::None) m_work.say("The picture cannot be read");
        else if (!work.importHeights(file.span(), picture, m_pictureLowest, m_pictureHighest, &error)) m_work.say(String::format("%s: %s", picture.cStr(), error.cStr()));
        m_samples = 0;
    }
    ui.endDisabled();
    ui.separator();
    static constexpr StringView formats[] = {"16 bit .png", "16 bit .r16", "32 bit .r32", "16 bit .pgm"};
    static constexpr const char* endings[] = {"png", "r16", "r32", "pgm"};
    static constexpr HeightmapFormat kinds[] = {HeightmapFormat::Png, HeightmapFormat::Raw16, HeightmapFormat::Raw32, HeightmapFormat::Pgm};
    ui.combo("As", m_format, formats);
    ui.checkbox("With roads and rivers", m_withPaths);
    if (ui.button("Write the heights")) {
        Array<u8> file;
        const StringView name = platform::pathFileName(path());
        const String out = platform::pathJoin(platform::pathParent(path()), String::format("_%.*sHeights.%s", static_cast<int>(name.size() - 8), name.data(), endings[m_format]));
        const bool ok = work.exportHeights(kinds[m_format], m_withPaths, file) && platform::writeFileAtomic(platform::pathJoin(m_work.folder(), out).cStr(), file.data(), file.size()) == platform::FileError::None;
        const TerrainData& from = m_withPaths ? work.ground.land : work.land();
        m_work.say(ok ? String::format("Wrote %s, from %g m to %g m", out.cStr(), static_cast<f64>(from.lowest), static_cast<f64>(from.highest)) : String::format("%s cannot be written", out.cStr()));
    }
}

void TerrainEditor::landPanel(ui::Context& ui) {
    if (ui.section("Size")) sizePanel(ui);
    recipePanel(ui);
    if (ui.section("Heights from a picture", false)) heightmapPanel(ui);
}

void TerrainEditor::brushSettings(ui::Context& ui) {
    ui.drag("Radius", brush.radius, max(brush.radius, 1.0f) * 0.01f, 0.5f, 1000.0f, "%.1f m");
    ui.tooltip("[ and ]");
    const bool shapes = mode == TerrainMode::Shape;
    if (shapes && (brush.tool == TerrainTool::Hole || brush.tool == TerrainTool::Stamp)) return;
    ui.slider("Strength", brush.strength, 0.02f, 1.0f);
    ui.tooltip("Shift+[ and Shift+]");
    static constexpr StringView falloffs[] = {"Soft", "Even", "Hard", "Round"};
    u32 falloff = static_cast<u32>(brush.falloff);
    if (ui.combo("Edge", falloff, falloffs)) brush.falloff = static_cast<Falloff>(falloff);
}

void TerrainEditor::readStamp() {
    Array<u8> file;
    asset::Image image;
    String error;
    if (m_stampFile.empty()) return work.setStampPicture({}, 0, 0);
    if (platform::readFile(platform::pathJoin(m_work.folder(), work.assetOf(m_stampFile)).cStr(), file) != platform::FileError::None) error = "It cannot be read";
    if (!error.empty() || !asset::decodeImage(file.span(), image, &error) || image.width < 2 || image.height < 2) {
        m_work.say(String::format("%s: %s", m_stampFile.cStr(), error.empty() ? "It is too small" : error.cStr()));
        m_stampFile.clear();
        return;
    }
    Array<f32> values;
    values.resize(image.width * image.height);
    for (u32 i = 0; i < values.size(); ++i) values[i] = clamp(image.sample(i % image.width, i / image.width, 0), 0.0f, 1.0f);
    work.setStampPicture(move(values), image.width, image.height);
}

void TerrainEditor::shapePanel(ui::Context& ui) {
    struct Button {
        const char* label;
        TerrainTool tool;
        const char* tip;
    };
    static constexpr Button buttons[] = {
        {"Raise", TerrainTool::Raise, "With Ctrl: lower. With Shift, all tools smooth"},
        {"Smooth", TerrainTool::Smooth, "Also with Shift and any other tool"},
        {"Flatten", TerrainTool::Flatten, "To the height where one begins, or a given one"},
        {"Roughen", TerrainTool::Noise, "Bumps, all the same in one place"},
        {"Weather", TerrainTool::Weather, "What is too steep slides down"},
        {"Stamp", TerrainTool::Stamp, "A whole hill at once; it can be moved until the button is released. With Ctrl: downward"},
        {"Hole", TerrainTool::Hole, "No ground, for caves. With Ctrl: closes it again"},
    };
    for (u32 i = 0; i < 7; ++i) {
        if (i % 4 == 0) ui.row(4);
        if (brush.tool == buttons[i].tool ? ui.primaryButton(buttons[i].label) : ui.button(buttons[i].label)) brush.tool = buttons[i].tool;
        ui.tooltip(buttons[i].tip);
    }
    ui.row(1);
    ui.separator();
    brushSettings(ui);
    switch (brush.tool) {
    case TerrainTool::Flatten:
        ui.checkbox("To the height where one begins", brush.flattenHere);
        if (!brush.flattenHere) ui.drag("Height", brush.flattenTo, 0.05f, -1e5f, 1e5f, "%.2f m");
        break;
    case TerrainTool::Noise: ui.drag("Size of the bumps", brush.noiseSize, 0.05f, 0.1f, 1000.0f, "%.1f m"); break;
    case TerrainTool::Weather: ui.slider("Steepest", brush.steepest, 5.0f, 80.0f, "%.0f deg"); break;
    case TerrainTool::Stamp: {
        static constexpr StringView shapes[] = {"Hill", "Crater", "Table mountain", "Ridge", "A picture"};
        static constexpr StringView blends[] = {"Add", "Not lower than it", "Not higher than it", "Replace"};
        u32 shape = static_cast<u32>(brush.stamp), blend = static_cast<u32>(brush.blend);
        if (ui.combo("Shape", shape, shapes)) brush.stamp = static_cast<StampShape>(shape);
        if (brush.stamp == StampShape::Picture && pickFile(ui, "Picture", m_stampFile, ".png .jpg .jpeg .tga .bmp .hdr")) readStamp();
        ui.drag("Height", brush.stampHeight, 0.05f, 0.0f, 10000.0f, "%.1f m");
        ui.slider("Turned by", brush.stampTurn, -180.0f, 180.0f, "%.0f deg");
        if (ui.combo("With the ground", blend, blends)) brush.blend = static_cast<StampBlend>(blend);
        break;
    }
    default: break;
    }
}

void TerrainEditor::groundPanel(ui::Context& ui) {
    const TerrainData& land = work.land();
    for (u32 i = 0; i < land.layers.size(); ++i) {
        ui.pushId(static_cast<u64>(i));
        if (ui.selectable(land.layers[i].name.empty() ? StringView("Layer") : land.layers[i].name.view(), i == layer)) layer = i;
        ui.popId();
    }
    ui.row(2);
    ui.beginDisabled(land.layers.size() >= TerrainWork::kMostLayers);
    const bool adds = ui.button("New layer");
    ui.endDisabled();
    ui.beginDisabled(land.layers.empty());
    const bool removes = ui.button("Remove layer");
    ui.endDisabled();
    if (adds) {
        MaterialLayer added;
        added.name = String::format("Layer %u", land.layers.size() + 1);
        added.strength = land.layers.empty() ? 1.0f : 0.0f; // where it is painted
        work.addLayer(added);
        layer = work.land().layers.size() - 1;
        return;
    }
    if (removes) return work.removeLayer(layer), clampSelection();
    if (land.layers.empty()) return;
    ui.separator();
    brushSettings(ui);
    ui.label("Drag on the land to paint. Ctrl: the first layer", ui.style().textDim);
    if (land.painted) {
        if (ui.button("By the rules again")) return work.paintByRules();
        ui.tooltip("Forgets what was painted");
    }
    MaterialLayer next = land.layers[layer];
    bool changed = false;
    if (ui.section("How it looks")) {
        changed |= ui.textField("Name", next.name);
        changed |= ui.colorEdit("Color", next.color);
        changed |= pickFile(ui, "Color picture", next.colorTexture, endingsOf("nt::runtime::ColorTexture"));
        changed |= pickFile(ui, "Normal map", next.normalTexture, endingsOf("nt::runtime::DataTexture"));
        changed |= ui.drag("Picture every", next.tiling, 0.02f, 0.05f, 1000.0f, "%.2f m");
        changed |= ui.slider("Roughness", next.roughness, 0.0f, 1.0f);
    }
    if (ui.section("Where it is by itself")) {
        if (land.painted) ui.label("The land is painted: these rules rest", ui.style().textDim);
        else if (layer == 0) ui.label("The first layer is also where no other is", ui.style().textDim);
        changed |= ui.slider("How much", next.strength, 0.0f, 1.0f);
        ui.tooltip("0: only where it is painted");
        changed |= heightLimits(ui, next.minHeight, next.maxHeight, land.lowest, land.highest);
        changed |= ui.drag("Soft over##height", next.heightTransition, 0.05f, 0.0f, 1000.0f, "%.1f m");
        changed |= slopeLimits(ui, next.minSlope, next.maxSlope);
        f32 soft = next.slopeTransition * kRadiansToDegrees;
        if (ui.slider("Soft over##slope", soft, 0.0f, 45.0f, "%.0f deg")) next.slopeTransition = soft * kDegreesToRadians, changed = true;
    }
    if (changed) work.setLayer(layer, next, kMerge + 0x1000 + layer);
}

void TerrainEditor::plantsPanel(ui::Context& ui) {
    const TerrainData& land = work.land();
    for (u32 i = 0; i < land.plants.size(); ++i) {
        ui.pushId(static_cast<u64>(i));
        if (ui.selectable(land.plants[i].name.empty() ? StringView("Plant") : land.plants[i].name.view(), i == plant)) plant = i;
        ui.popId();
    }
    ui.row(3);
    const bool grass = ui.button("New grass"), model = ui.button("New model");
    ui.tooltip("Trees, stones and all else that stands around many times");
    ui.beginDisabled(land.plants.empty());
    const bool removes = ui.button("Remove##plant");
    ui.endDisabled();
    if (grass || model) {
        TerrainPlant added;
        added.name = grass ? "Grass" : "Tree";
        added.rule.layer = land.layers.empty() ? -1 : 0;
        added.rule.density = grass ? 25.0f : 0.008f;
        added.rule.minSpacing = grass ? 1.0f : 5.0f;
        added.rule.seed = land.plants.size() + 1;
        if (grass) added.distance = 45.0f, added.grass.width = 0.05f;
        work.addPlant(added);
        plant = work.land().plants.size() - 1;
        return;
    }
    if (removes) return work.removePlant(plant), clampSelection();
    if (land.plants.empty()) return;
    ui.separator();
    const bool painted = !land.plants[plant].growth.empty();
    ui.row(2);
    if (!painted ? ui.primaryButton("Everywhere") : ui.button("Everywhere")) return work.growEverywhere(plant);
    ui.tooltip("Where its rules allow it");
    if (ui.button("Nowhere")) return work.growNowhere(plant);
    ui.tooltip("Then drag on the land to let it grow there");
    brushSettings(ui);
    ui.label("Drag on the land: it grows there. Ctrl: it goes", ui.style().textDim);

    TerrainPlant next = TerrainWork::settingsOf(land.plants[plant]);
    bool changed = false;
    if (ui.section("Plant")) {
        changed |= ui.textField("Name", next.name);
        changed |= pickFile(ui, "Model", next.model, endingsOf("nt::runtime::Model"));
        ui.tooltip("None: blades of grass");
        if (!next.model.empty()) {
            changed |= pickFile(ui, "Collider", next.collider, ".collider");
            changed |= ui.checkbox("Shadows", next.castShadows);
        } else {
            changed |= ui.drag("Height##grass", next.grass.height, 0.005f, 0.01f, 10.0f, "%.2f m");
            changed |= ui.drag("Width##grass", next.grass.width, 0.0005f, 0.001f, 1.0f, "%.3f m");
            changed |= ui.slider("Bend", next.grass.bend, 0.0f, 1.0f);
            changed |= ui.slider("Wind", next.grass.wind, 0.0f, 1.0f);
            changed |= ui.colorEdit("Color below", next.grass.baseColor);
            changed |= ui.colorEdit("Color above", next.grass.tipColor);
        }
        f32 distance = next.viewDistance();
        if (ui.drag("Seen up to", distance, 0.5f, 5.0f, 5000.0f, "%.0f m")) next.distance = distance, changed = true;
    }
    if (ui.section("Where it grows")) {
        ScatterRule& r = next.rule;
        f32 each = r.density * 100.0f;
        if (ui.drag("On 10 x 10 m", each, max(each, 0.01f) * 0.01f, 0.0f, 6400.0f, "%.3g")) r.density = each * 0.01f, changed = true;
        if (!next.model.empty()) changed |= ui.drag("Apart", r.minSpacing, 0.01f, 0.0f, 1000.0f, "%.2f m");
        changed |= pickLayer(ui, "On", r.layer, "Any ground");
        if (r.layer >= 0) changed |= ui.slider("With at least", r.minLayerWeight, 0.01f, 1.0f);
        changed |= heightLimits(ui, r.minHeight, r.maxHeight, land.lowest, land.highest);
        changed |= slopeLimits(ui, r.minSlope, r.maxSlope);
        Vec2 sizes{r.minScale, r.maxScale};
        if (ui.drag("Smallest, largest", sizes, 0.005f)) r.minScale = max(sizes.x, 0.01f), r.maxScale = max(sizes.y, r.minScale), changed = true;
        changed |= ui.checkbox("Leans with the ground", r.alignToNormal);
        changed |= ui.drag("Sunk by", r.sink, 0.005f, -100.0f, 100.0f, "%.2f m");
        changed |= seedOf(ui, r.seed);
    }
    if (changed) work.setPlant(plant, next, kMerge + 0x2000 + plant);
}

void TerrainEditor::pathsPanel(ui::Context& ui) {
    const TerrainData& land = work.land();
    for (u32 i = 0; i < land.paths.size(); ++i) {
        ui.pushId(static_cast<u64>(i));
        const TerrainPath& p = land.paths[i];
        const StringView name = !p.name.empty() ? p.name.view() : p.kind == TerrainPath::Kind::River ? StringView("River") : StringView("Road");
        if (ui.selectable(name, i == selectedPath)) selectedPath = i, selectedPoint = kNone;
        ui.popId();
    }
    ui.row(3);
    const bool road = ui.button("New road"), river = ui.button("New river");
    ui.beginDisabled(selectedPath == kNone);
    const bool removes = ui.button("Remove##path");
    ui.endDisabled();
    if (road || river) {
        TerrainPath added;
        added.kind = river ? TerrainPath::Kind::River : TerrainPath::Kind::Road;
        added.name = river ? "River" : "Road";
        added.width = river ? 8.0f : 5.0f;
        for (u32 l = 0; l < land.layers.size() && road; ++l) { // of what roads are made of
            if (land.layers[l].name == "Dirt" || land.layers[l].name == "Road" || land.layers[l].name == "Gravel") added.layer = static_cast<i32>(l);
        }
        work.addPath(added);
        selectedPath = work.land().paths.size() - 1;
        selectedPoint = kNone;
        return;
    }
    if (removes) {
        selectedPoint = kNone;
        return removePoint();
    }
    if (selectedPath == kNone) {
        ui.label("Click on a path to change it", ui.style().textDim);
        return;
    }
    TerrainPath next = land.paths[selectedPath];
    const bool flows = next.kind == TerrainPath::Kind::River;
    ui.label(next.points.size() < 2 ? "Click on the land to set its points" : flows ? "It flows from the first point to the last" : "Click on the land for more points", ui.style().textDim);
    bool changed = ui.textField("Name", next.name);
    changed |= ui.drag(flows ? "Width of the water" : "Width", next.width, 0.02f, 0.2f, 500.0f, "%.1f m");
    changed |= ui.drag(flows ? "Banks" : "Slopes beside it", next.side, 0.02f, 0.0f, 500.0f, "%.1f m");
    if (flows) {
        changed |= ui.drag("Depth", next.depth, 0.02f, 0.0f, 500.0f, "%.1f m");
    } else {
        if (ui.checkbox("At the height of its points", next.level)) {
            for (Vec3& p : next.points) p.y = work.land().field.sample(land.field.origin().x + p.x, land.field.origin().z + p.z) - land.field.origin().y; // from where they are now
            changed = true;
        }
        ui.tooltip("For dams and cuts. Otherwise it follows the ground");
        if (!next.level) changed |= ui.drag("Even over", next.smoothing, 0.1f, 0.0f, 1000.0f, "%.0f m");
    }
    changed |= ui.checkbox("Closed", next.closed);
    ui.tooltip("From the last point back to the first");
    changed |= pickLayer(ui, "Painted with", next.layer, "Nothing");
    changed |= pickFile(ui, flows ? "Water" : "Surface", next.material, ".material");
    ui.tooltip(flows ? "None: plain water" : "None: only painted");
    changed |= ui.drag("Picture every##path", next.repeat, 0.02f, 0.05f, 1000.0f, "%.2f m");
    if (changed) work.setPath(selectedPath, next, "Path", kMerge + 0x3000 + selectedPath);
    if (selectedPoint == kNone || selectedPoint >= next.points.size()) return;
    ui.separator();
    ui.label(String::format("Point %u of %u", selectedPoint + 1, next.points.size()), ui.style().accent);
    Vec3 place = next.points[selectedPoint];
    if (ui.drag("Place", place, 0.05f)) {
        next.points[selectedPoint] = place;
        work.setPath(selectedPath, next, "Move a point", kMerge + 0x4000 + selectedPoint);
    }
    if (ui.button("Remove the point")) removePoint();
    ui.tooltip("Del");
}

void TerrainEditor::panel(ui::Context& ui) {
    static constexpr const char* names[] = {"Land##mode", "Shape##mode", "Ground##mode", "Plants##mode", "Paths##mode"};
    static constexpr const char* tips[] = {"1: size, noise, rain, heightmaps", "2: sculpt", "3: layers of grass, rock and so on", "4: grass, trees and stones", "5: roads and rivers"};
    ui.row(5);
    for (u32 i = 0; i < 5; ++i) {
        const TerrainMode m = static_cast<TerrainMode>(i);
        if (mode == m ? ui.primaryButton(names[i]) : ui.button(names[i])) mode = m;
        ui.tooltip(tips[i]);
    }
    ui.separator();
    ui.pushId(static_cast<u64>(mode));
    switch (mode) {
    case TerrainMode::Land: landPanel(ui); break;
    case TerrainMode::Shape: shapePanel(ui); break;
    case TerrainMode::Ground: groundPanel(ui); break;
    case TerrainMode::Plants: plantsPanel(ui); break;
    case TerrainMode::Paths: pathsPanel(ui); break;
    }
    ui.popId();
}

} // namespace nt::editor
