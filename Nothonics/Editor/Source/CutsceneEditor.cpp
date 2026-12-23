#include <Nothonics/Core/Json.h>
#include <Nothonics/Editor/CutsceneEditor.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/ComponentText.h>
#include <Nothonics/Runtime/Model.h>

namespace nt::editor {

using namespace runtime;
using platform::Key;
using Track = CutsceneEditor::Track;
using Pick = CutsceneEditor::Pick;
using File = CutsceneFile;

static constexpr u64 kMerge = 0x4375747300000000ull;
static constexpr u32 kNone = Timeline::kNone;
static constexpr f32 kFrame = 1.0f / 30.0f;

String newCutscene() {
    File file;
    file.minDuration = 5.0f;
    String text;
    writeCutsceneFile(file, text);
    return text;
}

CutsceneEditor::~CutsceneEditor() = default;
void CutsceneEditor::dispose() { deleteObject(heapAllocator(), this); }

u64 CutsceneEditor::State::bytes() const {
    u64 all = sizeof(State) + (shots.size() + sounds.size() + events.size() + subtitles.size()) * sizeof(Sound);
    for (const Actor& a : actors) {
        all += sizeof(Actor) + (a.position.keys.size() + a.rotation.keys.size() + a.scale.keys.size()) * sizeof(CutsceneFile::Key) + a.clips.size() * sizeof(Clip);
        for (const Property& p : a.properties) all += sizeof(Property) + p.keys.keys.size() * sizeof(CutsceneFile::Key);
    }
    return all;
}

bool CutsceneEditor::read(Span<const u8> file, String* error) {
    State state;
    if (!readCutsceneFile(file, state, error)) return false;
    m_history.reset(move(state));
    m_pick = {};
    m_fresh = true;
    ++m_version;
    return true;
}

bool CutsceneEditor::write(Array<u8>& file, String*) {
    String text;
    writeCutsceneFile(cutscene(), text);
    file.resize(text.size());
    __builtin_memcpy(file.data(), text.data(), text.size());
    return true;
}

// --- Changes ------------------------------------------------------------------------------------------------------------------------

namespace {

// Puts one item of a list where it belongs, after its time has changed. Returns its new number.
template <typename T, typename F>
u32 putInOrder(Array<T>& list, u32 i, F&& timeOf) {
    for (; i > 0 && timeOf(list[i - 1]) > timeOf(list[i]); --i) swap(list[i], list[i - 1]);
    for (; i + 1 < list.size() && timeOf(list[i + 1]) < timeOf(list[i]); ++i) swap(list[i], list[i + 1]);
    return i;
}
f32 startOf(const File::Key& k) { return k.time; }
f32 startOf(const File::Clip& c) { return c.start; }
f32 startOf(const File::Shot& s) { return s.start; }
f32 startOf(const File::Sound& s) { return s.start; }
f32 startOf(const File::Event& e) { return e.time; }
f32 startOf(const Cutscene::Subtitle& s) { return s.start; }
template <typename T>
u32 putInOrder(Array<T>& list, u32 i) {
    return putInOrder(list, i, [](const T& t) { return startOf(t); });
}
template <typename T>
u32 insert(Array<T>& list, T item) {
    list.push(move(item));
    return putInOrder(list, list.size() - 1);
}

// Another key at the same moment stays the only one there.
bool freeAt(const File::Keys& keys, u32 but, f32 time) {
    for (u32 i = 0; i < keys.keys.size(); ++i) {
        if (i != but && abs(keys.keys[i].time - time) < 2e-3f) return false;
    }
    return true;
}

bool sameProperty(const File::Property& a, const File::Property& b) { return a.component == b.component && a.member == b.member; }

// Something that the cutscene has changed, and does not anymore: how it was, only the scene knows.
bool hasLost(const File& before, const File& now) {
    for (const File::Actor& a : before.actors) {
        const u32 same = now.find(a.name);
        for (const File::Property& p : a.properties) {
            bool there = false;
            if (same != File::kNobody) {
                for (const File::Property& q : now.actors[same].properties) there = there || (sameProperty(p, q) && !q.keys.empty());
            }
            if (!there) return true;
        }
    }
    return false;
}

} // namespace

void CutsceneEditor::changed() {
    ++m_version;
    const File& file = cutscene();
    if (m_pick.ofActor() && m_pick.actor >= file.actors.size()) m_pick = {};
    if (m_pick.track == Track::Property && m_pick.property >= file.actors[m_pick.actor].properties.size()) m_pick = {Track::Actor, m_pick.actor};
    u32 items = 0;
    switch (m_pick.track) {
    case Track::Camera: items = file.shots.size(); break;
    case Track::Subtitles: items = file.subtitles.size(); break;
    case Track::Sounds: items = file.sounds.size(); break;
    case Track::Events: items = file.events.size(); break;
    case Track::Clips: items = file.actors[m_pick.actor].clips.size(); break;
    case Track::Position:
    case Track::Rotation:
    case Track::Scale:
    case Track::Property: items = keysOf(m_pick)->keys.size(); break;
    case Track::Actor:
    case Track::None: break;
    }
    if (m_pick.item >= items) m_pick.item = kNone;
}

void CutsceneEditor::change(const File& next, StringView label, u64 merge) {
    m_history.push(State(next), label, merge);
    changed();
}
void CutsceneEditor::undo() {
    if (m_history.undo()) changed();
}
void CutsceneEditor::redo() {
    if (m_history.redo()) changed();
}

File::Keys* CutsceneEditor::keysOf(File& file, const Pick& pick) const {
    if (!pick.ofActor() || pick.actor >= file.actors.size()) return nullptr;
    File::Actor& actor = file.actors[pick.actor];
    switch (pick.track) {
    case Track::Position: return &actor.position;
    case Track::Rotation: return &actor.rotation;
    case Track::Scale: return &actor.scale;
    case Track::Property: return pick.property < actor.properties.size() ? &actor.properties[pick.property].keys : nullptr;
    case Track::Camera:
    case Track::Subtitles:
    case Track::Sounds:
    case Track::Events:
    case Track::Actor:
    case Track::Clips:
    case Track::None: break;
    }
    return nullptr;
}

u32 CutsceneEditor::addActor(StringView name) {
    if (const u32 there = cutscene().find(name); there != File::kNobody) return there;
    File next = cutscene();
    next.actors.emplace().name = name;
    change(next, "Add an actor");
    return next.actors.size() - 1;
}

void CutsceneEditor::removeActor(u32 actor) {
    if (actor >= cutscene().actors.size()) return;
    File next = cutscene();
    next.actors.removeAt(actor);
    next.shots.removeIf([&](const File::Shot& s) { return s.camera == actor; });
    const auto fit = [&](u32& other) {
        if (other == File::kNobody) return;
        if (other == actor) other = File::kNobody;
        else if (other > actor) --other;
    };
    for (File::Shot& s : next.shots) fit(s.camera), fit(s.aim);
    for (File::Sound& s : next.sounds) fit(s.actor);
    m_pick = {};
    change(next, "Remove an actor");
}

void CutsceneEditor::renameActor(u32 actor, StringView name) {
    if (actor >= cutscene().actors.size() || name.empty() || cutscene().find(name) != File::kNobody) return;
    File next = cutscene();
    next.actors[actor].name = name;
    change(next, "Name an actor", kMerge + 0x20);
}

void CutsceneEditor::add(const Pick& row, f32 at) {
    File next = cutscene();
    Pick made = row;
    at = max(at, 0.0f);
    const auto firstFile = [&](StringView endings) {
        Array<StringView> files;
        m_work.files.find(endings, {}, files);
        return files.empty() ? String() : String("@") + files[0];
    };
    switch (row.track) {
    case Track::Camera: {
        File::Shot shot;
        shot.start = at;
        shot.camera = File::kNobody;
        // The next one after that which is seen then
        Array<u32> known;
        for (u32 i = 0; i < next.actors.size(); ++i) {
            for (const String& name : m_cameras) {
                if (name == next.actors[i].name) known.push(i);
            }
        }
        u32 seen = File::kNobody;
        for (const File::Shot& s : next.shots) seen = s.start <= at ? s.camera : seen;
        for (u32 i = 0; i < known.size(); ++i) {
            if (known[i] == seen) shot.camera = known[(i + 1) % known.size()];
        }
        if (shot.camera == File::kNobody && !known.empty()) shot.camera = known[0];
        if (known.size() < 2) { // more of them are in the scene
            for (const String& name : m_cameras) {
                if (next.find(name) != File::kNobody) continue;
                next.actors.emplace().name = name;
                shot.camera = next.actors.size() - 1;
                break;
            }
        }
        if (shot.camera == File::kNobody) return m_work.say("The scene has no cameras that are off. Shots show what those see");
        made.item = insert(next.shots, shot);
        break;
    }
    case Track::Subtitles: made.item = insert(next.subtitles, Cutscene::Subtitle{at, at + 2.0f, {}, "Text"}); break;
    case Track::Sounds: {
        File::Sound sound;
        sound.start = at;
        sound.sound = firstFile(endingsOf("nt::audio::Sound"));
        if (sound.sound.empty()) return m_work.say("The project has no sounds");
        made.item = insert(next.sounds, move(sound));
        break;
    }
    case Track::Events: made.item = insert(next.events, File::Event{at, "event"}); break;
    case Track::Clips: {
        File::Clip clip;
        clip.start = at;
        clip.clip = firstFile(".clip");
        if (clip.clip.empty()) return m_work.say("The project has no .clip: open a model and make one of its animations");
        made.item = insert(next.actors[row.actor].clips, move(clip));
        break;
    }
    case Track::Position:
    case Track::Rotation:
    case Track::Scale:
    case Track::Property: {
        File::Keys* const keys = keysOf(next, row);
        if (!keys) return;
        Vec4 value = keys->at(at);
        if (keys->empty()) {
            const ecs::Entity entity = entityOf(row.actor);
            if (entity.isNull()) return m_work.say("The scene has no such entity");
            const Transform place = inverse(m_stage.world().alive(m_origin) ? placeOf(m_origin) : Transform{}) * placeOf(entity);
            if (row.track == Track::Position) value = Vec4(place.translation, 0.0f);
            if (row.track == Track::Rotation) value = Vec4(degreesFromRotation(place.rotation), 0.0f);
            if (row.track == Track::Scale) value = Vec4(place.scale, 0.0f);
        }
        made.item = keys->set(at, value);
        break;
    }
    case Track::Actor:
    case Track::None: return;
    }
    change(next, "Add to the cutscene");
    m_pick = made;
}

void CutsceneEditor::removePicked() {
    const Pick p = m_pick;
    if (p.track == Track::Actor) return removeActor(p.actor);
    File next = cutscene();
    if (p.item == kNone) {
        if (p.track != Track::Property) return;
        next.actors[p.actor].properties.removeAt(p.property);
        m_pick = {Track::Actor, p.actor};
        return change(next, "Remove a property");
    }
    switch (p.track) {
    case Track::Camera: next.shots.removeAt(p.item); break;
    case Track::Subtitles: next.subtitles.removeAt(p.item); break;
    case Track::Sounds: next.sounds.removeAt(p.item); break;
    case Track::Events: next.events.removeAt(p.item); break;
    case Track::Clips: next.actors[p.actor].clips.removeAt(p.item); break;
    case Track::Position:
    case Track::Rotation:
    case Track::Scale:
    case Track::Property: keysOf(next, p)->keys.removeAt(p.item); break;
    case Track::Actor:
    case Track::None: return;
    }
    m_pick.item = kNone;
    change(next, "Remove from the cutscene");
}

// The angles for the same rotation that are nearest to those which are there: 350 rather than -10 degrees after 340
Vec3 CutsceneEditor::nearAngles(Vec3 degrees, const File::Actor& actor) const {
    if (actor.rotation.empty()) return degrees;
    const Vec3 near = actor.rotation.at(m_time).xyz();
    const Vec3 other{180.0f - degrees.x, degrees.y + 180.0f, degrees.z + 180.0f}; // the other way to say it
    const auto turned = [&](Vec3 d) {
        return Vec3{d.x + floor((near.x - d.x) / 360.0f + 0.5f) * 360.0f, d.y + floor((near.y - d.y) / 360.0f + 0.5f) * 360.0f, d.z + floor((near.z - d.z) / 360.0f + 0.5f) * 360.0f};
    };
    const Vec3 a = turned(degrees), b = turned(other);
    return lengthSquared(b - near) + 1e-2f < lengthSquared(a - near) ? b : a;
}

void CutsceneEditor::setKeys(const Transform& place, bool position, bool rotation, bool scale, StringView label, u64 merge) {
    if (!m_pick.ofActor() || m_pick.actor >= cutscene().actors.size()) return;
    const Transform local = inverse(m_stage.world().alive(m_origin) ? placeOf(m_origin) : Transform{}) * place;
    File next = m_gizmo.held() ? m_before : cutscene();
    File::Actor& actor = next.actors[m_pick.actor];
    Pick made{Track::Actor, m_pick.actor};
    if (scale) made = {Track::Scale, m_pick.actor, 0, actor.scale.set(m_time, Vec4(local.scale, 0.0f))};
    if (rotation) made = {Track::Rotation, m_pick.actor, 0, actor.rotation.set(m_time, Vec4(nearAngles(degreesFromRotation(local.rotation), actor), 0.0f))};
    if (position) made = {Track::Position, m_pick.actor, 0, actor.position.set(m_time, Vec4(local.translation, 0.0f))};
    change(next, label, merge);
    m_pick = made;
}

void CutsceneEditor::keyPlace(bool position, bool rotation, bool scale) {
    const ecs::Entity entity = m_pick.ofActor() ? entityOf(m_pick.actor) : ecs::Entity{};
    if (entity.isNull()) return m_work.say("Choose an actor that is in the scene");
    setKeys(placeOf(entity), position, rotation, scale, "Key", 0);
}

void CutsceneEditor::keyFromView() {
    const render::Camera from = view.camera();
    setKeys({from.position, from.rotation, {1, 1, 1}}, true, true, false, "Place a camera", 0);
}

namespace {

// All members with numbers
class MemberList final : public FieldVisitor {
public:
    MemberList(StringView component, Array<CutsceneEditor::Member>& out) : m_component(component), m_out(out) {}
    bool enter(const char* group) override {
        m_lengths.push(m_path.size());
        m_path += group;
        m_path += '.';
        return true;
    }
    void leave() override {
        m_path.resize(m_lengths.back());
        m_lengths.pop();
    }
    void field(const FieldRef& f) override {
        CutsceneEditor::Member m;
        switch (f.kind) {
        case FieldRef::Kind::Bool: m.flag = true, m.value.x = *static_cast<const bool*>(f.value) ? 1.0f : 0.0f; break;
        case FieldRef::Kind::Int: m.value.x = static_cast<f32>(*static_cast<const i32*>(f.value)); break;
        case FieldRef::Kind::UInt: m.value.x = static_cast<f32>(*static_cast<const u32*>(f.value)); break;
        case FieldRef::Kind::Number: m.value.x = *static_cast<const f32*>(f.value); break;
        case FieldRef::Kind::Numbers:
            if (f.count > 4) return;
            m.parts = f.count;
            for (u32 i = 0; i < f.count; ++i) m.value[i] = static_cast<const f32*>(f.value)[i];
            break;
        case FieldRef::Kind::Color: {
            const LinearColor& c = *static_cast<const LinearColor*>(f.value);
            m.parts = 3, m.color = true, m.value = {c.r, c.g, c.b, 0};
            break;
        }
        case FieldRef::Kind::Rotation: m.parts = 3, m.angles = true, m.value = Vec4(degreesFromRotation(*static_cast<const Quat*>(f.value)), 0.0f); break;
        case FieldRef::Kind::Text:
        case FieldRef::Kind::Name:
        case FieldRef::Kind::Entity:
        case FieldRef::Kind::Choice:
        case FieldRef::Kind::Asset:
        case FieldRef::Kind::Data:
        case FieldRef::Kind::Reflected:
        case FieldRef::Kind::List: return;
        }
        m.component = m_component;
        m.member = m_path + f.name;
        m_out.push(move(m));
    }

private:
    String m_component, m_path;
    Array<u32> m_lengths;
    Array<CutsceneEditor::Member>& m_out;
};

} // namespace

void CutsceneEditor::membersOf(ecs::Entity entity, Array<Member>& members) const {
    ecs::World& world = m_stage.world();
    if (!world.alive(entity)) return;
    for (const UniquePtr<ComponentTypes::Type>& type : m_stage.engine().components().all()) {
        if (!world.hasComponent(entity, type->id)) continue;
        MemberList list(type->name, members);
        ComponentText::visit(*type, const_cast<void*>(world.getComponent(entity, type->id)), list, false, nullptr, [](const String&) {});
    }
}

bool CutsceneEditor::addProperty(u32 actor, StringView component, StringView member) {
    if (actor >= cutscene().actors.size()) return false;
    Array<Member> members;
    membersOf(entityOf(actor), members);
    for (const Member& m : members) {
        if (m.component != component || m.member != member) continue;
        File next = cutscene();
        File::Property property;
        property.component = m.component;
        property.member = m.member;
        property.parts = m.parts;
        for (u32 i = 0; i < next.actors[actor].properties.size(); ++i) {
            if (!sameProperty(next.actors[actor].properties[i], property)) continue;
            m_pick = {Track::Property, actor, i};
            return true;
        }
        property.keys.set(m_time, m.value);
        next.actors[actor].properties.push(move(property));
        change(next, "Add a property");
        m_pick = {Track::Property, actor, next.actors[actor].properties.size() - 1, 0};
        return true;
    }
    return false;
}

// --- On the stage ---------------------------------------------------------------------------------------------------------------------

String CutsceneEditor::shownScene() const { return cutscene().editScene.empty() ? m_work.path() : cutscene().editScene; }
ecs::Entity CutsceneEditor::entityOf(u32 actor) const { return actor < m_entities.size() && m_stage.running() && m_stage.world().alive(m_entities[actor]) ? m_entities[actor] : ecs::Entity{}; }

Transform CutsceneEditor::placeOf(ecs::Entity entity) const {
    const ecs::World& world = m_stage.world();
    Transform place;
    for (; !entity.isNull(); entity = ecs::parentOf(world, entity)) {
        if (const auto* local = world.get<ecs::LocalTransform>(entity)) place = local->value * place;
    }
    return place;
}

Aabb CutsceneEditor::bounds() const {
    Aabb all = Aabb::empty();
    for (u32 i = 0; i < m_entities.size(); ++i) {
        if (const ecs::Entity e = entityOf(i); !e.isNull()) all.expand(placeOf(e).translation);
    }
    if (all.isEmpty()) return {{-3, 0, -3}, {3, 2, 3}};
    return {all.min - Vec3{1.5f, 0.5f, 1.5f}, all.max + Vec3{1.5f, 2.0f, 1.5f}};
}

render::Camera CutsceneEditor::eye() const {
    render::Camera camera = view.camera();
    if (!through || !m_stage.running() || !m_stage.world().alive(m_camera)) return camera;
    const Transform place = placeOf(m_camera);
    camera.position = place.translation;
    camera.rotation = place.rotation;
    camera.projection = render::Projection::Perspective;
    camera.fovY = m_stage.world().get<CameraView>(m_camera)->lens.fovY;
    return camera;
}

void CutsceneEditor::show() {
    m_stage.engine().setEditing(true);
    m_seenVersion = 0;
    m_scene = {};
    loadScene();
}

void CutsceneEditor::hide() {
    stopSounds();
    m_stage.clear();
    m_level = m_root = m_origin = m_player = m_camera = {};
    m_stage.update(0.0); // which lets go of the clips
    m_entities.clear();
    m_cast.clear();
    m_data = {};
    m_scene = {};
    m_stage.engine().setEditing(false);
    m_stage.showSun(true);
}

void CutsceneEditor::loadScene() {
    ecs::World& world = m_stage.world();
    const ecs::Entity before[] = {m_level, m_player, m_camera};
    for (const ecs::Entity e : before) {
        if (world.alive(e)) world.destroyRecursive(e);
    }
    m_level = m_root = m_origin = m_player = m_camera = {};
    m_cast.clear();
    m_entities.clear();
    m_names.clear();
    m_cameras.clear();
    const String wanted = shownScene();
    if (m_scene.path() != wanted.view()) {
        m_scene = {};
        if (!wanted.empty()) m_scene = m_stage.engine().assets().load<SceneData>(wanted);
    }
    if (!wanted.empty()) m_level = world.create(ecs::LocalTransform{}, SceneAsset{m_scene});
    m_stage.showSun(wanted.empty());
    m_player = world.create(ecs::LocalTransform{});
    m_camera = world.create(ecs::LocalTransform{}, CameraView{});
    world.getMut<CameraView>(m_camera)->active = false;
    m_cameraPlace = {};
}

// Once, when the scene is there. The engine only shows it: nothing has moved yet.
void CutsceneEditor::findCast() {
    ecs::World& world = m_stage.world();
    if (m_level.isNull()) return;
    const ecs::Entity root = m_stage.engine().sceneRootOf(m_level);
    if (root == m_root) return;
    if (!m_root.isNull()) return loadScene(); // its file has changed
    m_root = root;
    Array<ecs::Entity> named;
    const auto visit = [&](auto&& self, ecs::Entity entity) -> void {
        if (ComponentText::isMade(world, entity) && entity != root) return;
        if (world.has<EntityName>(entity)) named.push(entity);
        if (const auto* played = world.get<CutsceneAsset>(entity); played && played->cutscene.path() == path().view()) m_origin = entity;
        for (const ecs::Entity child : ecs::childrenOf(world, entity)) self(self, child);
    };
    visit(visit, root);
    const auto nameOf = [&](ecs::Entity e) { return world.get<EntityName>(e)->name; };
    i32 order = 0x7FFFFFFF;
    for (const ecs::Entity e : named) {
        String name(nameOf(e).view());
        if (name.empty()) continue;
        // Of several with the same name, those below another one can be told apart.
        u32 same = 0;
        for (const ecs::Entity other : named) same += nameOf(other) == nameOf(e) ? 1 : 0;
        if (const ecs::Entity above = ecs::parentOf(world, e); same > 1 && !above.isNull() && above != root && world.has<EntityName>(above)) name = String(nameOf(above).view()) + "/" + name;
        bool known = false;
        for (const String& n : m_names) known = known || n == name;
        if (known) continue;
        const CameraView* const lens = world.get<CameraView>(e);
        if (lens && lens->texture == render::kNoTexture) {
            if (!lens->active) {
                m_cameras.push(name);
            } else if (lens->order < order) { // the game's
                order = lens->order;
                m_cameraPlace = placeOf(e);
                m_cameraPlace.scale = {1, 1, 1};
                m_cameraFov = lens->lens.fovY;
            }
        }
        m_names.push(move(name));
    }
    ++m_version;
}

void CutsceneEditor::loadAssets() {
    asset::AssetManager& assets = m_stage.engine().assets();
    const File& file = cutscene();
    Array<asset::AssetHandle<animation::CompressedClip>> clips;
    Array<asset::AssetHandle<audio::Sound>> noises;
    for (const File::Actor& a : file.actors) {
        for (const File::Clip& c : a.clips) clips.push(assets.load<animation::CompressedClip>(assetOf(c.clip)));
    }
    for (const File::Sound& s : file.sounds) noises.push(assets.load<audio::Sound>(assetOf(s.sound)));
    m_data.file = file;
    m_data.clips = move(clips);
    m_data.sounds = move(noises);
}

f32 CutsceneEditor::lengthOf(u32 actor, u32 clip) const {
    const File::Clip& c = cutscene().actors[actor].clips[clip];
    if (c.desc.length > 0.0f) return c.desc.length;
    u32 number = clip;
    for (u32 i = 0; i < actor; ++i) number += cutscene().actors[i].clips.size();
    const animation::CompressedClip* const played = number < m_data.clips.size() ? m_data.clips[number].get() : nullptr;
    return played ? max((played->duration - c.desc.from) / max(c.desc.speed, 1e-3f), 0.05f) : 1.0f;
}
f32 CutsceneEditor::lengthOfSound(u32 sound) const {
    const audio::Sound* const heard = sound < m_data.sounds.size() ? m_data.sounds[sound].get() : nullptr;
    return heard ? max(static_cast<f32>(heard->info().seconds()), 0.05f) : 0.0f;
}

void CutsceneEditor::showAt(f32 seconds) {
    playing = false;
    stopSounds();
    m_time = timeline.time = max(seconds, 0.0f);
}

void CutsceneEditor::playSounds(f32 from, f32 to) {
    if (!sounds) return;
    for (u32 i = 0; i < cutscene().sounds.size() && i < m_data.sounds.size(); ++i) {
        const File::Sound& s = cutscene().sounds[i];
        if (s.start < from || s.start >= to || !m_data.sounds[i].get()) continue;
        audio::VoiceDesc desc;
        desc.volume = s.volume;
        desc.loop = s.loop;
        desc.pitch = max(speed, 0.05f);
        m_voices.push(m_work.engine().audio().play(*m_data.sounds[i].get(), desc));
    }
}
void CutsceneEditor::stopSounds() {
    for (const audio::VoiceId voice : m_voices) m_work.engine().audio().stop(voice);
    m_voices.clear();
}

void CutsceneEditor::update(f64 deltaSeconds) {
    ecs::World& world = m_stage.world();
    if (m_scene.path() != shownScene().view()) {
        loadScene();
        m_fresh = true;
    }
    findCast();
    u64 seen = 1;
    const auto look = [&](const auto& handle) { seen = seen * 31 + handle.version() * 2 + (handle.get() ? 1 : 0); };
    for (const auto& c : m_data.clips) look(c);
    for (const auto& s : m_data.sounds) look(s);
    if (m_seenVersion != m_version || m_seenAssets != seen) {
        if (m_seenVersion != 0 && hasLost(m_data.file, cutscene()) && !m_root.isNull()) loadScene();
        m_seenVersion = m_version;
        m_seenAssets = seen;
        loadAssets();
        completeCutscene(m_data, m_stage.engine().components());
        // Who plays: names are looked for from where the cutscene is.
        const ecs::Entity from = m_origin.isNull() ? m_root : m_origin;
        m_entities.clear();
        for (const File::Actor& a : cutscene().actors) {
            ecs::Entity found = from.isNull() ? ecs::Entity{} : findActor(world, from, a.name);
            // Not something of the editor
            if (found == m_player || found == m_camera || !world.has<ecs::LocalTransform>(found)) found = {};
            m_entities.push(found);
            bool known = found.isNull();
            for (const Cast& c : m_cast) known = known || c.entity == found;
            if (!known) m_cast.push({found, world.get<ecs::LocalTransform>(found)->value});
        }
        CutscenePlayer player;
        player.scene = m_data.scene.get();
        for (const ecs::Entity e : m_entities) player.actors.push(e);
        player.camera = m_camera;
        player.playing = false;
        world.add(m_player, move(player));
    }
    if (m_fresh && (m_level.isNull() || !m_root.isNull())) {
        m_fresh = false;
        view.show(bounds());
        timeline.show(max(duration(), 1.0f));
        m_time = timeline.time = 0.0f;
    }
    if (playing) {
        const f32 before = m_time, end = duration();
        m_time += static_cast<f32>(deltaSeconds) * speed;
        playSounds(before, m_time);
        if (m_time >= end) {
            stopSounds();
            m_time = again ? 0.0f : end;
            playing = again;
        }
        timeline.time = m_time;
    }
    // Each time from how the scene has it: what is no longer in the cutscene goes back there.
    for (const Cast& c : m_cast) {
        if (world.alive(c.entity)) world.getMut<ecs::LocalTransform>(c.entity)->value = c.own;
    }
    world.getMut<ecs::LocalTransform>(m_camera)->value = m_cameraPlace;
    world.getMut<CameraView>(m_camera)->lens.fovY = m_cameraFov;
    world.getMut<ecs::LocalTransform>(m_player)->value = world.alive(m_origin) ? placeOf(m_origin) : Transform{};
    world.getMut<CutscenePlayer>(m_player)->time = m_time;
}

// --- The mouse and the keyboard ---------------------------------------------------------------------------------------------------------

Transform CutsceneEditor::pivot() const {
    Transform place = placeOf(entityOf(m_pick.actor));
    if (tools && !tools->local && tools->mode != GizmoMode::Scale) place.rotation = {};
    return place;
}
bool CutsceneEditor::hasHandle() const { return !through && tools && tools->mode != GizmoMode::Select && m_pick.ofActor() && !entityOf(m_pick.actor).isNull(); }

bool CutsceneEditor::press(Vec2 mouse, u8) {
    m_mouse = m_pressed = mouse;
    if (through) return true;
    if (hasHandle()) {
        m_history.seal();
        m_before = cutscene();
        m_start = placeOf(entityOf(m_pick.actor));
        if (m_gizmo.begin(view, mouse, tools->mode, pivot())) return playing = false, stopSounds(), true;
    }
    f32 nearest = 14.0f * view.scale;
    u32 found = File::kNobody;
    for (u32 i = 0; i < m_entities.size(); ++i) {
        Vec2 pixel;
        const ecs::Entity e = entityOf(i);
        if (e.isNull() || !view.project(placeOf(e).translation, pixel) || length(pixel - mouse) >= nearest) continue;
        nearest = length(pixel - mouse);
        found = i;
    }
    if (found != File::kNobody) m_pick = {Track::Actor, found};
    return true;
}

void CutsceneEditor::drag(Vec2 mouse, u8) {
    const Vec2 step = mouse - m_mouse;
    m_mouse = mouse;
    if (through) return;
    if (!m_gizmo.held()) return view.orbit(step);
    const Transform now = m_gizmo.drag(mouse, tools->snap).apply(m_start);
    const GizmoMode mode = tools->mode;
    setKeys(now, mode == GizmoMode::Move, mode == GizmoMode::Rotate, mode == GizmoMode::Scale, "Move an actor", kMerge + 0x10);
}

void CutsceneEditor::release(Vec2, u8) {
    m_gizmo.end();
    m_history.seal();
}

void CutsceneEditor::cancel() {
    if (m_gizmo.held()) change(m_before, "Move an actor", kMerge + 0x10);
    m_gizmo.end();
}

bool CutsceneEditor::key(Key key, u8 modifiers) {
    if (modifiers & (platform::kModifierControl | platform::kModifierAlt)) return false;
    switch (key) {
    case Key::Space:
        if (!playing && m_time >= duration()) m_time = 0.0f;
        playing = !playing;
        if (!playing) stopSounds();
        return true;
    case Key::Left: showAt(m_time - kFrame); return true;
    case Key::Right: showAt(m_time + kFrame); return true;
    case Key::Home: showAt(0.0f); return true;
    case Key::End: showAt(duration()); return true;
    case Key::K: keyPlace(true, true, false); return true;
    case Key::C: through = !through; return true;
    case Key::Delete: removePicked(); return true;
    default: return false;
    }
}

// --- The strip of time --------------------------------------------------------------------------------------------------------------------

void CutsceneEditor::buildRows(Array<Row>& rows) const {
    const File& file = cutscene();
    const f32 end = duration();
    const auto row = [&](const Pick& pick, StringView label) -> Array<TimelineItem>& {
        Row& r = rows.emplace();
        r.pick = pick;
        r.label = label;
        return r.items;
    };
    rows.reserve(8 + file.actors.size() * 8);
    {
        Array<TimelineItem>& items = row({Track::Camera}, "Camera");
        for (u32 i = 0; i < file.shots.size(); ++i) {
            const File::Shot& s = file.shots[i];
            const f32 to = i + 1 < file.shots.size() ? file.shots[i + 1].start : max(end, s.start + 0.5f);
            items.push({s.start, max(to - s.start, 0.02f), file.actors[s.camera].name.view(), ui::Color::hex(i % 2 ? 0x3F9C6B : 0x4FB37F), false, false, s.glide, 0.0f});
        }
    }
    {
        Array<TimelineItem>& items = row({Track::Subtitles}, "Subtitles");
        for (const Cutscene::Subtitle& s : file.subtitles) items.push({s.start, max(s.end - s.start, 0.02f), s.text.view(), ui::Color::hex(0x8A6FD1)});
    }
    {
        Array<TimelineItem>& items = row({Track::Sounds}, "Sounds");
        for (u32 i = 0; i < file.sounds.size(); ++i) {
            const File::Sound& s = file.sounds[i];
            items.push({s.start, s.loop ? max(end - s.start, 0.1f) : lengthOfSound(i), platform::pathStem(s.sound), ui::Color::hex(0xD18A3F), false, false});
        }
    }
    {
        Array<TimelineItem>& items = row({Track::Events}, "Events");
        for (const File::Event& e : file.events) items.push({e.time, 0.0f, e.name.view(), ui::Color::hex(0xFFC457)});
    }
    for (u32 i = 0; i < file.actors.size(); ++i) {
        const File::Actor& a = file.actors[i];
        const bool open = m_pick.ofActor() && m_pick.actor == i;
        row({Track::Actor, i}, a.name);
        rows.back().dim = entityOf(i).isNull();
        const auto keys = [&](Track track, u32 property, const char* label, const File::Keys& from, u32 color) {
            if (from.empty() && !open) return;
            Array<TimelineItem>& items = row({track, i, property}, label);
            for (const File::Key& k : from.keys) items.push({k.time, 0.0f, {}, ui::Color::hex(color)});
        };
        keys(Track::Position, 0, "Position", a.position, 0x4F8CFF);
        keys(Track::Rotation, 0, "Rotation", a.rotation, 0x3FC7C7);
        keys(Track::Scale, 0, "Scale", a.scale, 0xB56BE0);
        if (!a.clips.empty() || open) {
            Array<TimelineItem>& items = row({Track::Clips, i}, "Animations");
            for (u32 c = 0; c < a.clips.size(); ++c) items.push({a.clips[c].start, lengthOf(i, c), platform::pathStem(a.clips[c].clip), ui::Color::hex(0x4F8CFF), false, true, a.clips[c].desc.fadeIn, a.clips[c].desc.fadeOut});
        }
        for (u32 p = 0; p < a.properties.size(); ++p) keys(Track::Property, p, String::format("%s %s", a.properties[p].component.cStr(), a.properties[p].member.cStr()).cStr(), a.properties[p].keys, 0xE0647A);
    }
}

void CutsceneEditor::moveItem(const TimelineAction& action) {
    const Pick p = m_pick;
    if (p.item == kNone) return;
    File next = cutscene();
    switch (p.track) {
    case Track::Camera:
        next.shots[p.item].start = action.start;
        m_pick.item = putInOrder(next.shots, p.item);
        break;
    case Track::Subtitles:
        next.subtitles[p.item].start = action.start;
        next.subtitles[p.item].end = action.start + action.length;
        m_pick.item = putInOrder(next.subtitles, p.item);
        break;
    case Track::Sounds:
        next.sounds[p.item].start = action.start;
        m_pick.item = putInOrder(next.sounds, p.item);
        break;
    case Track::Events:
        next.events[p.item].time = action.start;
        m_pick.item = putInOrder(next.events, p.item);
        break;
    case Track::Clips: {
        File::Clip& c = next.actors[p.actor].clips[p.item];
        if (abs(action.length - lengthOf(p.actor, p.item)) > 1e-4f) {
            // Cut at its start, the rest of it stays where it is.
            if (action.start != c.start) c.desc.from = max(c.desc.from + (action.start - c.start) * c.desc.speed, 0.0f);
            c.desc.length = action.length;
        }
        c.start = action.start;
        m_pick.item = putInOrder(next.actors[p.actor].clips, p.item);
        break;
    }
    case Track::Position:
    case Track::Rotation:
    case Track::Scale:
    case Track::Property: {
        File::Keys& keys = *keysOf(next, p);
        if (!freeAt(keys, p.item, action.start)) return;
        keys.keys[p.item].time = action.start;
        m_pick.item = putInOrder(keys.keys, p.item);
        break;
    }
    case Track::Actor:
    case Track::None: return;
    }
    change(next, "Move in time", kMerge + 0x1000 + action.drag);
}

void CutsceneEditor::windows(ui::Context& ui) {
    if (!ui.beginWindow("Timeline", {.size = {900, 260}})) return ui.endWindow();
    const f32 widths[] = {90, 110, 150, 80, 80, 190, 1};
    ui.row(widths);
    if (ui.button(playing ? "Pause" : "Play")) key(Key::Space, 0);
    ui.tooltip("Space");
    if (ui.button("To the start")) showAt(0.0f);
    ui.slider("Speed", speed, 0.05f, 2.0f);
    ui.checkbox("Again", again);
    if (ui.checkbox("Sound", sounds) && !sounds) stopSounds();
    ui.checkbox("Through the camera (C)", through);
    ui.tooltip("As it will be seen in the game");
    ui.label("A double click adds something. K: a key for the chosen actor", ui.style().textDim);
    ui.row(1);

    Array<Row> rows;
    buildRows(rows);
    Array<TimelineRow> shown;
    timeline.select(kNone, kNone);
    for (u32 i = 0; i < rows.size(); ++i) {
        const Row& r = rows[i];
        shown.push({r.label, r.items.span(), r.pick.track == Track::Actor, r.dim});
        if (r.pick.sameRow(m_pick)) timeline.select(i, m_pick.item);
    }
    timeline.names = 170.0f;
    const TimelineAction action = timeline.draw(ui, "timeline", shown.span(), duration());
    if (action.scrubbed) showAt(timeline.time);
    if (action.row < rows.size()) {
        const Pick at = rows[action.row].pick;
        if (action.kind == TimelineAction::Kind::Select) {
            m_pick = at;
            m_pick.item = action.item;
        }
        if (action.kind == TimelineAction::Kind::Move) moveItem(action);
        if (action.kind == TimelineAction::Kind::Add) add(at, action.start);
    }
    ui.endWindow();
}

// --- What the user sees ---------------------------------------------------------------------------------------------------------------------

void CutsceneEditor::overlay(ui::Context& ui, ui::DrawList& list) {
    const f32 unit = view.scale;
    const ui::TextStyle style{ui.fontFamily(), 13.0f * unit};
    const auto write = [&](Vec2 at, const ui::TextStyle& with, StringView text, ui::Color color) {
        list.text(at + Vec2{unit}, with, text, ui::Color::hex(0x000000, 180));
        list.text(at, with, text, color);
    };
    if (!through) {
        for (u32 i = 0; i < m_entities.size(); ++i) {
            Vec2 pixel;
            const ecs::Entity e = entityOf(i);
            if (e.isNull() || !view.project(placeOf(e).translation, pixel)) continue;
            const bool chosen = m_pick.ofActor() && m_pick.actor == i;
            list.circle(pixel, (chosen ? 5.0f : 4.0f) * unit, chosen ? ui.style().accent : ui::Color::hex(0xFFFFE0, 200));
            write(pixel + Vec2{9, -9} * unit, style, cutscene().actors[i].name, chosen ? ui.style().text : ui.style().textDim);
        }
        // The way of the chosen one
        if (const ecs::Entity e = m_pick.ofActor() ? entityOf(m_pick.actor) : ecs::Entity{}; !e.isNull()) {
            const File::Keys& way = cutscene().actors[m_pick.actor].position;
            const Transform from = m_stage.world().alive(m_player) ? placeOf(m_player) : Transform{};
            Vec2 last;
            bool hasLast = false;
            for (u32 k = 0; k < way.keys.size(); ++k) {
                const u32 steps = k == 0 ? 1 : 12;
                for (u32 s = 1; s <= steps; ++s) {
                    const f32 before = k == 0 ? way.keys[0].time : way.keys[k - 1].time;
                    const f32 at = before + (way.keys[k].time - before) * static_cast<f32>(s) / static_cast<f32>(steps);
                    Vec2 pixel;
                    const bool seen = view.project(from.transformPoint(way.at(at).xyz()), pixel);
                    if (seen && hasLast) list.line(last, pixel, ui.style().accent.faded(0.7f), 2.0f * unit);
                    if (seen && s == steps) list.circle(pixel, 3.0f * unit, ui.style().accent);
                    last = pixel;
                    hasLast = seen;
                }
            }
        }
        if (hasHandle()) m_gizmo.draw(list, view, m_mouse, tools->mode, pivot());
    }
    for (const Cutscene::Subtitle& s : cutscene().subtitles) {
        if (m_time < s.start || m_time >= s.end) continue;
        const ui::TextStyle large{ui.fontFamily(), 20.0f * unit};
        const String text = s.speaker.empty() ? s.text : String::format("%s: %s", s.speaker.cStr(), s.text.cStr());
        write({view.rect.center().x - ui::measureText(large, text).x * 0.5f, view.rect.max.y - 64.0f * unit}, large, text, ui::Color::hex(0xFFFFFF));
    }
    const Vec2 at{view.rect.min.x + 8.0f * unit, view.rect.max.y - 24.0f * unit};
    if (shownScene().empty()) write(at, style, "Choose the scene in which this happens", ui.style().text);
    else if (m_scene.state() == asset::AssetState::Failed) write(at, style, "The scene cannot be loaded. The console says why.", ui.style().error);
    else if (m_root.isNull()) write(at, style, "Loading...", ui.style().text);
    else write(at, style, String::format("%.2f s of %.2f s", static_cast<f64>(m_time), static_cast<f64>(duration())), ui.style().text);
}

static bool easeField(ui::Context& ui, Ease& ease) {
    const Span<const EnumValue> all = typeOf<Ease>().enumValues;
    bool changed = false;
    if (ui.beginCombo("How", typeOf<Ease>().enumName(static_cast<i64>(ease)))) {
        for (const EnumValue& v : all) {
            if (ui.selectable(v.name, v.value == static_cast<i64>(ease))) ease = static_cast<Ease>(v.value), changed = true;
        }
        ui.endCombo();
    }
    return changed;
}

static bool timeField(ui::Context& ui, StringView label, f32& seconds) { return ui.drag(label, seconds, 0.01f, 0.0f, 36000.0f, "%.3f s"); }

bool CutsceneEditor::actorField(ui::Context& ui, StringView label, u32& actor, StringView nobody, bool cameras) const {
    const File& file = cutscene();
    bool changed = false;
    if (ui.beginCombo(label, actor < file.actors.size() ? file.actors[actor].name.view() : nobody)) {
        if (!nobody.empty() && ui.selectable(nobody, actor == File::kNobody)) actor = File::kNobody, changed = true;
        for (u32 i = 0; i < file.actors.size(); ++i) {
            const ecs::Entity e = entityOf(i);
            if (cameras && !e.isNull() && !m_stage.world().has<CameraView>(e)) continue;
            ui.pushId(static_cast<u64>(i));
            if (ui.selectable(file.actors[i].name, i == actor)) actor = i, changed = true;
            ui.popId();
        }
        ui.endCombo();
    }
    return changed;
}

void CutsceneEditor::actorList(ui::Context& ui) {
    const File& file = cutscene();
    u32 lost = 0;
    for (u32 i = 0; i < file.actors.size(); ++i) {
        const bool there = !entityOf(i).isNull();
        lost += there ? 0 : 1;
        ui.pushId(static_cast<u64>(i));
        if (ui.selectable(there ? file.actors[i].name : String::format("%s (not in the scene)", file.actors[i].name.cStr()), m_pick.ofActor() && m_pick.actor == i)) m_pick = {Track::Actor, i};
        ui.popId();
    }
    if (ui.beginCombo("Add", "From the scene")) {
        for (const String& name : m_names) {
            if (file.find(name) != File::kNobody) continue;
            if (ui.selectable(name)) m_pick = {Track::Actor, addActor(name)};
        }
        ui.endCombo();
    }
    ui.tooltip("Entities with a name can act: they move, are animated, and change");
    if (lost > 0) ui.label("Some are not in the scene", ui.style().warning);
}

void CutsceneEditor::actorPanel(ui::Context& ui) {
    const u32 actor = m_pick.actor;
    ui.pushId(static_cast<u64>(actor));
    String name = cutscene().actors[actor].name;
    if (ui.textField("Name", name)) renameActor(actor, name);
    ui.tooltip("Of the entity in the scene. \"Hall/Lamp\" is Lamp below Hall");
    const ecs::Entity entity = entityOf(actor);
    ui.beginDisabled(entity.isNull());
    ui.row(2);
    if (ui.button("Key: place (K)")) keyPlace(true, true, false);
    if (ui.button("Key: size")) keyPlace(false, false, true);
    ui.row(1);
    if (!entity.isNull() && m_stage.world().has<CameraView>(entity)) {
        if (ui.button("Look from here")) keyFromView();
        ui.tooltip("Puts this camera where one sees the scene from now");
    }
    if (ui.beginCombo("Change over time", "Choose")) {
        Array<Member> members;
        membersOf(entity, members);
        for (const Member& m : members) {
            if (ui.selectable(String::format("%s: %s", m.component.cStr(), m.member.cStr()))) addProperty(actor, m.component, m.member);
        }
        ui.endCombo();
    }
    ui.endDisabled();
    if (ui.button("Animation here")) add({Track::Clips, actor}, m_time);
    if (ui.button("Remove the actor")) removeActor(actor);
    ui.popId();
}

void CutsceneEditor::keyPanel(ui::Context& ui) {
    File next = cutscene();
    File::Keys* const keys = keysOf(next, m_pick);
    if (!keys) return;
    u32 parts = 3;
    bool color = false, flag = false;
    if (m_pick.track == Track::Property) {
        const File::Property& p = next.actors[m_pick.actor].properties[m_pick.property];
        parts = p.parts;
        Array<Member> members;
        membersOf(entityOf(m_pick.actor), members);
        for (const Member& m : members) {
            if (m.component == p.component && m.member == p.member) color = m.color, flag = m.flag;
        }
        ui.value("Changes", String::format("%s: %s", p.component.cStr(), p.member.cStr()));
    }
    if (m_pick.item >= keys->keys.size()) {
        if (ui.button("Key here")) add(m_pick, m_time);
        if (m_pick.track == Track::Property && ui.button("Remove")) removePicked();
        return;
    }
    File::Key& key = keys->keys[m_pick.item];
    bool edited = false;
    f32 time = key.time;
    if (timeField(ui, "At", time) && freeAt(*keys, m_pick.item, time)) key.time = time, edited = true;
    if (color) {
        LinearColor shown{key.value.x, key.value.y, key.value.z, 1};
        if (ui.colorEdit("Value", shown)) key.value = {shown.r, shown.g, shown.b, 0}, edited = true;
    } else if (flag) {
        bool on = key.value.x >= 0.5f;
        if (ui.checkbox("Value", on)) key.value.x = on ? 1.0f : 0.0f, edited = true;
    } else if (parts == 1) {
        edited |= ui.drag("Value", key.value.x, max(abs(key.value.x) * 0.01f, 0.01f));
    } else if (parts == 2) {
        Vec2 v{key.value.x, key.value.y};
        if (ui.drag("Value", v)) key.value.x = v.x, key.value.y = v.y, edited = true;
    } else if (parts == 3) {
        Vec3 v = key.value.xyz();
        if (ui.drag("Value", v, m_pick.track == Track::Rotation ? 0.5f : 0.01f)) key.value = Vec4(v, 0.0f), edited = true;
    } else {
        edited |= ui.drag("Value", key.value);
    }
    if (m_pick.item > 0) {
        edited |= easeField(ui, key.ease);
        ui.tooltip("How it gets there from the key before");
    }
    if (edited) {
        m_pick.item = putInOrder(keys->keys, m_pick.item);
        change(next, "Key", kMerge + 0x30);
    }
    ui.row(2);
    if (ui.button("Show this moment")) showAt(cutscene().actors.size() > m_pick.actor && keysOf(m_pick)->keys.size() > m_pick.item ? keysOf(m_pick)->keys[m_pick.item].time : m_time);
    if (ui.button("Remove")) removePicked();
    ui.row(1);
}

void CutsceneEditor::itemPanel(ui::Context& ui) {
    File next = cutscene();
    const u32 i = m_pick.item;
    if (i == kNone) {
        if (ui.button("Add one here")) add(m_pick, m_time);
        return;
    }
    bool edited = false;
    switch (m_pick.track) {
    case Track::Camera: {
        File::Shot& s = next.shots[i];
        edited |= actorField(ui, "Camera", s.camera, {}, true);
        edited |= timeField(ui, "From", s.start);
        edited |= timeField(ui, "Glides for", s.glide);
        ui.tooltip("From the shot before to this one. 0: a cut");
        if (s.glide > 0.0f) edited |= easeField(ui, s.ease);
        edited |= actorField(ui, "Looks at", s.aim, "As the camera is turned", false);
        if (s.aim != File::kNobody) edited |= ui.drag("At its", s.aimOffset);
        ui.tooltip("In meters from its origin: [0, 1.6, 0] is the face of a person");
        m_pick.item = putInOrder(next.shots, i);
        break;
    }
    case Track::Subtitles: {
        Cutscene::Subtitle& s = next.subtitles[i];
        edited |= ui.textField("Speaker", s.speaker);
        edited |= ui.textField("Text", s.text);
        ui.tooltip("\"#intro.guard\" is a text of the languages");
        if (timeField(ui, "From", s.start)) s.end = max(s.end, s.start), edited = true;
        if (timeField(ui, "To", s.end)) s.end = max(s.end, s.start), edited = true;
        m_pick.item = putInOrder(next.subtitles, i);
        break;
    }
    case Track::Sounds: {
        File::Sound& s = next.sounds[i];
        const String before = s.sound;
        if (pickFile(ui, "Sound", s.sound, endingsOf("nt::audio::Sound"))) {
            if (s.sound.empty()) s.sound = before;
            edited = true;
        }
        edited |= timeField(ui, "At", s.start);
        edited |= actorField(ui, "Comes from", s.actor, "Everywhere", false);
        edited |= ui.slider("Volume", s.volume, 0.0f, 2.0f);
        edited |= ui.checkbox("Goes on until the end", s.loop);
        m_pick.item = putInOrder(next.sounds, i);
        break;
    }
    case Track::Events: {
        File::Event& e = next.events[i];
        String name = e.name;
        if (ui.textField("Name", name) && !name.empty()) e.name = name, edited = true;
        ui.tooltip("The game gets it as a CutsceneEvent, scripts too");
        edited |= ui.drag("Value", e.value);
        edited |= timeField(ui, "At", e.time);
        edited |= ui.checkbox("Also when it is skipped", e.always);
        ui.tooltip("For what has to have happened afterwards: the bridge is gone");
        m_pick.item = putInOrder(next.events, i);
        break;
    }
    case Track::Clips: {
        File::Clip& c = next.actors[m_pick.actor].clips[i];
        const String before = c.clip;
        if (pickFile(ui, "Animation", c.clip, ".clip")) {
            if (c.clip.empty()) c.clip = before;
            edited = true;
        }
        edited |= timeField(ui, "At", c.start);
        edited |= timeField(ui, "Length", c.desc.length);
        ui.tooltip("0: until its end");
        edited |= timeField(ui, "Begins at its", c.desc.from);
        edited |= ui.drag("Speed", c.desc.speed, 0.01f, 0.05f, 10.0f);
        edited |= timeField(ui, "Fades in for", c.desc.fadeIn);
        edited |= timeField(ui, "Fades out for", c.desc.fadeOut);
        m_pick.item = putInOrder(next.actors[m_pick.actor].clips, i);
        break;
    }
    case Track::Actor:
    case Track::Position:
    case Track::Rotation:
    case Track::Scale:
    case Track::Property:
    case Track::None: return;
    }
    if (edited) change(next, "Cutscene", kMerge + 0x40);
    if (ui.button("Remove")) removePicked();
}

void CutsceneEditor::panel(ui::Context& ui) {
    if (ui.section("Cutscene")) {
        File next = cutscene();
        bool edited = false;
        String scene = next.editScene.empty() ? String() : String("@") + next.editScene;
        if (pickFile(ui, "Scene", scene, ".scene")) next.editScene = scene.empty() ? String() : assetOf(scene), edited = true;
        ui.tooltip("Where it happens. Without one, it is the scene that is open");
        edited |= timeField(ui, "At least", next.minDuration);
        ui.tooltip("How long it lasts when nothing else is in it");
        edited |= timeField(ui, "Glides back for", next.returnGlide);
        ui.tooltip("The camera returns to where the game had it, in the last seconds");
        if (edited) change(next, "Cutscene", kMerge + 0x50);
    }
    if (ui.section("Actors")) actorList(ui);
    if (m_pick.ofActor() && m_pick.actor < cutscene().actors.size() && ui.section("Actor")) actorPanel(ui);
    if (m_pick.track == Track::None || m_pick.track == Track::Actor) return;
    static constexpr StringView kTitles[] = {"Shot", "Subtitle", "Sound", "Event", "", "Position", "Rotation", "Scale", "Animation", "Property", ""};
    if (!ui.section(kTitles[static_cast<u32>(m_pick.track)])) return;
    if (keysOf(m_pick)) keyPanel(ui);
    else itemPanel(ui);
}

} // namespace nt::editor
