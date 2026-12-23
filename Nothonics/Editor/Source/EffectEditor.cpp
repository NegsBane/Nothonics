#include <Nothonics/Editor/Curves.h>
#include <Nothonics/Editor/EffectEditor.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::editor {

using namespace render;
using platform::Key;
using Emitter = EffectFile::Emitter;

static constexpr u64 kMerge = 0x4566666500000000ull;
static constexpr f32 kLongestReplay = 10.0f; // seconds that are computed anew after a change
static constexpr StringView kPictures = ".png .jpg .jpeg .tga .bmp .dds .ktx2";

// --- Effects to begin with ---------------------------------------------------------------------------------------------------------

namespace {

Emitter& add(EffectFile& effect, const char* name) {
    Emitter& e = effect.emitters.emplace();
    e.name = name;
    return e;
}

void makeSmokeIn(EffectFile& effect, f32 delay, f32 rate) {
    EffectEmitter& e = add(effect, "Smoke").values;
    e.delay = delay;
    e.duration = 2.0f;
    e.rate = rate;
    e.extent = {0.15f, 0.1f, 0.15f};
    e.offset = {0, 0.6f, 0};
    e.spread = 0.25f;
    e.lifetime = {2.5f, 4.0f};
    e.speed = {0.6f, 1.1f};
    e.spin = {-0.5f, 0.5f};
    e.size.set({{0.0f, 0.25f}, {1.0f, 1.3f}});
    e.color.set({{0.0f, {0.12f, 0.12f, 0.12f, 0}}, {0.2f, {0.14f, 0.14f, 0.14f, 0.35f}}, {1.0f, {0.25f, 0.25f, 0.25f, 0}}});
    e.gravity = {0, 0.35f, 0};
    e.turbulence = 0.6f;
    e.additive = false;
    e.lit = true;
}

void makeFire(EffectFile& effect) {
    effect.loops = true;
    EffectEmitter& flames = add(effect, "Flames").values;
    flames.draw = EffectDraw::Flames;
    flames.additive = false;
    flames.attached = true;
    flames.duration = 2.0f;
    flames.rate = 4.0f;
    flames.extent = {0.15f, 0, 0};
    flames.lifetime = {0.9f, 1.7f};
    flames.speed = 0.0f;
    flames.scale = {0.7f, 1.1f};
    flames.size = 0.9f;
    flames.color.set({{0.0f, {1, 0.24f, 0.002f, 0}}, {0.25f, {1, 0.24f, 0.002f, 1}}, {0.6f, {1, 0.24f, 0.002f, 1}}, {1.0f, {1, 0.24f, 0.002f, 0}}});
    flames.intensity = 9000.0f;
    flames.gravity = {};
    flames.softness = 0.06f;
    EffectEmitter& embers = add(effect, "Embers").values;
    embers.duration = 2.0f;
    embers.rate = 8.0f;
    embers.extent = {0.2f, 0.1f, 0.2f};
    embers.lifetime = {1.0f, 2.2f};
    embers.speed = {1.0f, 2.0f};
    embers.size.set({{0.0f, 0.018f}, {1.0f, 0.0f}});
    embers.color.set({{0.0f, {1, 0.6f, 0.2f, 1}}, {1.0f, {1, 0.15f, 0, 1}}});
    embers.intensity = 40000.0f;
    embers.gravity = {0, 0.6f, 0};
    embers.turbulence = 4.0f;
    embers.turbulenceScale = 0.6f;
    makeSmokeIn(effect, 0.0f, 7.0f);
}

void makeSmoke(EffectFile& effect) {
    effect.loops = true;
    makeSmokeIn(effect, 0.0f, 14.0f);
    effect.emitters[0].values.offset = {};
}

void makeExplosion(EffectFile& effect) {
    EffectEmitter& flash = add(effect, "Flash").values;
    flash.bursts.push({0.0f, 1});
    flash.speed = 0.0f;
    flash.lifetime = 0.15f;
    flash.offset = {0, 0.4f, 0};
    flash.size.set({{0.0f, 1.0f}, {0.3f, 4.0f}, {1.0f, 5.0f}});
    flash.color.set({{0.0f, {1, 0.85f, 0.6f, 1}}, {1.0f, {1, 0.4f, 0.1f, 0}}});
    flash.intensity = 60000.0f;
    flash.gravity = {};
    EffectEmitter& fire = add(effect, "Fireball").values;
    fire.bursts.push({0.0f, 40});
    fire.shape = EffectShape::Sphere;
    fire.extent = {0.3f, 0.3f, 0.3f};
    fire.offset = {0, 0.5f, 0};
    fire.lifetime = {0.4f, 0.9f};
    fire.speed = {2.0f, 6.0f};
    fire.spin = {-2.0f, 2.0f};
    fire.size.set({{0.0f, 0.4f}, {0.4f, 1.1f}, {1.0f, 1.3f}});
    fire.color.set({{0.0f, {1, 0.6f, 0.2f, 0.9f}}, {0.4f, {1, 0.25f, 0.04f, 0.6f}}, {1.0f, {0.3f, 0.03f, 0, 0}}});
    fire.intensity = 15000.0f;
    fire.gravity = {0, 1.5f, 0};
    fire.drag = 4.0f;
    EffectEmitter& sparks = add(effect, "Sparks").values;
    sparks.bursts.push({0.0f, 60});
    sparks.spread = 1.3f;
    sparks.offset = {0, 0.3f, 0};
    sparks.lifetime = {0.8f, 1.8f};
    sparks.speed = {5.0f, 13.0f};
    sparks.size = 0.03f;
    sparks.color.set({{0.0f, {1, 0.75f, 0.4f, 1}}, {1.0f, {1, 0.15f, 0.02f, 0}}});
    sparks.intensity = 50000.0f;
    sparks.drag = 0.8f;
    sparks.collision = EffectCollision::World;
    sparks.draw = EffectDraw::Streaks;
    sparks.stretch = 0.04f;
    makeSmokeIn(effect, 0.1f, 0.0f);
    EffectEmitter& smoke = effect.emitters.back().values;
    smoke.bursts.push({0.0f, 25});
    smoke.shape = EffectShape::Sphere;
    smoke.extent = {0.5f, 0.5f, 0.5f};
    smoke.speed = {1.0f, 3.0f};
    smoke.drag = 1.8f;
    smoke.size.set({{0.0f, 0.8f}, {1.0f, 2.6f}});
}

void makeSparks(EffectFile& effect) {
    effect.loops = true;
    EffectEmitter& e = add(effect, "Sparks").values;
    e.duration = 1.0f;
    e.rate = 90.0f;
    e.offset = {0, 1, 0};
    e.extent = {0.01f, 0.01f, 0.01f};
    e.spread = 0.7f;
    e.lifetime = {0.5f, 1.2f};
    e.speed = {2.0f, 5.0f};
    e.size = 0.012f;
    e.color.set({{0.0f, {1, 0.85f, 0.6f, 1}}, {0.5f, {1, 0.5f, 0.15f, 1}}, {1.0f, {1, 0.1f, 0, 0}}});
    e.intensity = 60000.0f;
    e.collision = EffectCollision::World;
    e.bounce = 0.5f;
    e.draw = EffectDraw::Streaks;
    e.stretch = 0.03f;
}

void makeMagic(EffectFile& effect) {
    effect.loops = true;
    EffectEmitter& ring = add(effect, "Ring").values;
    ring.duration = 2.0f;
    ring.rate = 60.0f;
    ring.shape = EffectShape::Ring;
    ring.extent = {0.8f, 0, 0};
    ring.lifetime = {0.8f, 1.6f};
    ring.speed = {-0.25f, 0.0f};
    ring.size.set({{0.0f, 0.0f}, {0.2f, 0.07f}, {1.0f, 0.0f}});
    ring.color.set({{0.0f, {0.3f, 0.5f, 1, 1}}, {1.0f, {0.8f, 0.2f, 1, 0}}});
    ring.intensity = 20000.0f;
    ring.gravity = {0, 1.2f, 0};
    ring.attached = true;
    EffectEmitter& wisps = add(effect, "Wisps").values;
    wisps.duration = 2.0f;
    wisps.rate = 5.0f;
    wisps.shape = EffectShape::Ring;
    wisps.extent = {0.6f, 0, 0};
    wisps.lifetime = {1.2f, 2.0f};
    wisps.speed = {-0.5f, 0.5f};
    wisps.size = 0.05f;
    wisps.color.set({{0.0f, {0.4f, 0.8f, 1, 0.8f}}, {1.0f, {0.5f, 0.2f, 1, 0}}});
    wisps.intensity = 15000.0f;
    wisps.gravity = {0, 0.8f, 0};
    wisps.turbulence = 6.0f;
    wisps.turbulenceScale = 0.8f;
    wisps.draw = EffectDraw::Trails;
    wisps.trailTime = 0.5f;
}

void makeFountain(EffectFile& effect) {
    effect.loops = true;
    EffectEmitter& water = add(effect, "Water").values;
    water.duration = 2.0f;
    water.rate = 150.0f;
    water.capacity = 400;
    water.spread = 0.18f;
    water.lifetime = 2.0f;
    water.speed = {5.0f, 6.0f};
    water.size.set({{0.0f, 0.03f}, {1.0f, 0.07f}});
    water.color.set({{0.0f, {0.75f, 0.85f, 0.95f, 0.7f}}, {1.0f, {0.75f, 0.85f, 0.95f, 0.3f}}});
    water.collision = EffectCollision::World;
    water.dieOnHit = true;
    water.draw = EffectDraw::Streaks;
    water.stretch = 0.03f;
    water.additive = false;
    water.lit = true;
    water.sub.push({SubEmitter::When::Hit, 1, 2, 0.1f});
    EffectEmitter& drops = add(effect, "Splashes").values;
    drops.capacity = 600;
    drops.spread = 1.1f;
    drops.lifetime = {0.2f, 0.4f};
    drops.speed = {0.5f, 1.4f};
    drops.size.set({{0.0f, 0.03f}, {1.0f, 0.05f}});
    drops.color.set({{0.0f, {0.8f, 0.88f, 0.95f, 0.6f}}, {1.0f, {0.8f, 0.88f, 0.95f, 0}}});
    drops.additive = false;
    drops.lit = true;
}

void makeFireworks(EffectFile& effect) {
    effect.loops = true;
    EffectEmitter& rockets = add(effect, "Rockets").values;
    rockets.duration = 3.0f;
    rockets.rate = 1.2f;
    rockets.spread = 0.12f;
    rockets.lifetime = {1.0f, 1.3f};
    rockets.speed = {13.0f, 16.0f};
    rockets.size = 0.05f;
    rockets.color = LinearColor{1, 0.7f, 0.35f, 1};
    rockets.intensity = 40000.0f;
    rockets.draw = EffectDraw::Trails;
    rockets.trailTime = 0.35f;
    rockets.sub.push({SubEmitter::When::Death, 1, 90, 0.1f});
    EffectEmitter& stars = add(effect, "Stars").values;
    stars.capacity = 1000;
    stars.shape = EffectShape::Sphere;
    stars.lifetime = {1.0f, 1.8f};
    stars.speed = {4.0f, 6.0f};
    stars.size.set({{0.0f, 0.09f}, {0.7f, 0.07f}, {1.0f, 0.0f}});
    stars.color.set({{0.0f, {1, 0.9f, 0.7f, 1}}, {0.2f, {0.2f, 0.7f, 1, 1}}, {1.0f, {0.7f, 0.1f, 1, 0}}});
    stars.intensity = 50000.0f;
    stars.gravity = {0, -2.5f, 0};
    stars.drag = 1.2f;
}

constexpr EffectTemplate kTemplates[] = {{"Fire", &makeFire},   {"Smoke", &makeSmoke},       {"Explosion", &makeExplosion}, {"Sparks", &makeSparks},
                                         {"Magic", &makeMagic}, {"Fountain", &makeFountain}, {"Fireworks", &makeFireworks}};

constexpr ui::Color kColors[] = {ui::Color::hex(0x4F8CFF), ui::Color::hex(0xE8804C), ui::Color::hex(0x57B87B), ui::Color::hex(0xB579E0), ui::Color::hex(0xD9B23C), ui::Color::hex(0x4DB6C4)};

} // namespace

Span<const EffectTemplate> effectTemplates() { return kTemplates; }

String newEffect() {
    EffectFile effect;
    makeFire(effect);
    String text;
    writeEffectFile(effect, text);
    return text;
}

// --- The file ----------------------------------------------------------------------------------------------------------------------

EffectEditor::~EffectEditor() = default;
void EffectEditor::dispose() { deleteObject(heapAllocator(), this); }

bool EffectEditor::read(Span<const u8> file, String* error) {
    State state;
    if (!readEffectFile(file, state, error)) return false;
    m_history.reset(move(state));
    m_selected = min(m_selected, max(effect().emitters.size(), 1u) - 1);
    ++m_version;
    timeline.show(length());
    return true;
}

bool EffectEditor::write(Array<u8>& file, String*) {
    String text;
    writeEffectFile(effect(), text);
    file.resize(text.size());
    __builtin_memcpy(file.data(), text.data(), text.size());
    return true;
}

void EffectEditor::change(const EffectFile& next, StringView label, u64 merge) {
    m_history.push(State(next), label, merge);
    m_selected = min(m_selected, max(effect().emitters.size(), 1u) - 1);
    ++m_version;
}

void EffectEditor::undo() {
    if (!m_history.undo()) return;
    m_selected = min(m_selected, max(effect().emitters.size(), 1u) - 1);
    ++m_version;
}

void EffectEditor::redo() {
    if (!m_history.redo()) return;
    m_selected = min(m_selected, max(effect().emitters.size(), 1u) - 1);
    ++m_version;
}

void EffectEditor::select(u32 emitter) {
    if (emitter >= effect().emitters.size() || emitter == m_selected) return;
    m_selected = emitter;
    m_sizeKey = m_colorKey = m_dragKey = 0;
    m_history.seal();
}

void EffectEditor::addEmitter(bool copy) {
    if (effect().emitters.size() >= kMostEmitters) return m_work.say(String::format("An effect can have %u emitters", kMostEmitters));
    EffectFile next = effect();
    Emitter made;
    if (copy && m_selected < next.emitters.size()) {
        made = next.emitters[m_selected];
    } else {
        made.values.rate = 20.0f;
        made.values.intensity = 5000.0f;
    }
    // Others are started by name.
    const String base = copy && !made.name.empty() ? made.name : String("Emitter");
    made.name = base;
    for (u32 i = 2; next.find(made.name) < next.emitters.size(); ++i) made.name = String::format("%s %u", base.cStr(), i);
    next.emitters.push(move(made));
    change(next, copy ? "Copy an emitter" : "New emitter");
    select(effect().emitters.size() - 1);
}

void EffectEditor::removeEmitter() {
    if (m_selected >= effect().emitters.size()) return;
    EffectFile next = effect();
    next.emitters.removeAt(m_selected);
    for (Emitter& e : next.emitters) {
        FixedArray<SubEmitter, 4> kept;
        for (SubEmitter sub : e.values.sub) {
            if (sub.emitter == m_selected) continue;
            if (sub.emitter > m_selected) --sub.emitter;
            kept.push(sub);
        }
        e.values.sub = move(kept);
    }
    change(next, "Remove an emitter");
}

f32 EffectEditor::total() const {
    f32 total = 0.0f;
    for (const Emitter& emitter : effect().emitters) {
        const EffectEmitter& e = emitter.values;
        f32 last = e.rate > 0.0f ? e.duration : 0.0f;
        for (const EffectBurst& burst : e.bursts) last = max(last, burst.time);
        total = max(total, e.delay + last);
    }
    return total;
}

f32 EffectEditor::length() const {
    if (effect().loops) return max(total(), 0.1f);
    f32 longest = 0.0f;
    for (const Emitter& emitter : effect().emitters) longest = max(longest, max(emitter.values.lifetime.low, emitter.values.lifetime.high));
    return max(total() + longest, 0.1f);
}

// --- On the stage ------------------------------------------------------------------------------------------------------------------

Aabb EffectEditor::bounds() const { return {{-1.0f, 0, -1.0f}, {1.0f, 2.0f, 1.0f}}; }

void EffectEditor::placeSun() {
    constexpr f32 heights[] = {-0.75f, -0.02f, 0.4f};
    m_stage.turnSun(-0.35f, heights[static_cast<u32>(light)]);
}

void EffectEditor::show() {
    runtime::Primitive floor;
    floor.size = {30, 0.2f, 30};
    runtime::Collider ground;
    ground.shape = physics::Shape::makeBox({15, 0.1f, 15});
    m_floor = m_stage.world().create(ecs::LocalTransform{Transform::fromTranslation({0, -0.1f, 0})}, floor, ground);
    if (!m_stage.headless()) {
        MaterialDesc dark; // on which one sees what glows
        dark.baseColor = {0.05f, 0.05f, 0.055f, 1};
        dark.roughness = 0.9f;
        m_floorMaterial = m_stage.engine().scene().addMaterial(dark);
    }
    m_seenVersion = 0;
    m_time = m_over = 0.0f;
    placeSun();
}

void EffectEditor::hide() {
    if (!m_stage.headless()) m_stage.engine().effects().remove(m_id);
    m_id = kInvalidEffect;
    m_data = {};
    if (m_stage.world().alive(m_floor)) m_stage.world().destroy(m_floor);
    m_floor = {};
    m_stage.engine().setPaused(false);
    m_stage.update(0.0); // which lets go of the material
    if (m_floorMaterial != kInvalidId) m_stage.engine().scene().removeMaterial(m_floorMaterial);
    m_floorMaterial = kInvalidId;
    m_stage.engine().setTimeScale(1.0);
    m_stage.turnSun(-0.35f, -0.75f);
}

void EffectEditor::loadAssets() {
    asset::AssetManager& assets = m_stage.engine().assets();
    m_data.file = effect();
    m_data.emitters.resize(effect().emitters.size());
    const auto fit = [&]<typename T>(asset::AssetHandle<T>& handle, const String& reference) {
        const String file = reference.empty() ? String() : assetOf(reference);
        if (handle.path() == file.view()) return;
        if (file.empty()) handle = {};
        else handle = assets.load<T>(file.view());
    };
    for (u32 i = 0; i < effect().emitters.size(); ++i) {
        fit(m_data.emitters[i].texture, effect().emitters[i].texture);
        fit(m_data.emitters[i].mesh, effect().emitters[i].mesh);
        fit(m_data.emitters[i].material, effect().emitters[i].material);
    }
}

Mat4 EffectEditor::placeAt(f32 seconds) const {
    if (!moves) return Mat4::identity();
    const f32 angle = seconds * 1.5f;
    return Mat4::translation({cos(angle) * 1.5f - 1.5f, 1.0f, sin(angle) * 1.5f});
}

// The same random numbers each time: one sees what the change did, and nothing else.
void EffectEditor::replay(f32 seconds) {
    ParticleEffects& effects = m_stage.engine().effects();
    effects.remove(m_id);
    m_time = 0.0f;
    m_over = 0.0f;
    m_id = effects.play(m_data.desc, placeAt(0.0f), 1);
    const u32 steps = static_cast<u32>(seconds * 60.0f + 0.5f);
    const f32 step = steps > 0 ? seconds / static_cast<f32>(steps) : 0.0f;
    for (u32 i = 0; i < steps; ++i) {
        m_time += step;
        effects.move(m_id, placeAt(m_time));
        effects.update(step);
    }
}

void EffectEditor::update(f64 deltaSeconds) {
    if (m_stage.headless()) return;
    runtime::Engine& engine = m_stage.engine();
    if (const auto* drawn = m_stage.world().get<runtime::MeshRenderer>(m_floor); drawn && (drawn->materials.empty() || drawn->materials[0] != m_floorMaterial)) {
        Array<MaterialId>& materials = m_stage.world().getMut<runtime::MeshRenderer>(m_floor)->materials;
        materials.clear();
        materials.push(m_floorMaterial);
    }
    if (m_seenVersion != m_version) loadAssets();
    u64 seen = 1;
    const auto look = [&](const auto& handle) { seen = seen * 31 + handle.version() * 2 + (handle.get() ? 1 : 0); };
    for (const runtime::EffectData::Emitter& e : m_data.emitters) look(e.texture), look(e.mesh), look(e.material);
    const u32 looks = (alone ? 1u + m_selected * 4 : 0u) + (moves ? 2u : 0u);
    if (m_seenVersion != m_version || m_seenAssets != seen || m_seenLooks != looks) {
        m_seenVersion = m_version;
        m_seenAssets = seen;
        m_seenLooks = looks;
        runtime::completeEffect(m_data);
        for (u32 i = 0; alone && i < m_data.desc.emitters.size(); ++i) {
            if (i != m_selected) m_data.desc.emitters[i].draw = EffectDraw::None;
        }
        // Rounds that are long over make no difference.
        const f32 round = max(total(), 1e-3f);
        if (effect().loops && m_time > kLongestReplay) m_time -= floor((m_time - kLongestReplay) / round + 1.0f) * round;
        replay(clamp(m_time, 0.0f, max(kLongestReplay, length())));
    }
    engine.setPaused(!playing);
    engine.setTimeScale(static_cast<f64>(speed));
    ParticleEffects& effects = engine.effects();
    if (playing) {
        const f32 step = static_cast<f32>(deltaSeconds) * speed;
        m_time += step;
        if (effects.alive(m_id)) {
            effects.move(m_id, placeAt(m_time));
        } else {
            m_over += static_cast<f32>(deltaSeconds);
            if (again && m_over > 0.4f) replay(0.0f);
        }
    }
    const f32 all = length();
    timeline.time = effect().loops ? m_time - floor(m_time / all) * all : min(m_time, all);
    if (shape && !moves) drawShape();
}

void EffectEditor::showAt(f32 seconds) {
    playing = false;
    if (m_stage.headless()) return;
    m_time = clamp(seconds, 0.0f, length());
    timeline.time = m_time;
    if (m_seenVersion == m_version) replay(m_time);
}

u32 EffectEditor::particleCount() const { return m_stage.headless() ? 0 : m_stage.engine().effects().particleCount(); }

// Where the particles of the selected emitter begin, and where they go
void EffectEditor::drawShape() {
    if (m_selected >= effect().emitters.size()) return;
    const EffectEmitter& e = effect().emitters[m_selected].values;
    DebugDraw& lines = m_stage.engine().debugDraw();
    const LinearColor color{1, 0.6f, 0.1f, 1};
    const Vec3 at = e.offset;
    switch (e.shape) {
    case EffectShape::Sphere: lines.sphere(at, max(e.extent.x, 0.01f), color, 24, 0.0f, false); break;
    case EffectShape::Ring: lines.circle(at, {0, 1, 0}, max(e.extent.x, 0.01f), color, 32, 0.0f, false); break;
    case EffectShape::Box:
        lines.box(Aabb{at - e.extent, at + e.extent}, color, 0.0f, false);
        lines.arrow(at, at + Vec3{0, 0.4f, 0}, color, 0.08f, 0.0f, false);
        break;
    case EffectShape::Cone: {
        const f32 spread = min(e.spread, kPi), high = cos(spread) * 0.5f, wide = sin(spread) * 0.5f;
        lines.circle(at, {0, 1, 0}, max(e.extent.x, 0.01f), color, 32, 0.0f, false);
        lines.circle(at + Vec3{0, high, 0}, {0, 1, 0}, e.extent.x + wide, color, 32, 0.0f, false);
        for (u32 i = 0; i < 4; ++i) {
            const f32 angle = static_cast<f32>(i) * kPi * 0.5f;
            const Vec3 out{cos(angle), 0, sin(angle)};
            lines.line(at + out * e.extent.x, at + out * (e.extent.x + wide) + Vec3{0, high, 0}, color, 0.0f, false);
        }
        break;
    }
    default: break;
    }
}

// --- The mouse and the keyboard ---------------------------------------------------------------------------------------------------------

bool EffectEditor::press(Vec2 mouse, u8) {
    m_mouse = mouse;
    if (m_selected < effect().emitters.size() && shape && !moves && tools && tools->mode == GizmoMode::Move) {
        m_offset = effect().emitters[m_selected].values.offset;
        m_history.seal();
        m_gizmo.begin(view, mouse, GizmoMode::Move, Transform::fromTranslation(m_offset));
    }
    return true;
}

void EffectEditor::drag(Vec2 mouse, u8) {
    const Vec2 step = mouse - m_mouse;
    m_mouse = mouse;
    if (!m_gizmo.held()) return view.orbit(step);
    EffectFile next = effect();
    next.emitters[m_selected].values.offset = m_offset + m_gizmo.drag(mouse, tools->snap).move;
    change(next, "Move an emitter", kMerge + 0x10);
}

void EffectEditor::release(Vec2, u8) {
    m_gizmo.end();
    m_history.seal();
}

void EffectEditor::cancel() {
    if (m_gizmo.held()) {
        EffectFile next = effect();
        next.emitters[m_selected].values.offset = m_offset;
        change(next, "Move an emitter", kMerge + 0x10);
    }
    m_gizmo.end();
}

bool EffectEditor::key(Key key, u8 modifiers) {
    if (modifiers == platform::kModifierControl && key == Key::D) return addEmitter(true), true;
    if (modifiers & (platform::kModifierControl | platform::kModifierAlt)) return false;
    switch (key) {
    case Key::Space: playing = !playing; return true;
    case Key::Home:
        m_time = 0.0f;
        if (!m_stage.headless() && m_seenVersion == m_version) replay(0.0f);
        return true;
    case Key::Left: showAt(timeline.time - 1.0f / 30.0f); return true;
    case Key::Right: showAt(timeline.time + 1.0f / 30.0f); return true;
    case Key::Delete: {
        // A burst, if one is chosen; else the emitter
        if (timeline.row == m_selected && timeline.item != Timeline::kNone && m_selected < effect().emitters.size()) {
            const EffectEmitter& e = effect().emitters[m_selected].values;
            const u32 first = e.rate > 0.0f ? 1 : 0;
            if (timeline.item >= first && timeline.item - first < e.bursts.size()) {
                EffectFile next = effect();
                FixedArray<EffectBurst, 8> kept;
                for (u32 i = 0; i < e.bursts.size(); ++i) {
                    if (i != timeline.item - first) kept.push(e.bursts[i]);
                }
                next.emitters[m_selected].values.bursts = move(kept);
                change(next, "Remove a burst");
                timeline.item = Timeline::kNone;
                return true;
            }
        }
        removeEmitter();
        return true;
    }
    default: return false;
    }
}

// --- What the user sees ---------------------------------------------------------------------------------------------------------------------

void EffectEditor::overlay(ui::Context& ui, ui::DrawList& list) {
    const ui::TextStyle style{ui.fontFamily(), 13.0f * view.scale};
    const Vec2 at{view.rect.min.x + 8.0f * view.scale, view.rect.max.y - 24.0f * view.scale};
    const String text = effect().emitters.empty() ? String("An effect needs an emitter: \"New\" in the inspector") : String::format("%.2f s    %u particles", static_cast<f64>(timeline.time), particleCount());
    list.text(at + Vec2{view.scale}, style, text, ui::Color::hex(0x000000, 160));
    list.text(at, style, text, ui.style().text);
    if (m_selected < effect().emitters.size() && shape && !moves && tools && tools->mode == GizmoMode::Move) {
        m_gizmo.draw(list, view, m_mouse, GizmoMode::Move, Transform::fromTranslation(effect().emitters[m_selected].values.offset));
    }
}

static void sortBursts(EffectEmitter& e, u32& kept) {
    for (; kept > 0 && e.bursts[kept - 1].time > e.bursts[kept].time; --kept) swap(e.bursts[kept], e.bursts[kept - 1]);
    for (; kept + 1 < e.bursts.size() && e.bursts[kept + 1].time < e.bursts[kept].time; ++kept) swap(e.bursts[kept], e.bursts[kept + 1]);
}

void EffectEditor::addBurst(u32 emitter, f32 at) {
    if (emitter >= effect().emitters.size()) return;
    EffectFile next = effect();
    EffectEmitter& e = next.emitters[emitter].values;
    if (e.bursts.size() >= e.bursts.capacity()) return m_work.say("An emitter can have 8 bursts");
    e.bursts.push({max(at - e.delay, 0.0f), 10});
    u32 kept = e.bursts.size() - 1;
    sortBursts(e, kept);
    change(next, "New burst");
    select(emitter);
    timeline.select(emitter, kept + (e.rate > 0.0f ? 1 : 0));
}

void EffectEditor::windows(ui::Context& ui) {
    if (!ui.beginWindow("Timeline", {.size = {900, 160}})) return ui.endWindow();
    const f32 widths[] = {90, 110, 170, 90, 1};
    ui.row(widths);
    if (ui.button(playing ? "Pause" : "Play")) key(Key::Space, 0);
    ui.tooltip("Space");
    if (ui.button("To the start")) key(Key::Home, 0);
    ui.slider("Speed", speed, 0.05f, 2.0f);
    ui.checkbox("Again", again);
    ui.tooltip("Effects that do not loop start again when they are over. Only here");
    ui.label("A double click makes a burst", ui.style().textDim);
    ui.row(1);

    const u32 count = effect().emitters.size();
    Array<Array<TimelineItem>> items;
    items.resize(count);
    Array<TimelineRow> rows;
    Array<String> labels;
    labels.reserve(count * 9);
    for (u32 i = 0; i < count; ++i) {
        const EffectEmitter& e = effect().emitters[i].values;
        const ui::Color color = kColors[i % (sizeof(kColors) / sizeof(kColors[0]))];
        if (e.rate > 0.0f) {
            labels.push(String::format("%.3g per second", static_cast<f64>(e.rate)));
            items[i].push({e.delay, max(e.duration, 0.02f), labels.back(), color});
        }
        for (const EffectBurst& burst : e.bursts) {
            labels.push(String::format("%u", burst.count));
            items[i].push({e.delay + burst.time, 0.0f, labels.back(), color});
        }
        rows.push({effect().emitters[i].name, items[i].span(), false, items[i].empty() || (alone && i != m_selected)});
    }
    const TimelineAction action = timeline.draw(ui, "timeline", rows.span(), length());
    if (action.scrubbed) showAt(timeline.time);
    if (action.kind != TimelineAction::Kind::Nothing) select(action.row);
    if (action.kind == TimelineAction::Kind::Add) addBurst(action.row, action.start);
    if (action.kind == TimelineAction::Kind::Move && action.row < count && action.item != Timeline::kNone) {
        EffectFile next = effect();
        EffectEmitter& e = next.emitters[action.row].values;
        const u32 first = e.rate > 0.0f ? 1 : 0;
        if (action.item < first) {
            e.delay = action.start;
            e.duration = action.length;
        } else if (action.item - first < e.bursts.size()) {
            u32 kept = action.item - first;
            e.bursts[kept].time = max(action.start - e.delay, 0.0f);
            sortBursts(e, kept);
            timeline.item = kept + first;
        }
        change(next, "Move in time", kMerge + 0x1000 + action.drag);
    }
    ui.endWindow();
}

namespace {

// From and to: the lower one pushes the higher one along.
bool rangeField(ui::Context& ui, StringView label, EffectRange& range, f32 speed, f32 low, f32 high, f32 unit = 1.0f) {
    Vec2 shown{range.low / unit, range.high / unit};
    if (!ui.drag(label, shown, speed)) return false;
    f32 from = clamp(shown.x * unit, low, high), to = clamp(shown.y * unit, low, high);
    if (from > to && from != range.low) to = from;
    else if (from > to) from = to;
    range = {from, to};
    return true;
}

bool angleField(ui::Context& ui, StringView label, f32& radians, f32 low, f32 high) {
    f32 degrees = radians * kRadiansToDegrees;
    if (!ui.slider(label, degrees, low, high, "%.0f deg")) return false;
    radians = degrees * kDegreesToRadians;
    return true;
}

bool countField(ui::Context& ui, StringView label, u32& value, i32 low, i32 high) {
    i32 shown = static_cast<i32>(value);
    if (!ui.drag(label, shown, max(static_cast<f32>(shown) * 0.01f, 0.1f), low, high)) return false;
    value = static_cast<u32>(shown);
    return true;
}

template <typename E>
bool choice(ui::Context& ui, StringView label, E& value, Span<const StringView> names) {
    u32 now = static_cast<u32>(value);
    if (!ui.combo(label, now, names)) return false;
    value = static_cast<E>(now);
    return true;
}

} // namespace

void EffectEditor::emitterList(ui::Context& ui) {
    for (u32 i = 0; i < effect().emitters.size(); ++i) {
        ui.pushId(static_cast<u64>(i));
        const String& name = effect().emitters[i].name;
        if (ui.selectable(name.empty() ? String::format("Emitter %u", i + 1).view() : name.view(), i == m_selected)) {
            select(i);
            timeline.select(i, Timeline::kNone);
        }
        ui.popId();
    }
    ui.row(3);
    if (ui.button("New")) addEmitter();
    ui.beginDisabled(m_selected >= effect().emitters.size());
    if (ui.button("Copy")) addEmitter(true);
    ui.tooltip("Ctrl+D");
    if (ui.button("Remove")) removeEmitter();
    ui.tooltip("Delete");
    ui.endDisabled();
    ui.row(1);
}

void EffectEditor::whenPanel(ui::Context& ui, EffectEmitter& e, bool& changed) {
    changed |= ui.drag("Per second", e.rate, max(e.rate, 1.0f) * 0.01f, 0.0f, 1e5f, "%.3g");
    ui.tooltip("So many particles begin, as long as it lasts");
    changed |= ui.drag("Begins after", e.delay, 0.01f, 0.0f, 600.0f, "%.2f s");
    if (e.rate > 0.0f) changed |= ui.drag("Lasts", e.duration, 0.01f, 0.02f, 600.0f, "%.2f s");
    for (u32 i = 0; i < e.bursts.size(); ++i) {
        ui.pushId(static_cast<u64>(i));
        const f32 widths[] = {1.0f, 28.0f};
        ui.row(widths);
        changed |= countField(ui, String::format("At %.2f s", static_cast<f64>(e.bursts[i].time)), e.bursts[i].count, 1, 100000);
        ui.tooltip("So many at once. In the timeline they can be moved");
        if (ui.button("x")) {
            FixedArray<EffectBurst, 8> kept;
            for (u32 k = 0; k < e.bursts.size(); ++k) {
                if (k != i) kept.push(e.bursts[k]);
            }
            e.bursts = move(kept);
            changed = true;
        }
        ui.row(1);
        ui.popId();
    }
    if (e.bursts.size() < e.bursts.capacity() && ui.button("New burst")) {
        e.bursts.push({e.bursts.empty() ? 0.0f : e.bursts.back().time + 0.25f, 10});
        changed = true;
    }
    changed |= countField(ui, "At most", e.capacity, 1, 65536);
    ui.tooltip("No more of its particles are there at once");
    if (e.rate <= 0.0f && e.bursts.empty()) ui.paragraph("Without particles a second or bursts, only other emitters start its particles.");
}

void EffectEditor::startPanel(ui::Context& ui, EffectEmitter& e, bool& changed) {
    static constexpr StringView shapes[] = {"Cone", "Sphere", "Box", "Ring"};
    changed |= choice(ui, "From a", e.shape, shapes);
    if (e.shape == EffectShape::Box) changed |= ui.drag("Half its size", e.extent, 0.01f);
    else changed |= ui.drag("Radius", e.extent.x, 0.005f, 0.0f, 1000.0f, "%.3f m");
    if (e.shape == EffectShape::Cone || e.shape == EffectShape::Box) changed |= angleField(ui, "Spread", e.spread, 0.0f, 180.0f);
    changed |= ui.drag("Where", e.offset, 0.01f);
    changed |= rangeField(ui, "Speed", e.speed, 0.02f, -1000.0f, 1000.0f);
    ui.tooltip("Meters per second. Each particle gets a value between the two");
    changed |= rangeField(ui, "Lives", e.lifetime, 0.01f, 0.02f, 600.0f);
    ui.tooltip("Seconds, from and to");
    changed |= rangeField(ui, "Sizes", e.scale, 0.01f, 0.0f, 100.0f);
    ui.tooltip("Times the size below");
    changed |= rangeField(ui, "Turned by", e.rotation, 1.0f, -kTwoPi, kTwoPi, kDegreesToRadians);
    changed |= rangeField(ui, "Turns by", e.spin, 1.0f, -100.0f, 100.0f, kDegreesToRadians);
    ui.tooltip("Degrees per second");
    changed |= ui.checkbox("Goes along with the effect", e.attached);
    ui.tooltip("Like the fire of a torch that is carried. Otherwise particles stay behind");
}

void EffectEditor::lifePanel(ui::Context& ui, EffectEmitter& e, bool& changed) {
    changed |= curveField(ui, e.draw == EffectDraw::Trails ? StringView("Width") : e.draw == EffectDraw::Flames ? StringView("Height") : StringView("Size"), e.size, m_sizeKey, " m");
    changed |= colorCurveField(ui, "Color", e.color, m_colorKey);
    ui.tooltip("Click to add a color, drag it, and take it away with the right button");
    changed |= ui.drag("Brightness", e.intensity, max(e.intensity, 1.0f) * 0.01f, 0.0f, 1e7f, "%.4g");
    ui.tooltip("Of what glows: in the sun 2000 and more, a flame 10000");
    changed |= ui.drag("Pulled by", e.gravity, 0.02f);
    ui.tooltip("Meters per second, each second. -9.81 is what falls, above 0 what rises");
    changed |= curveField(ui, "Slowed by", e.drag, m_dragKey);
    changed |= ui.drag("Swirls", e.turbulence, 0.02f, 0.0f, 1000.0f, "%.2f");
    if (e.turbulence > 0.0f) changed |= ui.drag("Size of the swirls", e.turbulenceScale, 0.01f, 0.01f, 1000.0f, "%.2f m");
}

void EffectEditor::lookPanel(ui::Context& ui, Emitter& emitter, bool& changed) {
    EffectEmitter& e = emitter.values;
    static constexpr StringView kinds[] = {"Pictures", "Streaks", "Models", "Trails", "Flames", "Nothing"};
    changed |= choice(ui, "Drawn as", e.draw, kinds);
    if (e.draw == EffectDraw::None) return ui.label("Only to start other emitters", ui.style().textDim);
    if (e.draw == EffectDraw::Meshes) {
        changed |= pickFile(ui, "Model", emitter.mesh, ".glb .gltf .model .obj .3mf");
        changed |= pickFile(ui, "Material", emitter.material, ".material");
        changed |= ui.checkbox("Casts shadows", e.castShadows);
        return;
    }
    if (e.draw == EffectDraw::Flames) {
        changed |= ui.drag("Width", e.flameWidth, 0.005f, 0.05f, 10.0f, "%.2f");
        ui.tooltip("As a part of the height");
        changed |= ui.drag("Wildness", e.flameWildness, 0.005f, 0.0f, 1.0f, "%.2f");
        ui.tooltip("0 is one calm flame, as of a candle, and 1 many tongues that lick around");
        bool covers = !e.additive;
        if (ui.checkbox("Covers what is behind", covers)) e.additive = !covers, changed = true;
        changed |= ui.drag("Soft edges", e.softness, 0.005f, 0.0f, 100.0f, "%.2f m");
        return;
    }
    changed |= pickFile(ui, "Picture", emitter.texture, kPictures);
    ui.tooltip("White ones take the color. None: a soft dot");
    if (!emitter.texture.empty()) {
        changed |= countField(ui, "Pictures across", e.columns, 1, 64);
        changed |= countField(ui, "Pictures down", e.rows, 1, 64);
        ui.tooltip("Several pictures in one, which are shown one after the other along the life");
    }
    u32 kind = e.additive ? 0 : e.lit ? 2 : 1;
    static constexpr StringView ways[] = {"Glows (adds light)", "Covers, with its own light", "Covers, lit by the sun"};
    if (ui.combo("Light", kind, ways)) {
        e.additive = kind == 0;
        e.lit = kind == 2;
        changed = true;
    }
    if (e.draw == EffectDraw::Streaks) changed |= ui.drag("Length", e.stretch, 0.001f, 0.0f, 10.0f, "%.3f s");
    if (e.draw == EffectDraw::Trails) changed |= ui.drag("Trail lasts", e.trailTime, 0.005f, 0.01f, 60.0f, "%.2f s");
    changed |= ui.drag("Soft edges", e.softness, 0.005f, 0.0f, 100.0f, "%.2f m");
    ui.tooltip("Fades out so near to other things, without a hard edge where it meets them");
}

void EffectEditor::hitPanel(ui::Context& ui, EffectEmitter& e, bool& changed) {
    static constexpr StringView kinds[] = {"Nothing", "A flat ground", "Everything"};
    changed |= choice(ui, "Hits", e.collision, kinds);
    if (e.collision == EffectCollision::None) return;
    if (e.collision == EffectCollision::Ground) changed |= ui.drag("Its height", e.ground, 0.01f, -1e5f, 1e5f, "%.2f m");
    changed |= ui.checkbox("Ends when it hits", e.dieOnHit);
    if (e.dieOnHit) return;
    changed |= ui.slider("Bounces", e.bounce, 0.0f, 1.0f);
    changed |= ui.slider("Is slowed", e.friction, 0.0f, 1.0f);
}

void EffectEditor::subPanel(ui::Context& ui, EffectFile& next, bool& changed) {
    FixedArray<SubEmitter, 4>& subs = next.emitters[m_selected].values.sub;
    static constexpr StringView times[] = {"it begins", "it hits something", "it ends"};
    for (u32 i = 0; i < subs.size(); ++i) {
        ui.pushId(static_cast<u64>(i));
        SubEmitter& sub = subs[i];
        changed |= choice(ui, "When", sub.when, times);
        if (ui.beginCombo("Starts", sub.emitter < next.emitters.size() ? next.emitters[sub.emitter].name.view() : StringView())) {
            for (u32 k = 0; k < next.emitters.size(); ++k) {
                ui.pushId(static_cast<u64>(k));
                if (ui.selectable(next.emitters[k].name, k == sub.emitter)) sub.emitter = k, changed = true;
                ui.popId();
            }
            ui.endCombo();
        }
        changed |= countField(ui, "How many", sub.count, 1, 10000);
        changed |= ui.slider("Takes its speed", sub.inherit, 0.0f, 1.0f);
        bool removed = false;
        if (ui.button("Remove")) {
            FixedArray<SubEmitter, 4> kept;
            for (u32 k = 0; k < subs.size(); ++k) {
                if (k != i) kept.push(subs[k]);
            }
            subs = move(kept);
            changed = removed = true;
        }
        ui.separator();
        ui.popId();
        if (removed) break;
    }
    if (subs.size() >= subs.capacity()) return;
    ui.beginDisabled(next.emitters.size() < 2);
    if (ui.button("Start another emitter")) {
        SubEmitter sub;
        sub.emitter = m_selected + 1 < next.emitters.size() ? m_selected + 1 : 0;
        sub.count = 5;
        subs.push(sub);
        changed = true;
    }
    ui.endDisabled();
    ui.tooltip("Each particle can start others when it begins, hits something, or ends");
}

void EffectEditor::panel(ui::Context& ui) {
    EffectFile next = effect();
    if (ui.beginCombo("Begin with", "...")) {
        for (const EffectTemplate& t : kTemplates) {
            if (!ui.selectable(t.name)) continue;
            next = {};
            t.make(next);
            m_selected = 0;
            change(next, String::format("Like %s", t.name));
            m_time = 0.0f;
            timeline.show(length());
            ui.endCombo();
            return;
        }
        ui.endCombo();
    }
    if (ui.checkbox("Loops", next.loops)) return change(next, "Loops");
    if (ui.section("Emitters")) emitterList(ui);
    if (m_selected < effect().emitters.size()) {
        next = effect(); // the list may have changed it
        ui.pushId(static_cast<u64>(m_selected));
        Emitter& emitter = next.emitters[m_selected];
        bool changed = false;
        const auto part = [&](const char* label, u64 number) {
            if (changed) change(next, label, kMerge + number);
            changed = false;
        };
        String name = emitter.name;
        if (ui.textField("Name", name) && !name.empty()) {
            const u32 other = next.find(name);
            if (other >= next.emitters.size() || other == m_selected) emitter.name = name, changed = true;
        }
        part("Name", 1);
        if (ui.section("When")) whenPanel(ui, emitter.values, changed);
        part("When", 2);
        if (ui.section("Start")) startPanel(ui, emitter.values, changed);
        part("Start", 3);
        if (ui.section("Along its life")) lifePanel(ui, emitter.values, changed);
        part("Life", 4);
        if (ui.section("Look")) lookPanel(ui, emitter, changed);
        part("Look", 5);
        if (ui.section("Meets things", emitter.values.collision != EffectCollision::None)) hitPanel(ui, emitter.values, changed);
        part("Hits", 6);
        if (ui.section("Starts others", !emitter.values.sub.empty())) subPanel(ui, next, changed);
        part("Starts others", 7);
        ui.popId();
    }
    if (ui.section("View")) {
        ui.checkbox("Only this emitter", alone);
        ui.checkbox("Goes in a circle", moves);
        ui.tooltip("To see what stays behind: trails, smoke");
        static constexpr StringView lights[] = {"Day", "Evening", "Night"};
        if (choice(ui, "Light of the sun", light, lights)) placeSun();
        ui.checkbox("Where it begins", shape);
    }
}

} // namespace nt::editor
