#include <Nothonics/Editor/AnimationEditor.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>

namespace nt::editor {

using namespace animation;
using platform::Key;

static constexpr u64 kMerge = 0x416E696D00000000ull;
static constexpr StringView kModels = ".glb .gltf .model";

String newClip() {
    String text;
    writeClipText({}, text);
    return text;
}

AnimationEditor::~AnimationEditor() = default;
void AnimationEditor::dispose() { deleteObject(heapAllocator(), this); }

bool AnimationEditor::read(Span<const u8> file, String* error) {
    State state;
    m_ofModel = !path().view().endsWith(".clip");
    if (m_ofModel) {
        m_file.resize(static_cast<u32>(file.size()));
        __builtin_memcpy(m_file.data(), file.data(), file.size());
        state.model = String("@") + path().view();
    } else if (!isAssetText(file)) {
        if (error) *error = "This clip is cooked: open the text that it was made from";
        return false;
    } else if (!readClipText(file, state, error)) {
        return false;
    }
    m_history.reset(move(state));
    m_fresh = true;
    return true;
}

bool AnimationEditor::write(Array<u8>& file, String*) {
    if (m_ofModel) return file = m_file, true;
    String text;
    writeClipText(clip(), text);
    file.resize(text.size());
    __builtin_memcpy(file.data(), text.data(), text.size());
    return true;
}

void AnimationEditor::change(const ClipText& next, StringView label, u64 merge) {
    if (m_ofModel) { // only what one looks at
        static_cast<ClipText&>(m_history.current()) = next;
        return;
    }
    m_history.push(State(next), label, merge);
}

String AnimationEditor::makeClip() {
    if (clip().animation.empty()) return {};
    String name;
    for (const char c : clip().animation.view()) {
        const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_';
        name += plain ? c : '_'; // as in "Armature|Walk"
    }
    const String folder(platform::pathParent(path()));
    String file = platform::pathJoin(folder, String::format("%s.clip", name.cStr()));
    for (u32 i = 2; m_work.files.has(file); ++i) file = platform::pathJoin(folder, String::format("%s%u.clip", name.cStr(), i));
    String text;
    writeClipText(clip(), text);
    if (platform::writeFileAtomic(platform::pathJoin(m_work.folder(), file).cStr(), text.data(), text.size()) != platform::FileError::None) return {};
    m_work.files.read(m_work.folder());
    return file;
}

// --- On the stage ------------------------------------------------------------------------------------------------------------------

void AnimationEditor::Mixed::sample(f32 time, const Skeleton& skeleton, Pose& out) const {
    first->sample(time, skeleton, out);
    if (inPlace) removeRootMotion(*first, skeleton, time, out);
    if (!second || share <= 0.0f) return;
    Pose with;
    with.resize(out.joints.size(), out.morphs.size());
    // At the same part of its way, as when one walks and then runs
    const f32 at = first->duration > 0.0f ? time / first->duration * second->duration : 0.0f;
    second->sample(at, skeleton, with);
    if (inPlace) removeRootMotion(*second, skeleton, at, with);
    blend(out, with, share, out);
}

Transform AnimationEditor::Mixed::sampleJoint(u32 at, f32 time, const Skeleton& skeleton) const { return first->sampleJoint(at, time, skeleton); }

Aabb AnimationEditor::bounds() const { return model() && !model()->bounds().isEmpty() ? model()->bounds() : Aabb{{-1, 0, -1}, {1, 2, 1}}; }

void AnimationEditor::show() {
    m_entity = m_stage.world().create(ecs::LocalTransform{});
    m_shown.clear();
    m_modelVersion = 0;
}

void AnimationEditor::hide() {
    m_model = {};
    if (m_stage.world().alive(m_entity)) m_stage.world().destroyRecursive(m_entity);
    m_entity = {};
    m_stage.update(0.0); // which lets go of the clips
    m_players.clear();
    m_joints.clear();
}

void AnimationEditor::findPlayers(ecs::Entity entity) {
    ecs::World& world = m_stage.world();
    if (const auto* player = world.get<runtime::AnimationPlayer>(entity); player && player->clip && player->skeleton) {
        Player* known = nullptr;
        for (Player& p : m_players) {
            if (p.entity == entity) known = &p;
        }
        if (!known) {
            known = &m_players.emplace();
            known->entity = entity;
            known->clip = makeUnique<Mixed>();
        }
        Mixed& mixed = *known->clip;
        const Clip* const played = player->clip;
        if (played != &mixed) mixed.first = played;
        mixed.second = nullptr;
        for (u32 s = 0; s < model()->skinCount() && !other.empty(); ++s) {
            const u32 with = model()->findAnimation(other);
            if (&model()->skeleton(s) == player->skeleton && with != runtime::Model::kNoAnimation) mixed.second = &model()->clip(s, with);
        }
        mixed.share = share;
        mixed.inPlace = inPlace;
        mixed.duration = mixed.first->duration;
        mixed.loops = false;
        m_duration = max(m_duration, mixed.duration);
        runtime::AnimationPlayer* const now = world.getMut<runtime::AnimationPlayer>(entity);
        now->clip = &mixed;
        now->playing = false; // the time is ours
        now->time = min(timeline.time, mixed.duration);
        // With one, the pose is made in every frame, also when only the mixture has changed.
        if (!world.has<runtime::PoseModifier>(entity)) world.add(entity, runtime::PoseModifier{});
    }
    Array<ecs::Entity> children;
    for (const ecs::Entity child : ecs::childrenOf(world, entity)) children.push(child);
    for (const ecs::Entity child : children) findPlayers(child);
}

void AnimationEditor::update(f64 deltaSeconds) {
    ecs::World& world = m_stage.world();
    const String file = clip().model.empty() ? String() : assetOf(clip().model);
    if (m_model.path() != file.view()) {
        m_model = {};
        if (!file.empty()) m_model = m_stage.engine().assets().load<runtime::Model>(file.view());
        world.add(m_entity, runtime::ModelAsset(m_model));
        m_shown.clear();
        m_fresh = true;
    }
    if (!model()) return;
    if (m_modelVersion != m_model.version()) {
        m_modelVersion = m_model.version();
        if (m_fresh) view.show(bounds());
        // Without a choice it is the first one, as in files.
        if (clip().animation.empty() && model()->animationCount() > 0) m_history.current().animation = model()->animationName(0);
    }
    if (m_shown != clip().animation) {
        m_shown = clip().animation;
        world.getMut<runtime::ModelAsset>(m_entity)->animation = Name(m_shown.view());
        m_duration = 0.0f;
        m_fresh = true;
        return; // it plays from the next frame on
    }
    m_players.removeIf([&](const Player& p) { return !world.alive(p.entity); });
    m_duration = 0.0f;
    findPlayers(m_entity);
    if (m_fresh && m_duration > 0.0f) {
        m_fresh = false;
        timeline.show(m_duration);
        timeline.time = 0.0f;
    }
    m_before = timeline.time;
    if (playing && m_duration > 0.0f) {
        timeline.time += static_cast<f32>(deltaSeconds) * speed;
        if (clip().loops) {
            timeline.time -= floor(timeline.time / m_duration) * m_duration;
        } else if (timeline.time > m_duration || timeline.time < 0.0f) {
            timeline.time = clamp(timeline.time, 0.0f, m_duration);
            playing = false;
        }
        for (const ClipEvent& e : clip().events) {
            const bool wrapped = timeline.time < m_before;
            if (!(wrapped ? e.time > m_before || e.time <= timeline.time : e.time > m_before && e.time <= timeline.time)) continue;
            m_passed = e.name.view();
            m_flash = 0.5;
        }
    }
    m_flash = max(m_flash - deltaSeconds, 0.0);
    drawSkeleton();
}

void AnimationEditor::drawSkeleton() {
    m_joints.clear();
    if (!showSkeleton || m_stage.headless()) return;
    render::DebugDraw& lines = m_stage.engine().debugDraw();
    Pose pose;
    for (const Player& p : m_players) {
        const auto* player = m_stage.world().get<runtime::AnimationPlayer>(p.entity);
        const auto* place = m_stage.world().get<ecs::WorldTransform>(p.entity);
        if (!player || !place) continue;
        const Skeleton& bones = *player->skeleton;
        pose.resize(bones.jointCount());
        p.clip->sample(player->time, bones, pose);
        localToModel(bones, pose.joints.span(), pose.joints.span());
        const u32 first = m_joints.size();
        for (u32 j = 0; j < bones.jointCount(); ++j) {
            m_joints.push({place->matrix.transformPoint(pose.joints[j].translation), bones.names[j]});
            const bool chosen = first + j == joint;
            const i32 parent = bones.parents[j];
            if (parent >= 0) lines.line(m_joints[first + static_cast<u32>(parent)].at, m_joints[first + j].at, chosen ? LinearColor{1, 0.45f, 0.05f, 1} : LinearColor{0.9f, 0.9f, 0.6f, 1}, 0.0f, false);
        }
    }
}

// --- The mouse and the keyboard ---------------------------------------------------------------------------------------------------------

bool AnimationEditor::press(Vec2 mouse, u8) {
    m_mouse = m_pressed = mouse;
    if (!showSkeleton) return true;
    f32 nearest = 10.0f * view.scale;
    joint = kNoJoint;
    for (u32 j = 0; j < m_joints.size(); ++j) {
        Vec2 pixel;
        if (!view.project(m_joints[j].at, pixel) || length(pixel - mouse) >= nearest) continue;
        nearest = length(pixel - mouse);
        joint = j;
    }
    return true;
}

void AnimationEditor::drag(Vec2 mouse, u8) {
    view.orbit(mouse - m_mouse);
    m_mouse = mouse;
}

bool AnimationEditor::key(Key key, u8 modifiers) {
    if (modifiers & (platform::kModifierControl | platform::kModifierAlt)) return false;
    const f32 frame = 1.0f / 30.0f;
    switch (key) {
    case Key::Space:
        if (!playing && !clip().loops && timeline.time >= m_duration) timeline.time = 0.0f;
        playing = !playing;
        return true;
    case Key::Left:
    case Key::Right:
        playing = false;
        timeline.time = clamp(timeline.time + (key == Key::Left ? -frame : frame), 0.0f, m_duration);
        return true;
    case Key::Home: timeline.time = 0.0f; return true;
    case Key::End: timeline.time = m_duration; return true;
    case Key::Delete: {
        if (m_ofModel || timeline.item >= clip().events.size()) return false;
        ClipText next = clip();
        next.events.removeAt(timeline.item);
        timeline.item = Timeline::kNone;
        change(next, "Remove an event");
        return true;
    }
    default: return false;
    }
}

// --- What the user sees ---------------------------------------------------------------------------------------------------------------------

void AnimationEditor::overlay(ui::Context& ui, ui::DrawList& list) {
    const ui::TextStyle style{ui.fontFamily(), 13.0f * view.scale};
    const auto write = [&](Vec2 at, StringView text, ui::Color color) {
        list.text(at + Vec2{view.scale}, style, text, ui::Color::hex(0x000000, 160));
        list.text(at, style, text, color);
    };
    for (u32 j = 0; j < m_joints.size(); ++j) {
        Vec2 pixel;
        if (!view.project(m_joints[j].at, pixel) || !view.rect.contains(pixel)) continue;
        list.circle(pixel, (j == joint ? 5.0f : 3.0f) * view.scale, j == joint ? ui.style().accent : ui::Color::hex(0xFFFFE0, 200));
        if (j == joint) write(pixel + Vec2{8, -8} * view.scale, m_joints[j].name.view(), ui.style().text);
    }
    const Vec2 at{view.rect.min.x + 8.0f * view.scale, view.rect.max.y - 24.0f * view.scale};
    if (clip().model.empty()) write(at, "Choose a model", ui.style().text);
    else if (m_model.state() == asset::AssetState::Failed) write(at, "The model cannot be loaded. The console says why.", ui.style().error);
    else if (!model()) write(at, "Loading...", ui.style().text);
    else if (model()->animationCount() == 0) write(at, "This model has no animations", ui.style().text);
    else write(at, String::format("%.2f s of %.2f s", static_cast<f64>(timeline.time), static_cast<f64>(m_duration)), ui.style().text);
    if (m_flash > 0.0) write(at + Vec2{140.0f * view.scale, 0}, m_passed, ui.style().warning);
}

void AnimationEditor::addEvent(f32 at) {
    ClipText next = clip();
    const ClipEvent made{clamp(at, 0.0f, m_duration), Name("event"), 0.0f};
    u32 place = 0;
    while (place < next.events.size() && next.events[place].time <= made.time) ++place;
    next.events.push(made);
    for (u32 i = next.events.size() - 1; i > place; --i) swap(next.events[i], next.events[i - 1]);
    change(next, "New event");
    timeline.select(1, place);
}

void AnimationEditor::windows(ui::Context& ui) {
    if (!ui.beginWindow("Timeline", {.size = {900, 160}})) return ui.endWindow();
    const f32 widths[] = {90, 110, 170, 200, 1};
    ui.row(widths);
    if (ui.button(playing ? "Pause" : "Play")) key(Key::Space, 0);
    ui.tooltip("Space");
    if (ui.button("To the start")) timeline.time = 0.0f;
    ui.slider("Speed", speed, -2.0f, 2.0f);
    ui.beginDisabled(m_ofModel || m_duration <= 0.0f);
    if (ui.button("New event here")) addEvent(timeline.time);
    ui.tooltip(m_ofModel ? "Events belong to .clip files" : "Or a double click on the row");
    ui.endDisabled();
    ui.row(1);
    TimelineItem whole;
    whole.length = m_duration;
    whole.label = clip().animation;
    whole.fixed = true;
    whole.stretches = false;
    Array<TimelineItem> events;
    for (const ClipEvent& e : clip().events) events.push({e.time, 0.0f, e.name.view(), ui::Color::hex(0xFFC457)});
    const TimelineRow rows[] = {{"Animation", {&whole, m_duration > 0.0f ? 1u : 0u}}, {"Events", events.span(), false, m_ofModel}};
    const TimelineAction action = timeline.draw(ui, "timeline", rows, m_duration);
    if (action.scrubbed) {
        playing = false;
        timeline.time = min(timeline.time, m_duration);
    }
    if (!m_ofModel && action.kind == TimelineAction::Kind::Add && action.row == 1) addEvent(action.start);
    if (!m_ofModel && action.kind == TimelineAction::Kind::Move && action.row == 1 && action.item < clip().events.size()) {
        ClipText next = clip();
        u32 i = action.item;
        next.events[i].time = clamp(action.start, 0.0f, m_duration);
        for (; i > 0 && next.events[i - 1].time > next.events[i].time; --i) swap(next.events[i], next.events[i - 1]);
        for (; i + 1 < next.events.size() && next.events[i + 1].time < next.events[i].time; ++i) swap(next.events[i], next.events[i + 1]);
        timeline.item = i;
        change(next, "Move an event", kMerge + 0x1000 + action.drag);
    }
    ui.endWindow();
}

void AnimationEditor::eventPanel(ui::Context& ui) {
    if (timeline.row != 1 || timeline.item >= clip().events.size()) return ui.label("Events tell the game when a foot is down or a sword hits.", ui.style().textDim);
    ClipText next = clip();
    ClipEvent& event = next.events[timeline.item];
    ui.pushId(static_cast<u64>(timeline.item));
    String name(event.name.view());
    bool changed = ui.textField("Name", name);
    if (changed && !name.empty()) event.name = Name(name.view());
    changed = changed && !name.empty();
    changed |= ui.drag("Value", event.value, 0.01f);
    ui.tooltip("For the game: how loud, which foot");
    ui.value("At", String::format("%.3f s", static_cast<f64>(event.time)));
    ui.popId();
    if (changed) change(next, "Event", kMerge + 1);
    if (ui.button("Remove")) key(Key::Delete, 0);
}

void AnimationEditor::panel(ui::Context& ui) {
    ClipText next = clip();
    bool changed = false;
    if (!m_ofModel) changed |= pickFile(ui, "Model", next.model, kModels);
    if (model()) {
        if (m_ofModel) {
            for (u32 i = 0; i < model()->animationCount(); ++i) {
                ui.pushId(static_cast<u64>(i));
                if (ui.selectable(model()->animationName(i), model()->animationName(i) == clip().animation.view())) next.animation = model()->animationName(i), changed = true;
                ui.popId();
            }
        } else if (ui.beginCombo("Animation", clip().animation)) {
            for (u32 i = 0; i < model()->animationCount(); ++i) {
                if (ui.selectable(model()->animationName(i), model()->animationName(i) == clip().animation.view())) next.animation = model()->animationName(i), changed = true;
            }
            ui.endCombo();
        }
    }
    changed |= ui.checkbox("Loops", next.loops);
    if (changed) {
        if (next.animation != clip().animation) next.events.clear();
        change(next, "Clip", kMerge + 2);
        next = clip();
        changed = false;
    }
    if (m_ofModel) {
        ui.beginDisabled(clip().animation.empty());
        if (ui.button("Make a .clip of it")) {
            const String made = makeClip();
            m_work.say(made.empty() ? String("It cannot be written") : String::format("Wrote %s", made.cStr()));
        }
        ui.endDisabled();
        ui.tooltip("A file for this animation, which can have events, and which many characters can share");
        if (ui.button("Open in its program")) platform::openExternally(platform::pathJoin(m_work.folder(), path()));
    }
    if (ui.section("Look")) {
        ui.checkbox("Skeleton", showSkeleton);
        if (showSkeleton && joint < m_joints.size()) ui.value("Joint", String::format("%s (%u)", m_joints[joint].name.cStr(), joint));
        ui.checkbox("Stays in its place", inPlace);
        ui.tooltip("Without the way that the character goes, which the game may take over (root motion)");
        if (model() && ui.beginCombo("Mix with", other.empty() ? StringView("Nothing") : other.view())) {
            if (ui.selectable("Nothing", other.empty())) other.clear();
            for (u32 i = 0; i < model()->animationCount(); ++i) {
                if (ui.selectable(model()->animationName(i), model()->animationName(i) == other.view())) other = model()->animationName(i);
            }
            ui.endCombo();
        }
        if (!other.empty()) ui.slider("How much", share, 0.0f, 1.0f);
    }
    if (m_ofModel) return;
    if (ui.section("Event")) eventPanel(ui);
    next = clip();
    if (ui.section("Size", false)) {
        f32 millimeters = next.settings.tolerance * 1000.0f;
        if (ui.drag("Largest error", millimeters, 0.01f, 0.001f, 100.0f, "%.3g mm")) next.settings.tolerance = millimeters * 0.001f, changed = true;
        ui.tooltip("How far any part may be from where it was. More makes the file smaller");
        f32 reach = next.settings.skinDistance;
        if (ui.drag("Skin from bone", reach, 0.002f, 0.001f, 10.0f, "%.3f m")) next.settings.skinDistance = reach, changed = true;
        changed |= ui.slider("Pictures a second", next.settings.sampleRate, 5.0f, 120.0f, "%.0f");
        if (changed) change(next, "Size", kMerge + 3);
    }
}

} // namespace nt::editor
