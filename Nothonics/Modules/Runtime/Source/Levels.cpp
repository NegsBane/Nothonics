#include "WorldState.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/ECS/Hierarchy.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::runtime {

void Levels::send(LevelEvent::Kind kind, const Level* level) { m_engine.world().send(LevelEvent{kind, level ? level->entity : Entity{}, level ? Name(level->path.view()) : Name()}); }

void Levels::begin(const LevelTransition& transition) {
    m_transition = transition;
    m_transition.color.a = 255;
    // From where the last one is
    if (m_step == LevelStep::Loading || m_step == LevelStep::Waiting) replace();
    else m_step = LevelStep::FadingOut;
}

void Levels::change(StringView path, const LevelTransition& transition) {
    m_next = path;
    m_restore.reset();
    m_ahead = m_engine.assets().load<SceneData>(path, asset::LoadPriority::High);
    begin(transition);
}

void Levels::restart(const LevelTransition& transition) {
    if (m_levels.empty()) return;
    const String path = m_levels[0].path;
    change(path, transition);
}

void Levels::restore(UniquePtr<JsonDocument> saved, const LevelTransition& transition) {
    m_restore = move(saved);
    m_next.clear();
    const StringView first = m_restore->root()["levels"][0u]["path"].asString();
    m_ahead = first.empty() ? asset::AssetHandle<SceneData>() : m_engine.assets().load<SceneData>(first, asset::LoadPriority::High);
    begin(transition);
}

Entity Levels::add(StringView path, const Transform& at) {
    ecs::World& world = m_engine.world();
    // Its name is how saved games know what belongs to it.
    u32 same = 1;
    for (const Level& level : m_levels) same += level.path == path;
    Level level;
    level.path = path;
    const String name = same == 1 ? String(path) : String(path) + String::format(" %u", same).view();
    level.entity = world.create(LocalTransform{at}, EntityName{Name(name.view())}, SceneAsset{m_engine.assets().load<SceneData>(path)});
    m_levels.push(move(level));
    return m_levels.back().entity;
}

void Levels::remove(Entity level, bool remember) {
    for (u32 i = 0; i < m_levels.size(); ++i) {
        if (!(m_levels[i].entity == level)) continue;
        m_levels.removeAt(i);
        break;
    }
    if (!m_engine.world().alive(level)) return;
    m_state.leave(level, remember);
    m_engine.world().destroyRecursive(level);
}

bool Levels::ready(Entity level) const { return !m_engine.sceneRootOf(level).isNull(); }
void Levels::forget() { m_state.forget(); }

void Levels::show() {
    if (m_step == LevelStep::Waiting) m_step = LevelStep::FadingIn;
}

void Levels::replace() {
    send(LevelEvent::Kind::Leaving);
    while (!m_levels.empty()) remove(m_levels.back().entity, m_transition.remember);
    if (m_restore) {
        m_state.forget();
        for (const JsonValue& json : m_restore->root()["levels"].items()) {
            Transform at;
            const JsonValue &position = json["position"], &rotation = json["rotation"], &scale = json["scale"];
            at.translation = m_engine.fromWorld({position[0u].asNumber(), position[1u].asNumber(), position[2u].asNumber()});
            if (rotation.size() == 4) at.rotation = normalize(Quat{static_cast<f32>(rotation[0u].asNumber()), static_cast<f32>(rotation[1u].asNumber()), static_cast<f32>(rotation[2u].asNumber()), static_cast<f32>(rotation[3u].asNumber())});
            if (scale.size() == 3) at.scale = {static_cast<f32>(scale[0u].asNumber()), static_cast<f32>(scale[1u].asNumber()), static_cast<f32>(scale[2u].asNumber())};
            add(json["path"].asString(), at);
        }
    } else {
        add(m_next.view(), Transform::fromTranslation(m_engine.fromWorld({})));
    }
    m_ahead.reset();
    m_step = LevelStep::Loading;
    m_covered = 0.0;
    m_progress = 0.0f;
    m_done = m_loading = 0;
}

void Levels::write(JsonWriter& json) const {
    json.beginArray();
    for (const Level& level : m_levels) {
        const LocalTransform* local = m_engine.world().get<LocalTransform>(level.entity);
        if (!local) continue;
        const Transform& t = local->value;
        const WorldPosition at = m_engine.toWorld(t.translation);
        json.beginObject().key("path").string(level.path.view());
        json.key("position").beginArray(true).number(at.x).number(at.y).number(at.z).endArray();
        json.key("rotation").beginArray(true).number(t.rotation.x).number(t.rotation.y).number(t.rotation.z).number(t.rotation.w).endArray();
        json.key("scale").beginArray(true).number(t.scale.x).number(t.scale.y).number(t.scale.z).endArray();
        json.endObject();
    }
    json.endArray();
}

// After the scenes that have arrived have made their entities
void Levels::update(f64 deltaSeconds) {
    const f32 dt = static_cast<f32>(deltaSeconds);
    bool failed = false, waiting = false;
    for (u32 i = 0; i < m_levels.size(); ++i) {
        Level& level = m_levels[i];
        const SceneAsset* scene = m_engine.world().get<SceneAsset>(level.entity);
        if (level.announced) continue;
        if (scene && scene->scene.state() == asset::AssetState::Loading) waiting = true;
        else if (!scene || scene->scene.state() != asset::AssetState::Ready) failed = true;
        else if (!ready(level.entity)) waiting = true;
    }
    // Those of a saved game are first as they were saved.
    if (m_restore && m_step == LevelStep::Loading && !waiting) {
        Array<String> warnings;
        m_state.read(m_restore->root()["state"], &warnings);
        for (const String& w : warnings) NT_LOG_WARNING("Runtime", "Saved game: %s", w.cStr());
        m_restore.reset();
    }
    for (u32 i = 0; i < m_levels.size() && !m_restore; ++i) {
        Level& level = m_levels[i];
        if (level.announced) continue;
        const SceneAsset* scene = m_engine.world().get<SceneAsset>(level.entity);
        const bool wrong = !scene || scene->scene.state() == asset::AssetState::Failed || scene->scene.state() == asset::AssetState::Empty;
        if (!wrong && !ready(level.entity)) continue;
        level.announced = true;
        send(wrong ? LevelEvent::Kind::Failed : LevelEvent::Kind::Loaded, &level);
    }

    switch (m_step) {
    case LevelStep::Playing: break;
    case LevelStep::FadingOut:
        m_cover = m_transition.fadeOut > 0.0f ? m_cover + dt / m_transition.fadeOut : 1.0f;
        if (m_cover < 1.0f) break;
        m_cover = 1.0f;
        replace();
        break;
    case LevelStep::Loading: {
        m_covered += deltaSeconds;
        const u32 loading = m_engine.assets().loadingCount();
        if (loading < m_loading) m_done += m_loading - loading;
        m_loading = loading;
        f32 part = m_done + loading > 0 ? static_cast<f32>(m_done) / static_cast<f32>(m_done + loading) : 0.0f;
        if (const asset::DownloadProgress d = m_engine.assets().downloads(); !d.finished()) part *= static_cast<f32>(static_cast<f64>(d.received) / static_cast<f64>(d.wanted));
        m_progress = max(m_progress, min(part, 0.99f));
        if (waiting) break;
        m_progress = 1.0f;
        if (m_covered < static_cast<f64>(m_transition.atLeast) && !failed) break;
        m_step = m_transition.waits && !failed ? LevelStep::Waiting : LevelStep::FadingIn;
        break;
    }
    case LevelStep::Waiting: break;
    case LevelStep::FadingIn:
        m_cover = m_transition.fadeIn > 0.0f ? m_cover - dt / m_transition.fadeIn : 0.0f;
        if (m_cover > 0.0f) break;
        m_cover = 0.0f;
        m_step = LevelStep::Playing;
        send(LevelEvent::Kind::Shown, m_levels.empty() ? nullptr : &m_levels[0]);
        break;
    }
}

} // namespace nt::runtime
