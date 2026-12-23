#include "CutsceneSync.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

using ecs::QueryDesc;

// --- The data ------------------------------------------------------------------------------------------------

namespace {

// Keeps lists in the order of time, whatever order they are written in; the last one added comes after its equals.
template <typename T, typename TimeOf>
T& insertByTime(Array<T>& list, T&& item, TimeOf&& timeOf) {
    list.push(move(item));
    u32 at = list.size() - 1;
    for (; at > 0 && timeOf(list[at - 1]) > timeOf(list[at]); --at) swap(list[at - 1], list[at]);
    return list[at];
}

f32 endOf(const Cutscene::Playing& playing) {
    if (playing.length > 0.0f) return playing.start + playing.length;
    return playing.start + max(playing.clip->duration - playing.from, 0.0f) / max(playing.speed, 1e-3f);
}

template <typename T>
f32 lastKey(const animation::Track<T>& track) {
    return track.empty() ? 0.0f : track.times.back();
}

} // namespace

Cutscene::~Cutscene() {
    for (PropertyBase* property : m_properties) property->destroy();
}

u32 Cutscene::addActor(StringView name) {
    m_actors.push(Name(name));
    m_movements.push(UniquePtr<Movement>());
    return m_actors.size() - 1;
}
u32 Cutscene::actor(StringView name) const {
    const Name wanted(name);
    for (u32 i = 0; i < m_actors.size(); ++i) {
        if (m_actors[i] == wanted) return i;
    }
    return kNobody;
}

Cutscene::Movement& Cutscene::move(u32 actor) {
    if (!m_movements[actor]) m_movements[actor] = makeUnique<Movement>();
    return *m_movements[actor];
}
void Cutscene::animate(u32 actor, f32 start, const animation::Clip& clip, const ClipDesc& desc) {
    Playing playing;
    static_cast<ClipDesc&>(playing) = desc;
    playing.actor = actor;
    playing.start = start;
    playing.clip = &clip;
    insertByTime(m_clips, nt::move(playing), [](const Playing& p) { return p.start; });
}
Cutscene::Shot& Cutscene::shot(f32 start, u32 camera, f32 glide) {
    Shot s;
    s.start = start;
    s.camera = camera;
    s.glide = glide;
    return insertByTime(m_shots, nt::move(s), [](const Shot& shot) { return shot.start; });
}
void Cutscene::sound(f32 start, const audio::Sound& sound, u32 actor, f32 volume, bool loop) {
    Noise noise;
    noise.start = start;
    noise.sound = sound;
    noise.actor = actor;
    noise.voice.volume = volume;
    noise.voice.loop = loop;
    noise.voice.spatial = actor != kNobody;
    insertByTime(m_sounds, nt::move(noise), [](const Noise& n) { return n.start; });
}
void Cutscene::event(f32 time, StringView name, f32 value, bool always) {
    insertByTime(m_events, Moment{time, Name(name), value, always}, [](const Moment& m) { return m.time; });
}
void Cutscene::subtitle(f32 start, f32 end, StringView speaker, StringView text) {
    insertByTime(m_subtitles, Subtitle{start, end, String(speaker), String(text)}, [](const Subtitle& s) { return s.start; });
}

f32 Cutscene::duration() const {
    f32 end = minDuration;
    for (const UniquePtr<Movement>& m : m_movements) {
        if (m) end = max(end, max(lastKey(m->position), max(lastKey(m->rotation), lastKey(m->scale))));
    }
    for (const Playing& p : m_clips) end = max(end, endOf(p));
    for (const Shot& s : m_shots) end = max(end, s.start + s.glide);
    for (const Moment& m : m_events) end = max(end, m.time);
    for (const Subtitle& s : m_subtitles) end = max(end, s.end);
    for (const PropertyBase* p : m_properties) end = max(end, p->end());
    return end;
}

// --- Playing it -------------------------------------------------------------------------------------------------

CutsceneSync::CutsceneSync(ecs::World& world, audio::AudioSystem& audio, AnimationSync& animations)
    : m_world(world), m_audio(audio), m_animations(animations) {
    m_all = world.query(QueryDesc().read<CutscenePlayer>());
    m_assets = world.query(QueryDesc().read<CutsceneAsset>());
    m_cameras = world.query(QueryDesc().read<CameraView>().read<LocalTransform>());
}

namespace {

Entity actorOf(const CutscenePlayer& player, u32 actor) { return actor < player.actors.size() ? player.actors[actor] : Entity::null(); }

void setWorldTransform(ecs::World& world, Entity entity, const Transform& at) {
    LocalTransform* local = world.getMut<LocalTransform>(entity);
    if (!local) return;
    const Entity parent = ecs::parentOf(world, entity);
    local->value = parent.isNull() ? at : inverse(currentWorldTransform(world, parent)) * at;
}

// The one that moves: of a model, a part of it.
Entity animatedBelow(const ecs::World& world, Entity entity) {
    if (world.has<Animator>(entity) || world.has<AnimationPlayer>(entity)) return entity;
    for (const Entity child : ecs::childrenOf(world, entity)) {
        if (const Entity found = animatedBelow(world, child); !found.isNull()) return found;
    }
    return Entity::null();
}

} // namespace

void CutsceneSync::updateFiles() {
    m_assets.each<>([&](Entity entity) { m_files.at(entity); });
    m_files.sweep<CutsceneAsset>(m_world, m_assets, [&](FileRecord& record) {
        if (record.data && m_world.alive(record.entity)) m_world.remove<CutscenePlayer>(record.entity);
    });
    for (FileRecord& record : m_files.records()) {
        const CutsceneAsset& asset = *m_world.get<CutsceneAsset>(record.entity);
        const CutsceneData* const data = asset.cutscene.get();
        if (!data) {
            if (record.data) m_world.remove<CutscenePlayer>(record.entity);
            record.data = nullptr;
            continue;
        }
        const Entity entity = record.entity;
        if (record.data != data || record.version != asset.cutscene.version()) {
            const CutscenePlayer* const before = record.data ? m_world.get<CutscenePlayer>(entity) : nullptr;
            CutscenePlayer player;
            player.scene = data->scene.get();
            player.playing = before ? before->playing : asset.playing;
            player.time = before ? before->time : 0.0f;
            player.loops = asset.loops;
            player.speed = asset.speed;
            // The file has changed: another cutscene can be at the same place in memory.
            if (Record* const shown = m_records.find(entity); shown && shown->scene) {
                stopSounds(*shown);
                const f32 at = shown->time;
                *shown = Record{};
                shown->entity = entity;
                shown->scene = player.scene;
                shown->time = at;
            }
            record.data = data;
            record.version = asset.cutscene.version();
            record.wanted = asset.playing;
            record.complete = false;
            m_world.add(entity, move(player));
        }
        const CutsceneAsset wanted = *m_world.get<CutsceneAsset>(entity);
        const CutscenePlayer* const player = m_world.get<CutscenePlayer>(entity);
        if (!player) continue;
        const bool changed = wanted.playing != record.wanted || wanted.loops != player->loops || wanted.speed != player->speed;
        if (changed) {
            CutscenePlayer& now = *m_world.getMut<CutscenePlayer>(entity);
            if (wanted.playing != record.wanted) {
                now.playing = wanted.playing;
                if (wanted.playing && now.time >= data->scene->duration()) now.time = 0.0f; // again
            }
            now.loops = wanted.loops;
            now.speed = wanted.speed;
            record.wanted = wanted.playing;
        }
        // Actors are looked for until they are there: they can come later, and go.
        bool gone = false;
        for (const Entity actor : player->actors) gone = gone || (!actor.isNull() && !m_world.alive(actor));
        if (record.complete && !gone && (player->camera.isNull() || m_world.alive(player->camera))) continue;
        Array<Entity> actors;
        record.complete = true;
        for (const CutsceneFile::Actor& a : data->file.actors) {
            actors.push(findActor(m_world, entity, a.name));
            record.complete = record.complete && !actors.back().isNull();
        }
        Entity camera = wanted.camera;
        if (camera.isNull() && !data->file.shots.empty()) {
            i32 order = 0x7FFFFFFF;
            m_cameras.each<const CameraView>([&](Entity e, const CameraView& view) {
                if (!view.active || view.texture != render::kNoTexture || view.order >= order) return;
                for (const CutsceneFile::Shot& s : data->file.shots) {
                    if (actors[s.camera] == e) return;
                }
                camera = e;
                order = view.order;
            });
            record.complete = record.complete && !camera.isNull();
        }
        CutscenePlayer& now = *m_world.getMut<CutscenePlayer>(entity);
        now.actors = move(actors);
        now.camera = camera;
    }
}

void CutsceneSync::stopSounds(Record& record) {
    for (const Voice& voice : record.voices) m_audio.stop(voice.id, 0.05f);
    record.voices.clear();
}

void CutsceneSync::playSounds(Record& record, const CutscenePlayer& player, f32 from, f32 to, bool jumped) {
    if (jumped) stopSounds(record);
    const Array<Cutscene::Noise>& sounds = record.scene->m_sounds;
    for (u32 i = 0; i < sounds.size() && sounds[i].start <= to; ++i) {
        const Cutscene::Noise& noise = sounds[i];
        const f32 into = to - noise.start;
        const bool starts = noise.start > from || (from <= 0.0f && noise.start == 0.0f);
        // After a jump also those that would be in the middle
        if (!starts && !jumped) continue;
        if (!noise.voice.loop && static_cast<f64>(into) >= noise.sound.info().seconds()) continue;
        audio::VoiceDesc desc = noise.voice;
        desc.start += static_cast<f64>(into);
        desc.pitch *= max(player.speed, 0.01f);
        const Entity source = actorOf(player, noise.actor);
        if (source.isNull()) desc.spatial = false;
        else desc.position = currentWorldTransform(m_world, source).translation;
        const audio::VoiceId id = m_audio.play(noise.sound, desc);
        if (id.valid()) record.voices.push(Voice{id, i});
    }
    for (u32 i = 0; i < record.voices.size();) {
        const Voice& voice = record.voices[i];
        if (!m_audio.isPlaying(voice.id)) {
            record.voices.removeAtSwap(i);
            continue;
        }
        const Entity source = actorOf(player, sounds[voice.sound].actor);
        if (!source.isNull()) m_audio.setPosition(voice.id, currentWorldTransform(m_world, source).translation);
        ++i;
    }
}

void CutsceneSync::showCamera(Record& record, const CutscenePlayer& player, f32 time) {
    const Array<Cutscene::Shot>& shots = record.scene->m_shots;
    if (player.camera.isNull() || shots.empty() || !m_world.has<LocalTransform>(player.camera)) return;
    if (!record.hasCamera) {
        record.hasCamera = true;
        record.gameCamera = currentWorldTransform(m_world, player.camera);
        const CameraView* view = m_world.get<CameraView>(player.camera);
        record.gameFov = view ? view->lens.fovY : 1.0f;
    }
    Transform at = record.gameCamera;
    f32 fov = record.gameFov;
    for (const Cutscene::Shot& shot : shots) {
        if (shot.start > time) break;
        const Entity camera = actorOf(player, shot.camera);
        if (camera.isNull() || !m_world.has<LocalTransform>(camera)) continue;
        Transform to = currentWorldTransform(m_world, camera);
        to.scale = Vec3{1, 1, 1};
        const Entity aim = actorOf(player, shot.aim);
        if (!aim.isNull()) {
            const Vec3 way = currentWorldTransform(m_world, aim).transformPoint(shot.aimOffset) - to.translation;
            if (lengthSquared(way) > 1e-6f) to.rotation = Quat::lookRotation(normalize(way), Vec3{0, 1, 0});
        }
        const CameraView* view = m_world.get<CameraView>(camera);
        const f32 toFov = view ? view->lens.fovY : fov;
        const f32 t = shot.glide > 0.0f ? animation::ease(shot.ease, saturate((time - shot.start) / shot.glide)) : 1.0f;
        at.translation = lerp(at.translation, to.translation, t);
        at.rotation = slerp(at.rotation, to.rotation, t);
        fov = lerp(fov, toFov, t);
    }
    const f32 back = record.scene->returnGlide;
    if (back > 0.0f) {
        const f32 t = animation::ease(animation::Ease::CubicInOut, saturate((time - (record.scene->duration() - back)) / back));
        at.translation = lerp(at.translation, record.gameCamera.translation, t);
        at.rotation = slerp(at.rotation, record.gameCamera.rotation, t);
        fov = lerp(fov, record.gameFov, t);
    }
    at.scale = Vec3{1, 1, 1};
    setWorldTransform(m_world, player.camera, at);
    if (const CameraView* view = m_world.get<CameraView>(player.camera); view && view->lens.fovY != fov) m_world.getMut<CameraView>(player.camera)->lens.fovY = fov;
}

void CutsceneSync::show(Record& record, const CutscenePlayer& player, f32 time) {
    const Cutscene& scene = *record.scene;
    const Transform stage = currentWorldTransform(m_world, record.entity);
    for (u32 a = 0; a < scene.m_movements.size(); ++a) {
        const Entity entity = actorOf(player, a);
        if (!scene.m_movements[a] || entity.isNull() || !m_world.has<LocalTransform>(entity)) continue;
        const Cutscene::Movement& movement = *scene.m_movements[a];
        const Transform own = inverse(stage) * currentWorldTransform(m_world, entity);
        Transform at;
        at.translation = movement.position.empty() ? own.translation : movement.position.sample(time);
        at.rotation = movement.rotation.empty() ? own.rotation : movement.rotation.sample(time);
        at.scale = movement.scale.empty() ? own.scale : movement.scale.sample(time);
        setWorldTransform(m_world, entity, stage * at);
    }
    for (const Cutscene::Playing& p : scene.m_clips) {
        const f32 end = endOf(p);
        if (time < p.start || time > end) continue;
        const Entity entity = actorOf(player, p.actor);
        if (entity.isNull()) continue;
        f32 weight = 1.0f;
        if (p.fadeIn > 0.0f) weight = min(weight, (time - p.start) / p.fadeIn);
        if (p.fadeOut > 0.0f) {
            // Straight on to a clip that begins before this one ends: that one's fade does it.
            bool followed = false;
            for (const Cutscene::Playing& other : scene.m_clips) followed = followed || (&other != &p && other.actor == p.actor && other.start > p.start && other.start <= end + 1e-4f);
            if (!followed) weight = min(weight, (end - time) / p.fadeOut);
        }
        const Entity body = animatedBelow(m_world, entity);
        if (!body.isNull()) m_animations.overlay(body, *p.clip, p.clip->wrap(p.from + (time - p.start) * p.speed), smoothstep(0.0f, 1.0f, weight));
    }
    for (const Cutscene::PropertyBase* property : scene.m_properties) {
        const Entity entity = actorOf(player, property->actor);
        if (!entity.isNull() && m_world.alive(entity)) property->apply(m_world, entity, time);
    }
    showCamera(record, player, time);
}

void CutsceneSync::update(f32 dt, bool files) {
    if (files) updateFiles();
    m_all.each<>([&](Entity entity) { m_records.at(entity); });
    m_records.sweep<CutscenePlayer>(m_world, m_all, [&](Record& record) { stopSounds(record); });
    for (Record& record : m_records.records()) {
        const CutscenePlayer& player = *m_world.get<CutscenePlayer>(record.entity);
        if (record.scene != player.scene) {
            stopSounds(record);
            const Entity entity = record.entity;
            record = Record{};
            record.entity = entity;
            record.scene = player.scene;
        }
        if (!record.scene) continue;
        const f32 duration = record.scene->duration(), before = player.time;
        const bool begins = record.time < 0.0f;
        const bool jumped = !begins && before != record.time; // somebody moved the time
        if (jumped || begins) record.over = false;
        const bool runs = player.playing && dt > 0.0f && player.speed != 0.0f;
        if (!runs && !jumped && !begins && !player.skip) {
            // Holds. Poses are made anew each frame, and so is what is on top of them.
            if (!record.over) show(record, player, before);
            continue;
        }
        f32 now = before;
        bool ends = false, turned = false;
        if (player.skip) {
            now = duration;
            ends = true;
        } else if (runs) {
            now += dt * player.speed;
            if (now >= duration || (player.speed < 0.0f && now <= 0.0f)) {
                if (player.loops && duration > 0.0f) {
                    now -= floor(now / duration) * duration;
                    turned = true;
                } else {
                    now = clamp(now, 0.0f, duration);
                    ends = true;
                }
            }
        }
        // Events in what has passed
        const auto passed = [&](f32 time) {
            if (player.speed < 0.0f && !player.skip) return false;
            if (turned) return time > before || time <= now;
            return (time > before || (time == before && (begins || jumped))) && time <= now;
        };
        if (runs || player.skip) {
            for (const Cutscene::Moment& m : record.scene->m_events) {
                if (passed(m.time) && (!player.skip || m.always)) m_world.send(CutsceneEvent{record.entity, m.name, m.value});
            }
            for (const Cutscene::Subtitle& s : record.scene->m_subtitles) {
                if (passed(s.start) && !player.skip) m_world.send(SubtitleEvent{record.entity, s.speaker, s.text, (s.end - s.start) / max(abs(player.speed), 0.01f)});
            }
        }
        if (player.skip || ends) {
            if (player.skip) stopSounds(record);
        } else if (runs && player.speed > 0.0f) {
            playSounds(record, player, turned ? -1.0f : begins ? -1.0f : before, now, jumped);
        }
        show(record, player, now);
        record.time = now;
        CutscenePlayer& written = *m_world.getMut<CutscenePlayer>(record.entity);
        written.time = now;
        written.skip = false;
        if (ends) {
            written.playing = false;
            if (!record.over) m_world.send(CutsceneEvent{record.entity, Name("end"), 0.0f});
            record.over = true; // the actors are the game's again
            record.hasCamera = false;
        }
    }
}

void CutsceneSync::shiftOrigin(Vec3 offset) {
    for (Record& record : m_records.records()) record.gameCamera.translation -= offset;
}

} // namespace nt::runtime
