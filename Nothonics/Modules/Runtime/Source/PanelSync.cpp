#include "PanelSync.h"

#include "Editing.h"
#include "ScreenSync.h"

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

namespace {

constexpr f32 kElsewhere = -30000.0f;

platform::Event mouseMove(Vec2 at) {
    platform::Event event{};
    event.type = platform::EventType::MouseMove;
    event.mouseMove = {static_cast<i32>(floor(at.x)), static_cast<i32>(floor(at.y))};
    return event;
}

} // namespace

PanelSync::PanelSync(ecs::World& world, ui::Context& screen, const physics::World& physics, render::WorldPanels* panels, ui::UiRenderer* renderer, const gameplay::Localization& texts)
    : m_world(world), m_texts(texts), m_screenUi(screen), m_physics(physics), m_panels(panels), m_renderer(renderer) {
    m_all = world.query(ecs::QueryDesc().read<UiPanel>().read<WorldTransform>());
    m_cameras = world.query(ecs::QueryDesc().read<CameraView>().read<WorldTransform>());
}

PanelSync::~PanelSync() {
    for (Record& record : m_records.records()) release(record);
}

void PanelSync::release(Record& record) {
    if (record.open) record.ui->endFrame();
    record.open = false;
    if (m_panels) m_panels->remove(record.panel);
    if (m_over == record.entity) m_over = {};
    if (m_held == record.entity) m_held = {};
    if (m_focus == record.entity) m_focus = {};
}

platform::Extent2D PanelSync::pixelsOf(const UiPanel& panel) {
    const auto pixels = [&](f32 meters) { return static_cast<u32>(clamp(meters * panel.pixelsPerMeter + 0.5f, 1.0f, 4096.0f)); };
    return {pixels(panel.size.x), pixels(panel.size.y)};
}

// --- Frames -------------------------------------------------------------------------------------------------------

void PanelSync::beginFrames(Vec2 screen, f64 dt, bool centerPointer) {
    m_screen = screen;
    endFrames();
    m_all.each<>([&](Entity entity) { m_records.at(entity); });
    m_records.sweep<UiPanel, WorldTransform>(m_world, m_all, [&](Record& record) { release(record); });
    // What is pointed at may have moved, or the camera.
    m_center = centerPointer;
    if (m_center) m_hasPointer = true;
    if (m_hasPointer) point(m_center ? m_screen * 0.5f : m_pixel);
    for (Record& record : m_records.records()) {
        const UiPanel& panel = *m_world.get<UiPanel>(record.entity);
        if (!record.ui) record.ui = makeUnique<ui::Context>(m_screenUi);
        const platform::Extent2D size = pixelsOf(panel);
        if (m_panels && (record.panel == render::kInvalidPanel || size.width != record.size.width || size.height != record.size.height)) {
            m_panels->remove(record.panel);
            record.panel = m_panels->add(size.width, size.height);
            record.drawn = 0;
        }
        record.size = size;
        const Vec2 pixels{static_cast<f32>(size.width), static_cast<f32>(size.height)};
        record.ui->setScale(panel.scale);
        record.ui->beginFrame(pixels, dt);
        if (panel.view) {
            translate(*panel.view, m_texts);
            panel.view->update(pixels, panel.scale, dt);
        }
        record.open = true;
    }
}

void PanelSync::endFrames() {
    for (Record& record : m_records.records()) {
        if (!record.open) continue;
        record.open = false;
        const UiPanel* panel = m_world.get<UiPanel>(record.entity); // it may be gone by now
        if (panel && panel->view) panel->view->draw(record.ui->background());
        record.ui->endFrame();
    }
}

void PanelSync::place() {
    if (!m_panels) return;
    Quat toCamera{};
    i32 order = -0x7FFFFFFF - 1;
    m_cameras.each<const CameraView, const WorldTransform>([&](Entity entity, const CameraView& camera, const WorldTransform& world) {
        if (!draws(m_world, entity) || !camera.active || camera.texture != render::kNoTexture || camera.order <= order) return;
        order = camera.order;
        toCamera = Transform::fromMat4(world.matrix.toMat4()).rotation;
    });
    m_all.each<const UiPanel, const WorldTransform>([&](Entity entity, const UiPanel& panel, const WorldTransform& world) {
        const Record* record = m_records.find(entity);
        if (!record) return;
        const Transform at = Transform::fromMat4(world.matrix.toMat4());
        render::PanelPlace place;
        place.center = at.translation;
        place.rotation = panel.facesCamera ? toCamera : at.rotation;
        place.size = {panel.size.x * at.scale.x, panel.size.y * at.scale.y};
        place.brightness = panel.brightness;
        place.layers = panel.layers;
        place.visible = panel.visible;
        place.twoSided = panel.twoSided;
        place.onTop = panel.onTop;
        m_panels->place(record->panel, place);
    });
}

void PanelSync::draw(rhi::CommandList* commands) {
    if (!m_panels || m_records.records().empty()) return;
    NT_PROFILE_FUNCTION();
    endFrames();
    bool prepared = false;
    for (Record& record : m_records.records()) {
        const UiPanel* panel = m_world.get<UiPanel>(record.entity);
        if (!panel || !panel->visible || record.panel == render::kInvalidPanel) continue;
        // Most panels show the same as in the last frame. (Images may change by themselves.)
        const ui::DrawList& list = record.ui->drawList();
        u64 hash = hash64(list.quads().data(), list.quads().size() * sizeof(ui::DrawList::Quad), 1);
        bool images = false;
        for (const ui::DrawList::Command& c : list.commands()) {
            const f32 clip[4] = {c.clip.min.x, c.clip.min.y, c.clip.max.x, c.clip.max.y};
            hash = hash64(clip, sizeof(clip), hashCombine(hash, static_cast<u64>(c.first) << 32 | c.count));
            images = images || c.image != 0;
        }
        if (hash == record.drawn && !images) continue;
        record.drawn = hash;
        if (!prepared) m_renderer->prepare(commands, m_screenUi.atlas());
        prepared = true;
        m_panels->beginDrawing(commands, record.panel);
        m_renderer->renderToTexture(commands, list, record.size);
        m_panels->endDrawing(commands, record.panel);
    }
}

void PanelSync::updateWindow(platform::Window* window) {
    for (Record& record : m_records.records()) {
        if (record.ui) record.ui->updateWindow(window);
    }
}

ui::Context* PanelSync::contextOf(Entity entity) {
    Record* record = m_records.find(entity);
    return record && record->open ? record->ui.get() : nullptr;
}

// --- The pointer --------------------------------------------------------------------------------------------------

bool PanelSync::ray(Vec2 pixel, Ray& out) const { return cameraRay(m_world, m_cameras, m_screen, pixel, out); }

bool cameraRay(const ecs::World& ecsWorld, ecs::Query& cameras, Vec2 screen, Vec2 pixel, Ray& out) {
    bool found = false;
    i32 order = 0;
    const Vec2 p{pixel.x / max(screen.x, 1.0f), pixel.y / max(screen.y, 1.0f)};
    cameras.each<const CameraView, const WorldTransform>([&](Entity entity, const CameraView& camera, const WorldTransform& world) {
        const Vec4& v = camera.viewport;
        if (!draws(ecsWorld, entity) || !camera.active || camera.texture != render::kNoTexture || (found && camera.order < order)) return;
        if (p.x < v.x || p.y < v.y || p.x >= v.x + v.z || p.y >= v.y + v.w) return;
        found = true;
        order = camera.order;
        const Transform at = Transform::fromMat4(world.matrix.toMat4());
        const f32 aspect = v.z * screen.x / max(v.w * screen.y, 1.0f);
        const Vec2 ndc{(p.x - v.x) / v.z * 2.0f - 1.0f, 1.0f - (p.y - v.y) / v.w * 2.0f};
        if (camera.lens.projection == render::Projection::Orthographic) {
            const f32 half = camera.lens.orthoHeight * 0.5f;
            out.origin = at.translation + at.rotation.rotate({ndc.x * half * aspect, ndc.y * half, 0.0f});
            out.direction = at.rotation.rotate({0, 0, -1});
        } else {
            const f32 half = tan(camera.lens.fovY * 0.5f);
            out.origin = at.translation;
            out.direction = normalize(at.rotation.rotate({ndc.x * half * aspect, ndc.y * half, -1.0f}));
        }
    });
    return found;
}

bool cameraPixel(const ecs::World& ecsWorld, ecs::Query& cameras, Vec2 screen, Vec3 point, Vec2& out) {
    bool found = false, seen = false;
    i32 order = 0;
    cameras.each<const CameraView, const WorldTransform>([&](Entity entity, const CameraView& camera, const WorldTransform& world) {
        if (!draws(ecsWorld, entity) || !camera.active || camera.texture != render::kNoTexture || (found && camera.order < order)) return;
        found = true;
        order = camera.order;
        const Vec4& v = camera.viewport;
        const Transform at = Transform::fromMat4(world.matrix.toMat4());
        const Vec3 p = conjugate(at.rotation).rotate(point - at.translation);
        const bool flat = camera.lens.projection == render::Projection::Orthographic;
        const f32 aspect = v.z * screen.x / max(v.w * screen.y, 1.0f), half = flat ? camera.lens.orthoHeight * 0.5f : tan(camera.lens.fovY * 0.5f) * -p.z;
        seen = flat || p.z < -0.1f;
        if (seen) out = {(v.x + v.z * (0.5f + 0.5f * p.x / (half * aspect))) * screen.x, (v.y + v.w * (0.5f - 0.5f * p.y / half)) * screen.y};
    });
    return seen;
}

bool PanelSync::pick(Vec2 pixel, Entity only, Entity& entity, Vec2& at) const {
    Ray way;
    if (!ray(pixel, way)) return false;
    f32 nearest = 3.4e38f;
    bool found = false;
    const auto test = [&](Entity candidate, const UiPanel& panel, const WorldTransform& world) {
        if (!panel.visible || !(panel.reach > 0.0f)) return;
        Transform t = Transform::fromMat4(world.matrix.toMat4());
        if (panel.facesCamera) t.rotation = Quat::lookRotation(way.direction);
        const Vec3 normal = t.rotation.rotate({0, 0, 1});
        const f32 toward = dot(normal, way.direction);
        if (abs(toward) < 1e-4f || (toward > 0.0f && !panel.twoSided && only.isNull())) return;
        const f32 distance = dot(t.translation - way.origin, normal) / toward;
        if (distance <= 0.0f || (only.isNull() && (distance >= nearest || distance > panel.reach))) return;
        const Vec3 local = inverse(t.rotation).rotate(way.at(distance) - t.translation);
        const Vec2 size{max(panel.size.x * t.scale.x, 1e-6f), max(panel.size.y * t.scale.y, 1e-6f)};
        const Vec2 uv{local.x / size.x + 0.5f, 0.5f - local.y / size.y};
        if (only.isNull() && (uv.x < 0.0f || uv.y < 0.0f || uv.x >= 1.0f || uv.y >= 1.0f)) return;
        const platform::Extent2D pixels = pixelsOf(panel);
        nearest = distance;
        found = true;
        entity = candidate;
        at = {uv.x * static_cast<f32>(pixels.width), uv.y * static_cast<f32>(pixels.height)};
    };
    if (!only.isNull()) {
        const UiPanel* panel = m_world.get<UiPanel>(only);
        const WorldTransform* world = m_world.get<WorldTransform>(only);
        if (panel && world) test(only, *panel, *world);
        return found;
    }
    m_all.each<const UiPanel, const WorldTransform>([&](Entity candidate, const UiPanel& panel, const WorldTransform& world) { test(candidate, panel, world); });
    if (!found || m_world.get<UiPanel>(entity)->onTop) return found;
    // Not through walls. (Panels hang on them, or stand a little inside of a frame.)
    physics::QueryFilter walls;
    walls.kinematics = walls.dynamics = false;
    physics::RayHit hit;
    const f32 clear = nearest - 0.05f;
    if (clear <= 0.0f || !m_physics.raycast(way.origin, way.direction, clear, hit, walls)) return true;
    entity = {};
    return false;
}

bool PanelSync::send(Entity entity, const platform::Event& event) {
    Record* record = entity.isNull() ? nullptr : m_records.find(entity);
    if (!record || !record->ui) return false;
    if (record->ui->handleEvent(event)) return true;
    const UiPanel* panel = m_world.get<UiPanel>(entity);
    return panel && panel->view && panel->view->handleEvent(event);
}

bool PanelSync::point(Vec2 pixel) {
    m_pixel = pixel;
    m_hasPointer = true;
    Entity entity;
    Vec2 at{};
    if (!pick(pixel, m_held, entity, at) && !m_held.isNull()) return true; // stays where it was
    if (entity != m_over && !m_over.isNull()) {
        platform::Event leave{};
        leave.type = platform::EventType::MouseLeave;
        send(m_over, leave);
    }
    m_over = entity;
    m_overAt = at;
    return !entity.isNull() && send(entity, mouseMove(at));
}

void PanelSync::pointerGone() {
    if (!m_held.isNull() || m_center) return;
    m_hasPointer = false;
    if (m_over.isNull()) return;
    platform::Event leave{};
    leave.type = platform::EventType::MouseLeave;
    send(m_over, leave);
    m_over = {};
}

void PanelSync::unfocus() {
    if (m_focus.isNull()) return;
    // A click beside everything ends editing and closes popups.
    platform::Event event{};
    event.type = platform::EventType::MouseButtonDown;
    event.mouseButton.x = event.mouseButton.y = static_cast<i32>(kElsewhere);
    send(m_focus, event);
    event.type = platform::EventType::MouseButtonUp;
    send(m_focus, event);
    m_focus = {};
}

bool PanelSync::handleEvent(const platform::Event& event) {
    using platform::EventType;
    if (m_records.records().empty()) return false;
    switch (event.type) {
    case EventType::MouseMove:
        if (m_center) return false;
        return point({static_cast<f32>(event.mouseMove.x), static_cast<f32>(event.mouseMove.y)}) && !m_held.isNull();
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp:
    case EventType::TouchBegin:
    case EventType::TouchMove:
    case EventType::TouchEnd:
    case EventType::TouchCancel: {
        const bool touch = event.type >= EventType::TouchBegin && event.type <= EventType::TouchCancel;
        const bool begins = event.type == EventType::MouseButtonDown || event.type == EventType::TouchBegin;
        if (touch) m_pixel = {event.touch.x, event.touch.y};
        else if (!m_center) m_pixel = {static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)};
        if (!begins && m_held.isNull()) return false;
        const Vec2 pixel = m_center && !touch ? m_screen * 0.5f : m_pixel;
        Entity entity;
        Vec2 at = m_overAt;
        const bool hit = pick(pixel, m_held, entity, at);
        if (!m_held.isNull()) entity = m_held;
        if (begins && (!hit || entity != m_focus)) unfocus();
        if (entity.isNull()) return false;
        platform::Event local = event;
        if (touch) {
            local.touch.x = at.x;
            local.touch.y = at.y;
        } else {
            local.mouseButton.x = static_cast<i32>(floor(at.x));
            local.mouseButton.y = static_cast<i32>(floor(at.y));
        }
        const bool taken = send(entity, local);
        if (begins && taken) {
            m_held = m_focus = entity;
            m_over = entity;
            m_overAt = at;
        }
        if (event.type == EventType::MouseButtonUp || event.type == EventType::TouchEnd || event.type == EventType::TouchCancel) {
            m_held = {};
            if (touch) pointerGone();
            return true;
        }
        return taken;
    }
    case EventType::MouseWheel: return send(m_over, event);
    case EventType::MouseLeave:
        pointerGone();
        return false;
    case EventType::KeyDown:
    case EventType::KeyUp:
    case EventType::TextInput:
    case EventType::TextComposition: return send(m_focus, event);
    case EventType::FocusLost:
        for (Record& record : m_records.records()) send(record.entity, event);
        m_held = {};
        return false;
    default: return false;
    }
}

} // namespace nt::runtime
