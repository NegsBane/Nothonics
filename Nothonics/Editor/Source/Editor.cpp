#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Editor/Editor.h>
#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>

namespace nt::editor {

using platform::Event;
using platform::EventType;
using platform::Key;
using platform::MouseButton;
using ui::Color;
using ui::Rect;

static constexpr const char* kLog = "Editor";
static constexpr f32 kTopHeight = 84.0f, kTabHeight = 34.0f, kStatusHeight = 26.0f;
static constexpr const char* kViewNames[] = {"Perspective", "From above", "From the front", "From the right"};

Editor::~Editor() = default;

// --- Start and end --------------------------------------------------------------------------------------------------------

void Editor::onTypes(runtime::ComponentTypes& types) {
    if (!m_desc.game.create) return;
    runtime::Game* const game = m_desc.game.create();
    game->onTypes(types);
    m_desc.game.destroy(game);
}

bool Editor::onStart(runtime::Engine& engine) {
    m_engine = &engine;
    engine.clearColor = {0.02f, 0.02f, 0.025f, 1};
    if (!engine.headless()) {
        engine.scene().outlines[1] = {.color = {1.0f, 0.55f, 0.1f, 1}, .width = 2.0f};
        engine.scene().outlines[2] = {.color = {1.0f, 0.8f, 0.3f, 1}, .width = 3.0f};
    }
    m_work = makeUnique<Workspace>(engine, m_desc.folder);
    m_watcher.start(m_desc.folder.cStr());
    for (u32 i = 0; i < kViews; ++i) {
        m_views[i].kind = static_cast<ViewKind>(i);
        runtime::CameraView camera;
        camera.order = static_cast<i32>(i);
        camera.active = false;
        m_cameras[i] = engine.world().create(ecs::LocalTransform{}, move(camera), runtime::EditorCamera{});
    }
    m_assets.onOpen = [this](StringView path) { openFile(path); };
    m_stage.picture.beforeItGoes = [this] {
        if (m_stageImage != 0) m_engine->uiRenderer().removeImage(m_stageImage);
        m_stageImage = 0;
    };
    m_play.picture.beforeItGoes = [this] {
        if (m_playImage != 0) m_engine->uiRenderer().removeImage(m_playImage);
        m_playImage = 0;
    };
    runtime::loadProject(nullptr, m_desc.folder.cStr(), m_project);
    m_savedProject = runtime::writeProject(m_project);

    String wanted = m_desc.scene;
    if (engine.hasUi()) loadSettings(engine.ui());
    if (wanted.empty() && m_desc.remember) wanted = m_nextPath;
    if (wanted.empty()) wanted = m_project.firstScene;
    m_nextPath.clear();
    m_work->newScene();
    if (!wanted.empty()) {
        String error;
        if (!m_work->open(wanted, &error)) NT_LOG_WARNING(kLog, "%s: %s", wanted.cStr(), error.cStr());
    }
    m_console.setOpen(true, false);
    return true;
}

void Editor::onStop(runtime::Engine&) {
    m_play.stop();
    showScene();
    for (AssetEditor* asset : m_assetEditors) asset->dispose();
    m_assetEditors.clear();
    m_stage.stop();
    saveSettings();
    m_watcher.stop();
    m_work.reset();
}

bool Editor::onClose(runtime::Engine&) {
    if (!modified(Next::Quit, {})) return true;
    ask(Next::Quit);
    return false;
}

String Editor::settingsPath() const {
    String folder;
    platform::knownFolderPath(platform::KnownFolder::UserData, folder);
    const u64 number = hash64(m_desc.folder.cStr(), m_desc.folder.size(), 0x4564ull);
    return platform::pathJoin(folder, String::format("Editor/%016llx.json", static_cast<unsigned long long>(number)));
}

void Editor::newWindowPlaces(ui::Context& ui) {
    ui.dock("Objects", "main", ui::DockSide::Left, 0.18f);
    ui.dock("Inspector", "main", ui::DockSide::Right, 0.25f);
    ui.dock("Console", "main", ui::DockSide::Bottom, 0.28f);
    ui.dockBeside("Timeline", "Console", ui::DockSide::Middle);
    ui.dockBeside("Assets", "Console", ui::DockSide::Middle); // the last one is in front
}

void Editor::loadSettings(ui::Context& ui) {
    JsonDocument json;
    String text;
    const bool known = m_desc.remember && platform::readTextFile(settingsPath().cStr(), text) == platform::FileError::None && json.parse(text);
    const JsonValue& root = json.root();
    if (!known || !ui.loadLayout(root["layout"].asString())) newWindowPlaces(ui);
    else if (!root["timeline"].asBool()) { // it is newer than the layout
        ui.dockBeside("Timeline", "Console", ui::DockSide::Middle);
        ui.focusWindow("Assets");
    }
    if (!known) return;
    m_nextPath = root["scene"].asString();
    if (!m_work->files.has(m_nextPath)) m_nextPath.clear();
    m_tools.snap.on = root["snap"].asBool();
    const auto number = [&](StringView key, f32& value) {
        if (root[key].isNumber() && root[key].asNumber() > 0.0) value = static_cast<f32>(root[key].asNumber());
    };
    number("snapMove", m_tools.snap.move);
    number("snapRotate", m_tools.snap.rotate);
    number("snapScale", m_tools.snap.scale);
    m_tools.local = root["local"].asBool();
    if (root["views"].isNumber()) setViewCount(static_cast<u32>(root["views"].asInt()));
    const JsonValue& view = root["view"];
    if (view.size() != 6) return;
    f32 v[6];
    for (u32 i = 0; i < 6; ++i) v[i] = static_cast<f32>(view[i].asNumber());
    m_views[0].focus = {v[0], v[1], v[2]};
    m_views[0].distance = clamp(v[3], 0.05f, 5000.0f);
    m_views[0].yaw = v[4];
    m_views[0].pitch = clamp(v[5], -1.55f, 1.55f);
}

void Editor::saveSettings() {
    if (!m_desc.remember || !m_engine->hasUi()) return;
    m_layout.clear();
    m_engine->ui().saveLayout(m_layout);
    String text;
    JsonWriter json(text, true);
    json.beginObject().key("scene").string(m_work->path()).key("snap").boolean(m_tools.snap.on);
    json.key("snapMove").number(m_tools.snap.move).key("snapRotate").number(m_tools.snap.rotate).key("snapScale").number(m_tools.snap.scale);
    json.key("timeline").boolean(true).key("local").boolean(m_tools.local).key("views").integer(m_viewCount);
    const Viewport& v = m_views[0];
    json.key("view").beginArray(true).number(v.focus.x).number(v.focus.y).number(v.focus.z).number(v.distance).number(v.yaw).number(v.pitch).endArray();
    json.key("layout").string(m_layout).endObject();
    const String path = settingsPath();
    platform::createDirectory(String(platform::pathParent(path)).cStr());
    platform::writeFileAtomic(path.cStr(), text.cStr(), text.size());
}

// --- Files -----------------------------------------------------------------------------------------------------------------

bool Editor::modified(Next next, StringView path) const {
    if (next != Next::CloseAsset && m_work->document.modified()) return true;
    if (next == Next::New || next == Next::Open) return false;
    for (const AssetEditor* asset : m_assetEditors) {
        if (asset->modified() && (next == Next::Quit || asset->path() == path)) return true;
    }
    return false;
}

void Editor::ask(Next next, StringView path) {
    m_next = next;
    m_nextPath = path;
    if (modified(next, path)) m_askChanges = true;
    else go(next, path);
}

void Editor::go(Next next, StringView path) {
    m_next = Next::Nothing;
    const String file(path); // may be ours
    switch (next) {
    case Next::Nothing: break;
    case Next::New: m_work->newScene(); break;
    case Next::Open: {
        String error;
        if (!m_work->open(file, &error)) m_work->say(String::format("%s: %s", file.cStr(), error.cStr()));
        break;
    }
    case Next::Quit: requestQuit(); break;
    case Next::CloseAsset: closeAsset(file); break;
    }
    if (next == Next::New || next == Next::Open) showScene();
}

void Editor::openFile(StringView path) {
    if (path.endsWith(".scene") || path.endsWith(".prefab")) return ask(Next::Open, path);
    if (openAsset(path)) return;
    platform::openExternally(platform::pathJoin(m_desc.folder, path));
}

// --- Other editors ----------------------------------------------------------------------------------------------------------------

// False: there is none for this kind of file
bool Editor::openAsset(StringView path) {
    for (u32 i = 0; i < m_assetEditors.size(); ++i) {
        if (m_assetEditors[i]->path() == path) return showAsset(i), true;
    }
    AssetEditor* const asset = makeAssetEditor(path, *m_work, m_stage);
    if (!asset) return false;
    String error;
    if ((!m_stage.running() && !m_stage.start(m_engine->device(), m_desc.folder, &error)) || !asset->open(path, &error)) {
        m_work->say(String::format("%s: %s", String(path).cStr(), error.cStr()));
        asset->dispose();
        return true;
    }
    asset->tools = &m_tools;
    asset->view.show(asset->bounds());
    m_assetEditors.push(asset);
    showAsset(m_assetEditors.size() - 1);
    return true;
}

void Editor::showAsset(u32 index) {
    if (index == m_shown) return;
    endHold();
    if (m_play.running()) stopPlaying();
    if (AssetEditor* before = shownAsset()) {
        before->hide();
        m_stage.clear();
    }
    m_shown = index < m_assetEditors.size() ? index : kScene;
    if (AssetEditor* now = shownAsset()) {
        now->show();
        if (now->hasTimeline() && m_engine->hasUi()) m_engine->ui().focusWindow("Timeline");
    }
    m_seenSelection = m_work->selectionVersion();
}

void Editor::closeAsset(StringView path) {
    for (u32 i = 0; i < m_assetEditors.size(); ++i) {
        if (m_assetEditors[i]->path() != path) continue;
        const u32 shown = m_shown;
        if (shown == i) showScene();
        m_assetEditors[i]->dispose();
        m_assetEditors.removeAt(i);
        if (shown != kScene && shown > i) m_shown = shown - 1;
        return;
    }
}

void Editor::saveAsset(AssetEditor& asset) {
    String error;
    m_work->say(asset.save(&error) ? String::format("Saved %s", asset.path().cStr()) : error);
}

void Editor::undo() {
    if (AssetEditor* asset = shownAsset()) asset->undo();
    else m_work->document.undo();
}
void Editor::redo() {
    if (AssetEditor* asset = shownAsset()) asset->redo();
    else m_work->document.redo();
}

void Editor::save(bool as) {
    if (AssetEditor* asset = shownAsset(); asset && m_next == Next::Nothing) return saveAsset(*asset);
    if (as || m_work->path().empty()) {
        m_saveAs = m_work->path().empty() ? String("Levels/New.scene") : m_work->path();
        m_dialogError.clear();
        m_askSave = true;
        return;
    }
    String error;
    if (m_work->save(m_work->path(), &error)) m_work->say(String::format("Saved %s", m_work->path().cStr()));
    else m_work->say(move(error));
    if (m_next != Next::Nothing && !m_work->document.modified()) go(m_next, m_nextPath);
}

// --- Playing ----------------------------------------------------------------------------------------------------------------

void Editor::startPlaying() {
    endHold();
    showScene();
    PlaySession::Desc desc;
    desc.device = m_engine->device();
    desc.folder = m_desc.folder;
    desc.scene = m_work->document.write(m_work->types());
    desc.game = m_desc.game;
    desc.engine = m_desc.gameEngine;
    desc.view = m_views[m_active].camera();
    String error;
    if (!m_play.start(desc, &error)) return m_work->say(move(error));
    m_playFocus = true;
    m_work->say("The game runs. F5 ends it, F6 lets it stand still");
}

void Editor::startCooking() {
    if (modified(Next::Quit, {})) return m_work->say("Save everything first: the game gets what is in the files");
    m_cook.start(m_desc.folder);
    m_work->say("Cooking the assets...");
}

void Editor::stopPlaying() {
    m_play.stop();
    m_playFocus = false;
    if (m_window) platform::setCursorMode(m_window, platform::CursorMode::Normal);
    m_work->say("The game has ended");
}

// --- Views -------------------------------------------------------------------------------------------------------------------

void Editor::setViewCount(u32 count) {
    m_viewCount = count >= 4 ? 4 : count == 2 ? 2 : 1;
    m_active = 0;
}

void Editor::layOutViews(const Rect& area) {
    m_area = area;
    const Vec2 half = area.size() * 0.5f;
    const f32 scale = m_engine->ui().scale();
    if (AssetEditor* asset = shownAsset()) asset->view.rect = area, asset->view.scale = scale;
    for (u32 i = 0; i < kViews; ++i) {
        Viewport& view = m_views[i];
        view.scale = scale;
        if (m_viewCount == 1) view.rect = area;
        else if (m_viewCount == 2) view.rect = Rect::at(area.min + Vec2{static_cast<f32>(i) * half.x, 0}, {half.x, area.height()});
        else view.rect = Rect::at(area.min + Vec2{static_cast<f32>(i & 1) * half.x, static_cast<f32>(i >> 1) * half.y}, half);
    }
}

Viewport* Editor::viewAt(Vec2 mouse) {
    if (AssetEditor* asset = shownAsset()) return asset->view.rect.contains(mouse) ? &asset->view : nullptr;
    for (u32 i = 0; i < m_viewCount; ++i) {
        if (m_views[i].rect.contains(mouse)) return &m_views[i];
    }
    return nullptr;
}

void Editor::updateViews(f64 deltaSeconds) {
    Viewport& active = activeView();
    if (m_hold == Hold::Look) {
        const auto axis = [&](u32 plus, u32 minus) { return (m_keys[plus] ? 1.0f : 0.0f) - (m_keys[minus] ? 1.0f : 0.0f); };
        const Vec3 way{axis(3, 1), axis(4, 5), axis(2, 0)};
        if (way.x != 0.0f || way.y != 0.0f || way.z != 0.0f) {
            active.fly(way * (m_shift ? 4.0f : 1.0f), static_cast<f32>(min(deltaSeconds, 0.1)));
            m_moved = true;
        }
    }
    Vec2 screen{1.0f, 1.0f};
    if (rhi::Device* device = m_engine->device()) {
        const platform::Extent2D extent = rhi::swapchainExtent(device);
        screen = {max(static_cast<f32>(extent.width), 1.0f), max(static_cast<f32>(extent.height), 1.0f)};
    }
    for (u32 i = 0; i < kViews; ++i) {
        const Viewport& view = m_views[i];
        const render::Camera lens = view.camera();
        ecs::World& world = m_engine->world();
        world.getMut<ecs::LocalTransform>(m_cameras[i])->value = {lens.position, lens.rotation, {1, 1, 1}};
        runtime::CameraView& camera = *world.getMut<runtime::CameraView>(m_cameras[i]);
        camera.lens = lens;
        camera.viewport = {view.rect.min.x / screen.x, view.rect.min.y / screen.y, view.rect.width() / screen.x, view.rect.height() / screen.y};
        camera.active = i < m_viewCount && !m_play.running() && !shownAsset() && !view.rect.empty();
    }
}

void Editor::focusSelection() {
    if (AssetEditor* asset = shownAsset()) {
        Aabb box = asset->bounds();
        if (length(box.size()) < 0.02f) box.expand(box.min - Vec3{0.02f}), box.expand(box.max + Vec3{0.02f});
        return asset->view.show(box);
    }
    Aabb box = Aabb::empty();
    for (const NodeId node : m_work->selection()) {
        const Aabb one = m_work->view.boundsOf(node);
        if (one.max.x >= one.min.x) box.expand(one.min), box.expand(one.max);
        else box.expand(m_work->document.worldPlace(node).translation);
    }
    if (m_work->selection().empty()) {
        // Without what is far larger than most, such as the sea or the ground
        Array<Aabb> boxes;
        Array<f32> sizes;
        for (const NodeId node : m_work->document.children()) {
            const Aabb one = m_work->view.boundsOf(node);
            if (one.max.x < one.min.x) continue;
            boxes.push(one);
            sizes.push(length(one.max - one.min));
        }
        sort(sizes.span(), [](f32 a, f32 b) { return a < b; });
        const f32 usual = sizes.empty() ? 0.0f : sizes[sizes.size() / 2] * 8.0f;
        for (const Aabb& one : boxes) {
            if (length(one.max - one.min) <= usual) box.expand(one.min), box.expand(one.max);
        }
    }
    if (box.max.x < box.min.x) return;
    if (length(box.max - box.min) < 0.5f) box.expand(box.min - Vec3{0.5f}), box.expand(box.max + Vec3{0.5f});
    for (Viewport& view : m_views) view.show(box);
}

// --- Things without a body ----------------------------------------------------------------------------------------------------

bool Editor::hasIcon(NodeId node, u32& letter) const {
    const Entity entity = m_work->view.entityOf(node);
    if (entity.isNull()) return false;
    const ecs::World& world = m_engine->world();
    if (world.has<runtime::LightSource>(entity) || world.has<runtime::LightSource2D>(entity)) letter = 'L';
    else if (world.has<runtime::SunLight>(entity)) letter = 'O';
    else if (world.has<runtime::CameraView>(entity) || world.has<runtime::Camera2DView>(entity)) letter = 'C';
    else if (world.has<runtime::AudioSource>(entity)) letter = 'S';
    else if (world.has<runtime::ParticleEmitter>(entity)) letter = 'P';
    else if (world.has<runtime::Primitive>(entity) || world.has<runtime::ModelAsset>(entity) || world.has<runtime::TerrainAsset>(entity) || world.has<runtime::SpriteAsset>(entity)) return false;
    else letter = static_cast<u8>(m_work->document.children(node).empty() ? '+' : '.');
    return true;
}

// Views from the front and the side see the ground from its edge: they have a grid of their own
static void drawFlatGrid(ui::DrawList& list, const Viewport& view) {
    const f32 pixels = view.rect.height() / view.height; // per meter
    f32 step = 0.01f;
    while (step * pixels < 12.0f * view.scale) step *= 10.0f;
    const Vec3 center = view.focus;
    const f32 across = view.kind == ViewKind::Right ? -center.z : center.x;
    const Vec2 middle = view.rect.center();
    list.pushClip(view.rect);
    const auto shade = [](f32 n) { return abs(n) < 0.5f ? 0.8f : abs(n - floor(n / 10.0f + 0.5f) * 10.0f) < 0.5f ? 0.28f : 0.12f; };
    for (f32 n = ceil((across - view.rect.width() * 0.5f / pixels) / step); n * step < across + view.rect.width() * 0.5f / pixels; n += 1.0f) {
        const f32 x = floor(middle.x + (n * step - across) * pixels) + 0.5f;
        list.line({x, view.rect.min.y}, {x, view.rect.max.y}, (abs(n) < 0.5f ? Color::hex(0x6CCB4A) : Color::hex(0x10141C)).faded(shade(n)));
    }
    for (f32 n = ceil((center.y - view.rect.height() * 0.5f / pixels) / step); n * step < center.y + view.rect.height() * 0.5f / pixels; n += 1.0f) {
        const f32 y = floor(middle.y - (n * step - center.y) * pixels) + 0.5f;
        const Color axis = view.kind == ViewKind::Right ? Color::hex(0x4A8CF0) : Color::hex(0xE05050);
        list.line({view.rect.min.x, y}, {view.rect.max.x, y}, (abs(n) < 0.5f ? axis : Color::hex(0x10141C)).faded(shade(n)));
    }
    list.popClip();
}

void Editor::drawIcons(ui::DrawList& list, const Viewport& view) {
    if (!m_icons) return;
    Array<NodeId> all;
    m_work->document.all(all);
    const f32 s = view.scale;
    const ui::TextStyle style{m_engine->ui().fontFamily(), 11.0f * s};
    list.pushClip(view.rect);
    for (const NodeId node : all) {
        u32 letter = 0;
        Vec2 at;
        if (!hasIcon(node, letter) || !view.project(m_work->document.worldPlace(node).translation, at) || !view.rect.contains(at)) continue;
        const bool selected = m_work->selected(node);
        if (letter == '.' || letter == '+') {
            list.circle(at, (selected ? 4.5f : 3.0f) * s, selected ? Color::hex(0xFFC457) : Color::hex(0xB8BECC, 160));
            continue;
        }
        const Color color = letter == 'L' || letter == 'O' ? Color::hex(0xFFD75E) : letter == 'C' ? Color::hex(0x7FB2FF) : letter == 'S' ? Color::hex(0x8CE08A) : Color::hex(0xE7A0FF);
        const f32 radius = 9.0f * s;
        list.box({at - Vec2{radius}, at + Vec2{radius}}, {.fill = Color::hex(0x14161D, 200), .border = selected ? Color::hex(0xFFFFFF) : color, .borderWidth = (selected ? 2.5f : 1.5f) * s, .radius = radius});
        const char text[] = {static_cast<char>(letter), 0};
        const Vec2 size = ui::measureText(style, text);
        list.text(at - size * 0.5f, style, text, color);
    }
    list.popClip();
}

NodeId Editor::iconAt(const Viewport& view, Vec2 mouse) const {
    if (!m_icons) return kNoNode;
    Array<NodeId> all;
    m_work->document.all(all);
    NodeId best = kNoNode;
    f32 nearest = 10.0f * view.scale;
    for (const NodeId node : all) {
        u32 letter = 0;
        Vec2 at;
        if (!hasIcon(node, letter) || !view.project(m_work->document.worldPlace(node).translation, at)) continue;
        bool locked = false;
        for (NodeId n = node; n != kNoNode; n = m_work->document.find(n)->parent) locked = locked || m_work->document.find(n)->locked;
        const f32 distance = length(at - mouse) + (letter == '.' || letter == '+' ? 4.0f * view.scale : 0.0f);
        if (locked || distance >= nearest) continue;
        nearest = distance;
        best = node;
    }
    return best;
}

// Finer near the ground, always around where one looks
static void drawGrid(render::DebugDraw& lines, const Viewport& view, f32 finest) {
    const f32 height = view.kind == ViewKind::Perspective ? view.distance : view.height;
    f32 step = finest;
    while (step * 40.0f < height) step *= 10.0f;
    const f32 size = step * 100.0f;
    const Vec3 center{floor(view.focus.x / step + 0.5f) * step, 0, floor(view.focus.z / step + 0.5f) * step};
    const LinearColor faint{0.35f, 0.37f, 0.42f, 0.35f}, strong{0.45f, 0.48f, 0.55f, 0.6f};
    for (i32 i = -50; i <= 50; ++i) {
        const f32 x = center.x + static_cast<f32>(i) * step, z = center.z + static_cast<f32>(i) * step, half = size * 0.5f;
        const auto tenth = [&](f32 at) { return abs(at / step - floor(at / (step * 10.0f) + 0.5f) * 10.0f) < 0.5f; };
        const LinearColor alongZ = abs(x) < step * 0.5f ? LinearColor{0.2f, 0.35f, 0.9f, 0.9f} : tenth(x) ? strong : faint;
        const LinearColor alongX = abs(z) < step * 0.5f ? LinearColor{0.9f, 0.25f, 0.25f, 0.9f} : tenth(z) ? strong : faint;
        lines.line({x, 0, center.z - half}, {x, 0, center.z + half}, alongZ);
        lines.line({center.x - half, 0, z}, {center.x + half, 0, z}, alongX);
    }
}

void Editor::drawHelpers() {
    if (m_engine->headless()) return;
    if (AssetEditor* asset = shownAsset()) {
        if (m_tools.grid && asset->wantsGrid()) drawGrid(m_stage.engine().debugDraw(), asset->view, 0.1f);
        return;
    }
    render::DebugDraw& lines = m_engine->debugDraw();
    if (m_tools.grid && !m_play.running()) drawGrid(lines, m_views[m_active], 1.0f);
    ecs::World& world = m_engine->world();
    for (const NodeId node : m_work->selection()) {
        const Entity entity = m_work->view.entityOf(node);
        if (entity.isNull()) continue;
        const Transform place = m_work->document.worldPlace(node);
        const LinearColor green{0.3f, 1.0f, 0.45f, 0.9f}, yellow{1.0f, 0.85f, 0.3f, 0.8f}, blue{0.4f, 0.7f, 1.0f, 0.9f};
        if (const auto* collider = world.get<runtime::Collider>(entity)) {
            const physics::Shape& shape = collider->shape;
            using Type = physics::Shape::Type;
            if (shape.type == Type::Box) {
                const Transform box{place.translation, place.rotation, shape.box.halfExtents * 2.0f};
                lines.box(box.toMat4(), green, 0.0f, false);
            } else if (shape.type == Type::Sphere) {
                lines.sphere(place.translation, shape.sphere.radius, green, 32, 0.0f, false);
            } else if (shape.type == Type::Capsule) {
                const Vec3 up = place.rotation.rotate({0, shape.capsule.halfHeight, 0});
                lines.sphere(place.translation + up, shape.capsule.radius, green, 24, 0.0f, false);
                lines.sphere(place.translation - up, shape.capsule.radius, green, 24, 0.0f, false);
                const Vec3 sides[] = {{shape.capsule.radius, 0, 0}, {-shape.capsule.radius, 0, 0}, {0, 0, shape.capsule.radius}, {0, 0, -shape.capsule.radius}};
                for (const Vec3& side : sides) lines.line(place.translation + up + place.rotation.rotate(side), place.translation - up + place.rotation.rotate(side), green, 0.0f, false);
            }
        }
        if (const auto* source = world.get<runtime::LightSource>(entity)) {
            const Vec3 ahead = place.rotation.rotate({0, 0, -1});
            if (source->light.type == render::gpu::LightType::Spot) {
                const f32 radius = source->light.range * tan(min(source->light.outerAngle, 1.5f));
                const Vec3 end = place.translation + ahead * source->light.range;
                lines.circle(end, ahead, radius, yellow, 40, 0.0f, false);
                const Vec3 x = place.rotation.rotate({radius, 0, 0}), y = place.rotation.rotate({0, radius, 0});
                const Vec3 rim[] = {end + x, end - x, end + y, end - y};
                for (const Vec3& p : rim) lines.line(place.translation, p, yellow, 0.0f, false);
            } else {
                lines.sphere(place.translation, source->light.range, yellow, 48, 0.0f, false);
            }
        }
        if (world.has<runtime::SunLight>(entity)) lines.arrow(place.translation, place.translation + place.rotation.rotate({0, 0, -2}), yellow, 0.3f, 0.0f, false);
        if (const auto* camera = world.get<runtime::CameraView>(entity)) {
            render::Camera lens = camera->lens;
            lens.position = place.translation;
            lens.rotation = place.rotation;
            lens.farPlane = lens.farPlane > 0.0f ? min(lens.farPlane, 8.0f) : 8.0f;
            lines.frustum(lens.projectionMatrix(16.0f / 9.0f) * lens.view(), blue, 0.0f, false);
        }
        if (const auto* blocker = world.get<runtime::NavBlocker>(entity)) {
            const Transform box{place.translation + blocker->center, {}, blocker->halfExtents * 2.0f};
            lines.box(box.toMat4(), blue, 0.0f, false);
        }
        if (const auto* probe = world.get<runtime::ReflectionProbe>(entity)) {
            const Transform box{place.translation, {}, probe->halfExtents * 2.0f};
            lines.box(box.toMat4(), blue, 0.0f, false);
        }
    }
}

// --- The mouse in the scene ----------------------------------------------------------------------------------------------------

Transform Editor::gizmoPivot() const { return m_work->pivot(m_tools.local || m_tools.mode == GizmoMode::Scale); }

void Editor::click(Vec2 mouse, bool add) {
    const Viewport* view = viewAt(mouse);
    if (!view) return;
    NodeId node = iconAt(*view, mouse);
    if (node == kNoNode) {
        Hit hit;
        if (m_work->view.pick(view->ray(mouse), hit)) node = hit.node;
    }
    if (node != kNoNode || !add) m_work->select(node, add);
}

void Editor::selectBox(Vec2 from, Vec2 to, bool add) {
    const Rect box{{min(from.x, to.x), min(from.y, to.y)}, {max(from.x, to.x), max(from.y, to.y)}};
    const Viewport& view = m_views[m_active];
    Array<NodeId> all, inside;
    if (add) {
        for (const NodeId node : m_work->selection()) inside.push(node);
    }
    m_work->document.all(all);
    for (const NodeId node : all) {
        Vec2 at;
        const Aabb bounds = m_work->view.boundsOf(node);
        const Vec3 middle = bounds.max.x >= bounds.min.x ? (bounds.min + bounds.max) * 0.5f : m_work->document.worldPlace(node).translation;
        // Large things, such as the ground, only when their middle is in it; what is in another one goes with it
        if (m_work->view.entityOf(node).isNull() || m_work->document.find(node)->locked || !view.project(middle, at) || !box.contains(at)) continue;
        bool withParent = false;
        for (const NodeId chosen : inside) withParent = withParent || (chosen != node && m_work->document.isBelow(node, chosen));
        if (!withParent) inside.push(node);
    }
    m_work->select(inside);
}

void Editor::moveSelection(Vec2 mouse) {
    GizmoSnap snap = m_tools.snap;
    if (m_engine->hasUi() && (m_engine->ui().modifiers() & platform::kModifierControl)) snap.on = !snap.on;
    const GizmoChange change = m_gizmo.drag(mouse, snap);
    for (const Workspace::Moved& moved : m_start) m_work->setWorldPlace(moved.node, change.apply(moved.start));
    m_work->document.commit(m_tools.mode == GizmoMode::Move ? "Move" : m_tools.mode == GizmoMode::Rotate ? "Rotate" : "Scale", 0x47697A6D00000000ull + m_dragNumber);
}

void Editor::endHold() {
    if (m_hold == Hold::Gizmo) {
        m_gizmo.end();
        m_work->document.seal();
        ++m_dragNumber;
    }
    m_hold = Hold::Nothing;
    for (bool& key : m_keys) key = false;
}

Vec3 Editor::dropPlace(const Viewport& view, Vec2 mouse, NodeId* on) {
    const Ray ray = view.ray(mouse);
    Hit hit;
    Vec3 place;
    if (m_work->view.pick(ray, hit)) {
        place = hit.position;
        if (on) *on = hit.node;
    } else {
        // On the ground, or some way ahead
        const f32 t = abs(ray.direction.y) > 1e-3f ? -ray.origin.y / ray.direction.y : -1.0f;
        place = t > 0.0f && t < 2.0f * view.distance + 1.5e4f && (view.kind != ViewKind::Perspective || t < 500.0f) ? ray.at(t) : view.focus;
    }
    place = {floor(place.x * 1000.0f + 0.5f) / 1000.0f + 0.0f, floor(place.y * 1000.0f + 0.5f) / 1000.0f + 0.0f, floor(place.z * 1000.0f + 0.5f) / 1000.0f + 0.0f};
    if (m_tools.snap.on) {
        const auto snapped = [&](f32 v) { return floor(v / m_tools.snap.move + 0.5f) * m_tools.snap.move; };
        place = {snapped(place.x), place.y, snapped(place.z)};
    }
    return place;
}

Vec3 Editor::placeAhead() { return dropPlace(m_views[m_active], m_views[m_active].rect.center()); }

void Editor::sceneEvent(const Event& event) {
    const bool control = m_engine->hasUi() && (m_engine->ui().modifiers() & platform::kModifierControl), alt = m_engine->hasUi() && (m_engine->ui().modifiers() & platform::kModifierAlt);
    const bool shift = m_engine->hasUi() && (m_engine->ui().modifiers() & platform::kModifierShift);
    switch (event.type) {
    case EventType::MouseButtonDown: {
        const Vec2 mouse{static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)};
        m_mouse = mouse;
        Viewport* view = viewAt(mouse);
        if (!view || m_hold != Hold::Nothing) return;
        AssetEditor* const asset = shownAsset();
        if (!asset) m_active = static_cast<u32>(view - m_views);
        m_pressed = mouse;
        m_moved = false;
        m_holdButton = event.mouseButton.button;
        if (m_holdButton == MouseButton::Right) {
            m_hold = alt ? Hold::Zoom : Hold::Look;
        } else if (m_holdButton == MouseButton::Middle) {
            m_hold = Hold::Pan;
        } else if (m_holdButton == MouseButton::Left) {
            if (alt) {
                m_hold = Hold::Orbit;
            } else if (asset) {
                if (asset->press(mouse, event.mouseButton.modifiers)) m_hold = Hold::Asset;
            } else if (!m_work->selection().empty() && m_gizmo.begin(*view, mouse, m_tools.mode, gizmoPivot())) {
                m_hold = Hold::Gizmo;
                m_start.clear();
                m_work->movedBySelection(m_start);
            } else {
                m_hold = Hold::Box;
            }
        }
        return;
    }
    case EventType::MouseMove: {
        const Vec2 mouse{static_cast<f32>(event.mouseMove.x), static_cast<f32>(event.mouseMove.y)}, moved = mouse - m_mouse;
        m_mouse = mouse;
        Viewport& view = activeView();
        if (AssetEditor* asset = shownAsset()) {
            asset->hover(mouse);
            if (m_hold == Hold::Asset) return asset->drag(mouse, m_engine->hasUi() ? m_engine->ui().modifiers() : u8{0});
        }
        if (!m_moved && length(mouse - m_pressed) < 4.0f * view.scale) return;
        if (m_hold == Hold::Nothing) return;
        const Vec2 step = m_moved ? moved : mouse - m_pressed; // with the first pixels, which could have been a click
        m_moved = true;
        switch (m_hold) {
        case Hold::Nothing:
        case Hold::Asset:
        case Hold::Box: break;
        case Hold::Look: view.look(step); break;
        case Hold::Orbit: view.orbit(step); break;
        case Hold::Pan: view.pan(step); break;
        case Hold::Zoom: view.zoom((step.x - step.y) * 0.03f / view.scale); break;
        case Hold::Gizmo: moveSelection(mouse); break;
        }
        return;
    }
    case EventType::MouseButtonUp: {
        if (event.mouseButton.button != m_holdButton || m_hold == Hold::Nothing) return;
        const Hold was = m_hold;
        endHold();
        if (AssetEditor* asset = shownAsset()) {
            if (was == Hold::Asset) asset->release({static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)}, event.mouseButton.modifiers);
            return;
        }
        if (was == Hold::Box) {
            if (m_moved) selectBox(m_pressed, m_mouse, control || shift);
            else click(m_mouse, control || shift);
        } else if (was == Hold::Look && !m_moved) {
            // A right click: what can be done with what is there
            const Viewport* view = viewAt(m_mouse);
            Hit hit;
            NodeId node = view ? iconAt(*view, m_mouse) : kNoNode;
            if (view && node == kNoNode && m_work->view.pick(view->ray(m_mouse), hit)) node = hit.node;
            if (node == kNoNode || !m_work->selected(node)) m_work->select(node);
            m_openContext = true;
        }
        return;
    }
    case EventType::MouseWheel: {
        Viewport* view = m_hold == Hold::Look ? &activeView() : viewAt(m_mouse);
        if (!view) return;
        if (m_hold == Hold::Look && view->kind == ViewKind::Perspective) {
            view->speed = clamp(view->speed * pow(1.2f, event.mouseWheel.delta), 0.1f, 1000.0f);
            m_work->say(String::format("Flying at %.1f m/s", static_cast<f64>(view->speed)));
        } else {
            view->zoom(event.mouseWheel.delta);
        }
        return;
    }
    default: return;
    }
}

void Editor::onEvent(runtime::Engine&, const Event& event) {
    if (event.window) m_window = event.window;
    if (event.type == EventType::FocusLost) {
        if (AssetEditor* asset = shownAsset(); asset && m_hold == Hold::Asset) asset->cancel();
        endHold();
    }
    if (event.type == EventType::KeyDown || event.type == EventType::KeyUp) m_shift = (event.key.modifiers & platform::kModifierShift) != 0;
    if (event.type == EventType::FilesDropped) {
        // Into the project, in the folder that the browser shows
        u32 copied = 0;
        for (u32 i = 0; i < event.drop.count; ++i) {
            const String name = platform::pathJoin(m_assets.folder(), platform::pathFileName(event.drop.files[i]));
            if (m_work->files.has(name)) NT_LOG_WARNING(kLog, "%s is there already", name.cStr());
            else if (platform::copyFile(event.drop.files[i].cStr(), platform::pathJoin(m_desc.folder, name).cStr(), false) == platform::FileError::None) ++copied;
            else NT_LOG_WARNING(kLog, "%s cannot be copied", event.drop.files[i].cStr());
        }
        m_work->files.read(m_desc.folder);
        return m_work->say(String::format("%u of %u files are in the project now", copied, event.drop.count));
    }
    if (m_play.running()) {
        if (event.type == EventType::KeyDown && !event.key.repeat && event.key.key >= Key::F5 && event.key.key <= Key::F7) {
            shortcut(event.key.key, event.key.modifiers);
            return;
        }
        if (event.type == EventType::MouseButtonDown) m_playFocus = m_area.contains({static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)});
        if (m_playFocus || event.type == EventType::KeyUp || event.type == EventType::MouseButtonUp || event.type == EventType::FocusLost) return m_play.handleEvent(event, m_area);
        if (event.type == EventType::MouseMove) return m_play.handleEvent(event, m_area);
        if (event.type != EventType::KeyDown) return;
    }
    if (event.type == EventType::KeyDown || event.type == EventType::KeyUp) {
        const bool down = event.type == EventType::KeyDown;
        const Key flying[] = {Key::W, Key::A, Key::S, Key::D, Key::E, Key::Q};
        for (u32 i = 0; i < 6; ++i) {
            if (event.key.key != flying[i] || (down && m_hold != Hold::Look)) continue;
            m_keys[i] = down;
            if (down) return;
        }
        if (down) shortcut(event.key.key, event.key.modifiers);
        return;
    }
    sceneEvent(event);
}

void Editor::copySelection() {
    String text;
    m_work->copy(text);
    if (!text.empty()) platform::setClipboardText(text.cStr());
}

bool Editor::shortcut(Key key, u8 modifiers) {
    Workspace& work = *m_work;
    const bool control = modifiers & platform::kModifierControl, shift = modifiers & platform::kModifierShift;
    AssetEditor* const asset = shownAsset();
    if (asset && key == Key::Escape && m_hold == Hold::Asset) {
        asset->cancel();
        endHold();
        return true;
    }
    if (control) {
        switch (key) {
        case Key::Z: shift ? redo() : undo(); return true;
        case Key::Y: redo(); return true;
        case Key::S: save(shift); return true;
        case Key::N: ask(Next::New); return true;
        case Key::O: m_askOpen = true; return true;
        case Key::W:
            if (asset) ask(Next::CloseAsset, asset->path());
            return true;
        default: break;
        }
    }
    if (asset && m_hold != Hold::Look && asset->key(key, modifiers)) return true;
    if (asset && (control || key == Key::H || key == Key::Delete || key == Key::F2 || key == Key::Escape)) return false; // for the scene
    if (control) {
        switch (key) {
        case Key::D: work.duplicate(); return true;
        case Key::G: work.group(); return true;
        case Key::A: work.selectAll(); return true;
        case Key::C: copySelection(); return true;
        case Key::X:
            copySelection();
            work.removeSelection();
            return true;
        case Key::V: {
            String text;
            if (platform::clipboardText(text) && !work.paste(text)) work.say("There is nothing in the clipboard that belongs in a scene");
            return true;
        }
        default: return false;
        }
    }
    switch (key) {
    case Key::Q: m_tools.mode = GizmoMode::Select; return true;
    case Key::W: m_tools.mode = GizmoMode::Move; return true;
    case Key::E: m_tools.mode = GizmoMode::Rotate; return true;
    case Key::R: m_tools.mode = GizmoMode::Scale; return true;
    case Key::X: m_tools.local = !m_tools.local; return true;
    case Key::F: focusSelection(); return true;
    case Key::G: m_tools.grid = !m_tools.grid; return true;
    case Key::H:
        for (const NodeId node : work.selection()) work.document.edit(node).hidden = !work.document.find(node)->hidden;
        work.document.commit("Hide or show");
        return true;
    case Key::Delete: work.removeSelection(); return true;
    case Key::F2: m_objects.startRenaming(work.primary()); return true;
    case Key::F5: m_play.running() ? stopPlaying() : startPlaying(); return true;
    case Key::F6:
        if (m_play.running()) m_play.setPaused(!m_play.paused());
        return true;
    case Key::F7:
        if (m_play.running()) m_play.setPaused(true), m_play.step();
        return true;
    case Key::Numpad1: activeView().kind = ViewKind::Front; return true;
    case Key::Numpad3: activeView().kind = ViewKind::Right; return true;
    case Key::Numpad7: activeView().kind = ViewKind::Top; return true;
    case Key::Numpad5: activeView().kind = ViewKind::Perspective; return true;
    case Key::Escape:
        if (m_hold == Hold::Gizmo) {
            const bool changed = m_moved;
            endHold();
            if (changed) work.document.undo();
        } else {
            work.select(kNoNode);
        }
        return true;
    default: return false;
    }
}

// --- Each frame -------------------------------------------------------------------------------------------------------------------

void Editor::onUpdate(runtime::Engine&, f64 deltaSeconds) {
    Array<platform::FileChange> changes;
    m_watcher.poll(changes);
    for (const platform::FileChange& change : changes) {
        if (change.type != platform::FileChangeType::Modified) m_filesChanged = true;
        if (change.path != m_work->path()) m_work->fileChanged(change.path);
        for (u32 i = 0; i < m_assetEditors.size(); ++i) {
            if (m_assetEditors[i]->path() != change.path) continue;
            // On the stage only the one that is shown
            if (i == m_shown) m_assetEditors[i]->readAgain();
            else m_assetEditors[i]->readHidden();
        }
    }
    if (m_filesChanged) m_work->files.read(m_desc.folder);
    m_filesChanged = false;
    updateViews(deltaSeconds);
    m_work->update();
    if (m_work->selectionVersion() != m_seenSelection) showScene(); // something in the list of objects was chosen
    m_seenSelection = m_work->selectionVersion();
    drawHelpers();
    if (AssetEditor* asset = shownAsset()) {
        m_stage.look(asset->eye());
        asset->update(deltaSeconds);
        m_stage.update(deltaSeconds);
    }
    const bool ran = m_play.running();
    m_play.update(deltaSeconds, m_engine->hasUi() ? m_engine->ui().scale() / max(uiScale, 0.1f) : 1.0f);
    if (ran && !m_play.running()) stopPlaying();
    m_cook.update(*m_work);
    m_sinceSettings += deltaSeconds;
    if (m_sinceSettings > 30.0) {
        m_sinceSettings = 0.0;
        saveSettings();
    }
}

void Editor::onPrepare(runtime::Engine&, rhi::CommandList* commands) {
    m_play.render(commands);
    if (shownAsset()) m_stage.render(commands);
}

void Editor::onUi(runtime::Engine& engine, ui::Context& ui) {
    Workspace& work = *m_work;
    const Vec2 screen = [&] {
        const platform::Extent2D extent = engine.headless() ? platform::Extent2D{1280, 720} : rhi::swapchainExtent(engine.device());
        return Vec2{static_cast<f32>(extent.width), static_cast<f32>(extent.height)};
    }();
    const f32 scale = ui.scale();
    // The bar at the top
    const f32 height = kTopHeight + (m_assetEditors.empty() ? 0.0f : kTabHeight);
    if (ui.beginWindow("##top", {.position = {0, 0}, .size = {screen.x / scale, height}, .anchored = true, .titleBar = false, .movable = false, .resizable = false, .dockable = false})) {
        menuBar(ui);
        toolBar(ui);
        if (!m_assetEditors.empty()) tabBar(ui);
    }
    ui.endWindow();
    const f32 top = floor(height * scale);
    const f32 bottom = screen.y - floor(kStatusHeight * scale);
    layOutViews(ui.dockSpace("main", {{0, top}, {screen.x, bottom}}));

    ui::DrawList& back = ui.background();
    if (m_play.running()) {
        const Vec2 size = m_area.size();
        if (size.x >= 16.0f && size.y >= 16.0f) {
            m_play.setSize({static_cast<u32>(size.x), static_cast<u32>(size.y)});
            if (m_playImage == 0 && !m_play.picture.empty()) m_playImage = engine.uiRenderer().addImage(m_play.picture.view());
            if (m_playImage != 0) back.image(m_playImage, m_area);
        }
        if (const runtime::Levels& levels = m_play.engine().levels(); levels.changing() && levels.cover() >= 1.0f) {
            const String text = String::format("Loading: %.0f %%", static_cast<f64>(levels.progress()) * 100.0);
            const ui::TextStyle style{ui.fontFamily(), 16.0f * scale};
            back.text(m_area.center() - ui::measureText(style, text) * 0.5f, style, text, ui.style().textDim);
        }
        back.frame(m_area, m_play.paused() ? ui.style().warning : m_playFocus ? ui.style().accent : ui.style().border, 2.0f * scale);
    } else if (AssetEditor* asset = shownAsset()) {
        const ui::Rect picture = asset->pictureIn(m_area);
        const Vec2 size = picture.size();
        if (size.x >= 16.0f && size.y >= 16.0f) {
            m_stage.setSize({static_cast<u32>(size.x), static_cast<u32>(size.y)});
            if (m_stageImage == 0 && !m_stage.picture.empty()) m_stageImage = engine.uiRenderer().addImage(m_stage.picture.view());
            if (m_stageImage != 0) back.image(m_stageImage, picture);
        }
        if (m_tools.grid && (asset->view.kind == ViewKind::Front || asset->view.kind == ViewKind::Right)) drawFlatGrid(back, asset->view);
        back.pushClip(m_area);
        asset->overlay(ui, back);
        const ui::TextStyle style{ui.fontFamily(), 13.0f * scale};
        back.text(m_area.min + Vec2{8.0f, 6.0f} * scale, style, kViewNames[static_cast<u32>(asset->view.kind)], ui.style().text);
        back.popClip();
    } else {
        for (u32 i = 0; i < m_viewCount; ++i) {
            const Viewport& view = m_views[i];
            if (m_tools.grid && (view.kind == ViewKind::Front || view.kind == ViewKind::Right)) drawFlatGrid(back, view);
            drawIcons(back, view);
            if (!work.selection().empty()) m_gizmo.draw(back, view, m_mouse, m_tools.mode, gizmoPivot());
            if (m_viewCount > 1) back.frame(view.rect, i == m_active ? ui.style().accent.faded(0.7f) : ui.style().border, scale);
            const ui::TextStyle style{ui.fontFamily(), 13.0f * scale};
            const Vec2 at = view.rect.min + Vec2{8.0f, 6.0f} * scale;
            const char* const name = kViewNames[static_cast<u32>(view.kind)];
            back.text(at + Vec2{scale}, style, name, Color::hex(0x000000, 160));
            back.text(at, style, name, ui.style().text);
        }
        if (m_hold == Hold::Box && m_moved) {
            const Rect box{{min(m_pressed.x, m_mouse.x), min(m_pressed.y, m_mouse.y)}, {max(m_pressed.x, m_mouse.x), max(m_pressed.y, m_mouse.y)}};
            back.box(box, {.fill = ui.style().accent.faded(0.15f), .border = ui.style().accent, .borderWidth = scale});
        }
    }

    m_objects.draw(ui, work);
    if (AssetEditor* asset = shownAsset()) {
        if (ui.beginWindow("Inspector", {.size = {320, 600}})) {
            ui.heading(platform::pathFileName(asset->path()));
            asset->panel(ui);
        }
        ui.endWindow();
        asset->windows(ui);
    } else {
        m_inspector.draw(ui, work);
    }
    m_assets.draw(ui, work);
    m_console.draw(ui);
    m_profiler.draw(ui);
    if (m_showProject) projectPanel(ui);
    if (m_showHistory) historyPanel(ui);
    statusBar(ui, bottom);

    // Something from the asset browser, let go in the scene
    String file;
    if (!m_play.running() && !shownAsset() && ui.dropTarget(kDragFile, m_area, file)) {
        if (const Viewport* view = viewAt(ui.mouse())) {
            NodeId on = kNoNode;
            const Vec3 place = dropPlace(*view, ui.mouse(), &on);
            const bool forObjects = file.view().endsWith(".material") || file.view().endsWith(".script") || file.view().endsWith(".collider");
            if (!(forObjects && on != kNoNode && work.attach(file, on)) && work.place(file, Transform::fromTranslation(place)) == kNoNode) work.say("This kind of file is nothing that can be placed");
        }
    }
    if (m_openContext) ui.openPopup("scene menu");
    m_openContext = false;
    if (ui.beginPopup("scene menu")) {
        if (ui.beginMenu("Create")) {
            createMenu(ui);
            ui.endMenu();
        }
        ui.separator();
        m_objects.menu(ui, work);
        ui.endPopup();
    }
    dialogs(ui);
    if (!ui.busy() && m_hold != Hold::Gizmo) work.document.seal();
    if (AssetEditor* asset = shownAsset(); asset && !ui.busy() && m_hold != Hold::Asset) asset->seal();
    if (m_hold == Hold::Look || m_hold == Hold::Orbit) ui.setCursor(platform::CursorShape::Move);
    work.view.outline(m_play.running() ? Span<const NodeId>() : work.selection().span());
}

// --- Menus and bars -----------------------------------------------------------------------------------------------------------------

void Editor::createMenu(ui::Context& ui) {
    struct Thing {
        const char *name, *label, *components;
        f32 above; // the ground
    };
    static constexpr Thing things[] = {
        {"Object", "Empty object", "{}", 0.0f},
        {"Box", "Box", R"({"Primitive": {}})", 0.5f},
        {"Sphere", "Sphere", R"({"Primitive": {"shape": "Sphere"}})", 0.5f},
        {"Cylinder", "Cylinder", R"({"Primitive": {"shape": "Cylinder"}})", 0.5f},
        {"Cone", "Cone", R"({"Primitive": {"shape": "Cone"}})", 0.5f},
        {"Capsule", "Capsule", R"({"Primitive": {"shape": "Capsule", "size": [1, 2, 1]}})", 1.0f},
        {"Torus", "Torus", R"({"Primitive": {"shape": "Torus", "size": [1, 0.3, 1]}})", 0.15f},
        {"Plane", "Plane", R"({"Primitive": {"shape": "Plane", "size": [10, 1, 10]}})", 0.0f},
        {"Lamp", "Lamp", R"({"Light": {"intensity": 800, "range": 12}})", 3.0f},
        {"Spot", "Spot light", R"({"Light": {"type": "Spot", "intensity": 1500, "range": 15}})", 3.0f},
        {"Sun", "Sun", R"({"Sun": {}})", 5.0f},
        {"Camera", "Camera", R"({"Camera": {}})", 1.7f},
        {"Particles", "Particles", R"({"Particles": {}})", 0.5f},
        {"Trigger", "Trigger", R"({"Collider": {"shape": "Box", "halfExtents": [1, 1, 1], "trigger": true}})", 1.0f},
    };
    for (const Thing& thing : things) {
        if (!ui.menuItem(thing.label)) continue;
        Transform place = Transform::fromTranslation(placeAhead() + Vec3{0, thing.above, 0});
        const StringView name = thing.name;
        if (name == "Spot") place.rotation = Quat::fromAxisAngle({1, 0, 0}, -kHalfPi);
        if (name == "Sun") place.rotation = Angles::toQuat({-50, 35, 0});
        m_work->create(name, thing.components, place);
    }
}

void Editor::menuBar(ui::Context& ui) {
    Workspace& work = *m_work;
    ui.beginMenuBar();
    if (ui.beginMenu("File")) {
        if (ui.menuItem("New scene", "Ctrl+N")) ask(Next::New);
        if (ui.menuItem("Open...", "Ctrl+O")) m_askOpen = true;
        if (ui.menuItem("Save", "Ctrl+S")) save();
        if (ui.menuItem("Save as...", "Ctrl+Shift+S")) save(true);
        ui.separator();
        for (const NewFile& kind : newFiles()) {
            if (!ui.menuItem(kind.label)) continue;
            m_newFile = &kind;
            m_newName = kind.name;
            m_askNew = true;
        }
        ui.separator();
        if (ui.menuItem("Project settings", {}, m_showProject)) m_showProject = !m_showProject;
        ui.beginDisabled(m_cook.running());
        if (ui.menuItem("Cook and launch")) startCooking();
        ui.endDisabled();
        ui.separator();
        if (ui.menuItem("Quit")) ask(Next::Quit);
        ui.endMenu();
    }
    if (ui.beginMenu("Edit")) {
        const AssetEditor* const asset = shownAsset();
        const StringView undone = asset ? asset->undoLabel() : work.document.undoLabel(), redone = asset ? asset->redoLabel() : work.document.redoLabel();
        ui.beginDisabled(asset ? undone.empty() : !work.document.canUndo());
        if (ui.menuItem(String::format("Undo %s##undo", String(undone).cStr()), "Ctrl+Z")) undo();
        ui.endDisabled();
        ui.beginDisabled(asset ? redone.empty() : !work.document.canRedo());
        if (ui.menuItem(String::format("Redo %s##redo", String(redone).cStr()), "Ctrl+Y")) redo();
        ui.endDisabled();
        ui.separator();
        if (ui.menuItem("Cut", "Ctrl+X")) shortcut(Key::X, platform::kModifierControl);
        if (ui.menuItem("Copy", "Ctrl+C")) copySelection();
        if (ui.menuItem("Paste", "Ctrl+V")) shortcut(Key::V, platform::kModifierControl);
        if (ui.menuItem("Select all", "Ctrl+A")) work.selectAll();
        ui.separator();
        m_objects.menu(ui, work);
        ui.endMenu();
    }
    if (ui.beginMenu("Create")) {
        createMenu(ui);
        ui.endMenu();
    }
    if (ui.beginMenu("View")) {
        if (ui.menuItem("One view", {}, m_viewCount == 1)) setViewCount(1);
        if (ui.menuItem("Two views", {}, m_viewCount == 2)) setViewCount(2);
        if (ui.menuItem("Four views", {}, m_viewCount == 4)) setViewCount(4);
        ui.separator();
        static constexpr const char* keys[] = {"Num 5", "Num 7", "Num 1", "Num 3"};
        for (u32 i = 0; i < 4; ++i) {
            if (ui.menuItem(kViewNames[i], keys[i], activeView().kind == static_cast<ViewKind>(i))) activeView().kind = static_cast<ViewKind>(i);
        }
        ui.separator();
        if (ui.menuItem("Show the selection", "F")) focusSelection();
        if (ui.menuItem("Grid", "G", m_tools.grid)) m_tools.grid = !m_tools.grid;
        if (ui.menuItem("Icons", {}, m_icons)) m_icons = !m_icons;
        if (ui.menuItem("Physics", {}, m_engine->drawPhysics)) m_engine->drawPhysics = !m_engine->drawPhysics;
        if (ui.menuItem("Navigation", {}, m_engine->drawNavigation)) m_engine->drawNavigation = !m_engine->drawNavigation;
        ui.endMenu();
    }
    if (ui.beginMenu("Windows")) {
        if (ui.menuItem("Console", {}, m_console.open())) m_console.toggle();
        if (ui.menuItem("Profiler", {}, m_profiler.open)) {
            m_profiler.open = !m_profiler.open;
            if (m_profiler.open) m_profiler.start();
        }
        if (ui.menuItem("History", {}, m_showHistory)) m_showHistory = !m_showHistory;
        if (ui.menuItem("Project settings", {}, m_showProject)) m_showProject = !m_showProject;
        ui.separator();
        if (ui.menuItem("Everything in its place")) {
            const StringView names[] = {"Objects", "Inspector", "Assets", "Console", "Profiler", "History", "Project settings"};
            for (const StringView name : names) ui.undock(name);
            newWindowPlaces(ui);
        }
        ui.endMenu();
    }
    ui.endMenuBar();
}

void Editor::toolBar(ui::Context& ui) {
    const auto tool = [&](StringView label, bool active, StringView tip) {
        const bool pressed = active ? ui.primaryButton(label) : ui.button(label);
        ui.tooltip(tip);
        ui.sameLine();
        return pressed;
    };
    const f32 widths[] = {66, 62, 66, 62, 12, 66, 58, 90, 12, 70, 66, 58, 12, 80};
    ui.row(widths);
    if (tool("Select", m_tools.mode == GizmoMode::Select, "Q")) m_tools.mode = GizmoMode::Select;
    if (tool("Move", m_tools.mode == GizmoMode::Move, "W")) m_tools.mode = GizmoMode::Move;
    if (tool("Rotate", m_tools.mode == GizmoMode::Rotate, "E")) m_tools.mode = GizmoMode::Rotate;
    if (tool("Scale", m_tools.mode == GizmoMode::Scale, "R")) m_tools.mode = GizmoMode::Scale;
    ui.label("");
    if (tool(m_tools.local ? "Local##axes" : "World##axes", false, "X: along the axes of the object, or of the world")) m_tools.local = !m_tools.local;
    if (tool("Snap", m_tools.snap.on, "In steps. Ctrl while dragging: the other way around")) m_tools.snap.on = !m_tools.snap.on;
    if (m_tools.mode == GizmoMode::Rotate) ui.drag("##step", m_tools.snap.rotate, 0.5f, 0.1f, 180.0f, "%.4g deg");
    else if (m_tools.mode == GizmoMode::Scale) ui.drag("##step", m_tools.snap.scale, 0.01f, 0.001f, 10.0f, "%.4g");
    else ui.drag("##step", m_tools.snap.move, 0.01f, 0.001f, 1000.0f, "%.4g m");
    ui.label("");
    const bool running = m_play.running();
    if (tool(running ? "Stop##play" : "Play##play", running, "F5")) running ? stopPlaying() : startPlaying();
    ui.beginDisabled(!m_play.running());
    if (tool("Pause", m_play.running() && m_play.paused(), "F6")) shortcut(Key::F6, 0);
    if (tool("Step", false, "F7: one frame")) shortcut(Key::F7, 0);
    ui.endDisabled();
    ui.label("");
    if (tool(m_viewCount == 1 ? "1 view##views" : m_viewCount == 2 ? "2 views##views" : "4 views##views", false, "How many views")) setViewCount(m_viewCount == 1 ? 2 : m_viewCount == 2 ? 4 : 1);
}

void Editor::tabBar(ui::Context& ui) {
    // The scene, then the others, each with a button to close it. As many as fit.
    static constexpr u32 kMost = 6;
    const u32 first = m_assetEditors.size() > kMost ? min(m_assetEditors.size() - kMost, m_shown == kScene ? 0u : m_shown) : 0, count = min(m_assetEditors.size() - first, kMost);
    Array<f32> widths;
    widths.push(170.0f);
    for (u32 i = 0; i < count; ++i) widths.push(170.0f), widths.push(26.0f);
    ui.row(widths);
    const String scene = String::format("%s%s##scene", m_work->path().empty() ? "New scene" : String(platform::pathFileName(m_work->path())).cStr(), m_work->document.modified() ? " *" : "");
    if (m_shown == kScene ? ui.primaryButton(scene) : ui.button(scene)) showScene();
    u32 wanted = m_shown;
    String closing;
    for (u32 i = first; i < first + count; ++i) {
        const AssetEditor& asset = *m_assetEditors[i];
        ui.pushId(asset.path());
        const String label = String::format("%s%s##tab", String(platform::pathFileName(asset.path())).cStr(), asset.modified() ? " *" : "");
        if (i == m_shown ? ui.primaryButton(label) : ui.button(label)) wanted = i;
        ui.tooltip(asset.path());
        if (ui.button("x")) closing = asset.path();
        ui.popId();
    }
    if (!closing.empty()) ask(Next::CloseAsset, closing);
    else if (wanted != m_shown) showAsset(wanted);
}

void Editor::statusBar(ui::Context& ui, f32 top) {
    Workspace& work = *m_work;
    const f32 scale = ui.scale();
    const Vec2 screen{m_engine->headless() ? 1280.0f : static_cast<f32>(rhi::swapchainExtent(m_engine->device()).width), top + floor(kStatusHeight * scale)};
    ui::DrawList& list = ui.background();
    list.fill({{0, top}, screen}, ui.style().title);
    const ui::TextStyle style{ui.fontFamily(), 13.0f * scale};
    String left = work.path().empty() ? String("New scene") : work.path();
    if (work.document.modified()) left += " *";
    left.appendFormat("   %u objects", work.document.count());
    if (!work.selection().empty()) left.appendFormat(", %u selected", work.selection().size());
    if (const AssetEditor* asset = shownAsset()) left = String::format("%s%s", asset->path().cStr(), asset->modified() ? " *" : "");
    const Vec2 at{10.0f * scale, top + 5.0f * scale};
    list.text(at, style, left, ui.style().text);
    list.text({screen.x * 0.35f, at.y}, style, work.message, ui.style().textDim);
}

void Editor::historyPanel(ui::Context& ui) {
    Document& document = m_work->document;
    if (ui.beginWindow("History", {.size = {240, 300}, .open = &m_showHistory})) {
        if (ui.selectable("As it was opened", document.stepsDone() == 0)) {
            while (document.canUndo()) document.undo();
        }
        const ui::RowRange rows = ui.beginRows(document.stepCount());
        for (u32 i = rows.begin; i < rows.end; ++i) {
            ui.pushId(static_cast<u64>(i));
            if (ui.selectable(document.stepLabel(i), i + 1 == document.stepsDone())) {
                while (document.stepsDone() > i + 1) document.undo();
                while (document.stepsDone() < i + 1) document.redo();
            }
            ui.popId();
        }
        ui.endRows();
    }
    ui.endWindow();
}

void Editor::projectPanel(ui::Context& ui) {
    if (ui.beginWindow("Project settings", {.size = {420, 360}, .open = &m_showProject})) {
        ui.textField("Title", m_project.title, "The game's name");
        if (ui.beginCombo("First scene", m_project.firstScene.empty() ? StringView("None") : m_project.firstScene.view())) {
            Array<StringView> scenes;
            m_work->files.find(".scene", {}, scenes);
            for (const StringView scene : scenes) {
                if (ui.selectable(scene, scene == m_project.firstScene.view())) m_project.firstScene = scene;
            }
            ui.endCombo();
        }
        i32 width = static_cast<i32>(m_project.width), height = static_cast<i32>(m_project.height);
        if (ui.drag("Window width", width, 1.0f, 320, 16384)) m_project.width = static_cast<u32>(width);
        if (ui.drag("Window height", height, 1.0f, 200, 16384)) m_project.height = static_cast<u32>(height);
        ui.checkbox("Wait for the display (vsync)", m_project.vsync);
        ui.checkbox("HDR, where the display has it", m_project.hdr);
        ui.drag("Steps per second", m_project.stepsPerSecond, 0.5f, 10.0f, 1000.0f, "%.4g");
        ui.tooltip("Of physics and scripts");
        ui.drag("Gravity", m_project.gravity, 0.05f);
        ui.drag("Gravity in 2D", m_project.gravity2D, 0.05f);
        ui.drag("Origin follows after", m_project.maxOriginDistance, 10.0f, 0.0f, 100000.0f, "%.4g m");
        ui.tooltip("For large worlds: how far the camera may be from the origin before the world shifts. 0: never");
        if (!ui.busy()) {
            const String now = runtime::writeProject(m_project);
            if (now != m_savedProject) {
                m_savedProject = now;
                const bool good = platform::writeFileAtomic(platform::pathJoin(m_desc.folder, runtime::kProjectFile).cStr(), now.cStr(), now.size()) == platform::FileError::None;
                m_work->say(good ? "The project settings are saved" : "The project settings cannot be written");
            }
        }
    }
    ui.endWindow();
}

void Editor::dialogs(ui::Context& ui) {
    if (m_askChanges) ui.openPopup("Changes that are not saved");
    if (m_askSave) ui.openPopup("Save the scene as");
    if (m_askOpen) m_openFilter.clear(), ui.openPopup("Open a scene");
    if (m_askNew) m_dialogError.clear(), ui.openPopup("New file");
    const bool focusSave = m_askSave, focusOpen = m_askOpen, focusNew = m_askNew;
    m_askChanges = m_askSave = m_askOpen = m_askNew = false;

    if (ui.beginModal("Changes that are not saved")) {
        if (m_next != Next::CloseAsset && m_work->document.modified()) ui.label(m_work->path().empty() ? StringView("New scene") : m_work->path().view());
        for (const AssetEditor* asset : m_assetEditors) {
            if (asset->modified() && (m_next == Next::Quit || (m_next == Next::CloseAsset && asset->path() == m_nextPath))) ui.label(asset->path());
        }
        ui.row(3);
        if (ui.primaryButton("Save")) {
            ui.closePopup();
            for (AssetEditor* asset : m_assetEditors) {
                if (asset->modified() && (m_next == Next::Quit || (m_next == Next::CloseAsset && asset->path() == m_nextPath))) saveAsset(*asset);
            }
            if (m_next != Next::CloseAsset && m_work->document.modified()) save();
            else if (!modified(m_next, m_nextPath)) go(m_next, m_nextPath);
            else m_next = Next::Nothing;
        }
        if (ui.button("Do not save")) {
            ui.closePopup();
            go(m_next, m_nextPath);
        }
        if (ui.button("Cancel")) {
            ui.closePopup();
            m_next = Next::Nothing;
        }
        ui.endPopup();
    }
    if (ui.beginModal("Save the scene as", 460.0f)) {
        if (focusSave) ui.focusNext();
        ui.textField("File", m_saveAs, "Levels/New.scene");
        const bool enter = ui.submitted();
        if (!m_dialogError.empty()) ui.label(m_dialogError, ui.style().error);
        const bool there = m_work->files.has(m_saveAs) && m_saveAs != m_work->path();
        if (there) ui.label("There is a file with this name: it will be replaced", ui.style().warning);
        ui.row(2);
        if (ui.primaryButton("Save") || enter) {
            if (!m_saveAs.view().endsWith(".scene") && !m_saveAs.view().endsWith(".prefab")) m_saveAs += ".scene";
            if (asset::assetPath(m_saveAs).empty()) m_dialogError = "It has to be in the asset folder";
            else if (m_work->save(asset::assetPath(m_saveAs), &m_dialogError)) {
                m_work->say(String::format("Saved %s", m_work->path().cStr()));
                ui.closePopup();
                if (m_next != Next::Nothing) go(m_next, m_nextPath);
            }
        }
        if (ui.button("Cancel")) {
            ui.closePopup();
            m_next = Next::Nothing;
        }
        ui.endPopup();
    }
    if (ui.beginModal("New file", 460.0f) && m_newFile) {
        if (focusNew) ui.focusNext();
        ui.textField("File", m_newName, m_newFile->name);
        const bool enter = ui.submitted();
        if (!m_dialogError.empty()) ui.label(m_dialogError, ui.style().error);
        ui.row(2);
        if (ui.primaryButton("Create") || enter) {
            const StringView ending = platform::pathExtension(m_newFile->name);
            if (!m_newName.view().endsWith(ending)) m_newName += ending;
            const String path = asset::assetPath(m_newName), full = platform::pathJoin(m_desc.folder, path);
            if (path.empty()) {
                m_dialogError = "It has to be in the asset folder";
            } else if (m_work->files.has(path)) {
                m_dialogError = "There is a file with this name";
            } else {
                const String content = m_newFile->content();
                platform::createDirectory(String(platform::pathParent(full)).cStr());
                if (platform::writeFileAtomic(full.cStr(), content.cStr(), content.size()) != platform::FileError::None) {
                    m_dialogError = "The file cannot be written";
                } else {
                    m_work->files.read(m_desc.folder);
                    ui.closePopup();
                    openAsset(path);
                }
            }
        }
        if (ui.button("Cancel")) ui.closePopup();
        ui.endPopup();
    }
    if (ui.beginModal("Open a scene", 460.0f)) {
        if (focusOpen) ui.focusNext();
        ui.textField("##find", m_openFilter, "Find");
        Array<StringView> scenes;
        m_work->files.find(".scene .prefab", m_openFilter, scenes);
        String chosen;
        if (ui.submitted() && !scenes.empty()) chosen = scenes[0];
        ui.beginScroll("scenes", 280.0f);
        for (const StringView scene : scenes) {
            if (ui.selectable(scene)) chosen = scene;
        }
        ui.endScroll();
        if (ui.button("Cancel")) ui.closePopup();
        if (!chosen.empty()) {
            ui.closePopup();
            ask(Next::Open, chosen);
        }
        ui.endPopup();
    }
}

} // namespace nt::editor
