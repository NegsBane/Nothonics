#include "AudioSync.h"

namespace nt::runtime {

using ecs::QueryDesc;

namespace {
constexpr u32 kOcclusionPeriod = 6; // frames between two rays to a source

// Zero for jumps: teleporting makes no Doppler effect.
Vec3 velocityBetween(Vec3 from, Vec3 to, f32 dt) {
    if (dt <= 0.0f) return {};
    const Vec3 velocity = (to - from) / dt;
    return length(velocity) < 200.0f ? velocity : Vec3{};
}
Vec3 forwardOf(const Mat3x4& m) {
    const Vec3 forward = m.transformVector({0, 0, -1});
    const f32 size = length(forward);
    return size > 1e-6f ? forward / size : Vec3{0, 0, -1};
}
} // namespace

AudioSync::AudioSync(ecs::World& world, audio::AudioSystem& audio, physics::World& physics, const PhysicsSync& bodies)
    : m_world(world), m_audio(audio), m_physics(physics), m_bodies(bodies) {
    m_sources = world.query(QueryDesc().read<AudioSource>().read<WorldTransform>());
    m_listeners = world.query(QueryDesc().read<AudioListener>().read<WorldTransform>());
    m_cameras = world.query(QueryDesc().read<CameraView>().read<WorldTransform>());
}

audio::VoiceId AudioSync::voiceOf(Entity entity) const {
    const Record* record = m_records.find(entity);
    return record ? record->voice : audio::VoiceId{};
}

void AudioSync::shiftOrigin(Vec3 offset) {
    m_earPosition -= offset;
    for (Record& record : m_records.records()) record.position -= offset;
}

void AudioSync::placeListener(f32 dt) {
    Entity ear;
    Mat3x4 place;
    m_listeners.each<const AudioListener, const WorldTransform>([&](Entity entity, const AudioListener& listener, const WorldTransform& world) {
        if (!listener.active || !ear.isNull()) return;
        ear = entity;
        place = world.matrix;
    });
    if (ear.isNull()) {
        i32 order = 0x7FFFFFFF;
        m_cameras.each<const CameraView, const WorldTransform>([&](Entity entity, const CameraView& camera, const WorldTransform& world) {
            if (!camera.active || camera.texture != render::kNoTexture || camera.order >= order) return;
            order = camera.order;
            ear = entity;
            place = world.matrix;
        });
    }
    if (ear.isNull()) return;
    audio::Listener listener;
    listener.position = place.translation();
    listener.velocity = ear == m_ear ? velocityBetween(m_earPosition, listener.position, dt) : Vec3{};
    listener.rotation = Transform::fromMat4(place.toMat4()).rotation;
    m_ear = ear;
    m_earPosition = listener.position;
    m_audio.setListener(listener);
}

void AudioSync::updateSource(Record& r, const AudioSource& source, const Mat3x4& place, f32 dt, bool paused) {
    const Vec3 position = place.translation(), direction = forwardOf(place);
    const audio::Sound* sound = source.asset ? source.asset.get() : &source.sound;
    // Loaded again: the new version takes over
    const bool replaced = sound && r.voice.valid() && sound->data() != r.sound.data();
    if (r.voice.valid() && (!source.playing || replaced)) {
        m_audio.stop(r.voice, 0.02f);
        r.voice = {};
    }
    if (r.voice.valid() && !m_audio.isPlaying(r.voice)) {
        r.voice = {};
        m_ended.push(r.entity);
        return;
    }
    const bool begins = !r.voice.valid();
    if (begins) {
        r.sound = audio::Sound();
        if (!source.playing || !sound || !*sound || paused) return;
        r.sound = *sound;
        audio::VoiceDesc desc = source.voice;
        if (!source.bus.isEmpty()) {
            const audio::BusId bus = m_audio.findBus(source.bus.view());
            if (bus != audio::kNoBus) desc.bus = bus;
        }
        desc.position = position;
        desc.velocity = {};
        desc.direction = direction;
        r.voice = m_audio.play(r.sound, desc);
        r.volume = desc.volume;
        r.pitch = desc.pitch;
        r.send = desc.send;
        r.position = position;
        r.paused = false;
        if (!r.voice.valid()) return; // too many: it tries again
    }
    const audio::VoiceDesc& desc = source.voice;
    if (r.volume != desc.volume) m_audio.setVolume(r.voice, r.volume = desc.volume, 0.02f);
    if (r.pitch != desc.pitch) m_audio.setPitch(r.voice, r.pitch = desc.pitch);
    if (r.send != desc.send) m_audio.setSend(r.voice, r.send = desc.send);
    if (r.paused != paused) m_audio.setPaused(r.voice, r.paused = paused);
    if (!desc.spatial) return;
    if (!begins) m_audio.setPosition(r.voice, position, velocityBetween(r.position, position, dt), direction);
    r.position = position;
    if (source.occluded && !m_ear.isNull() && (begins || (r.entity.bits() + m_frame) % kOcclusionPeriod == 0)) {
        const Vec3 way = position - m_earPosition;
        const f32 distance = length(way);
        physics::QueryFilter filter;
        filter.kinematics = filter.dynamics = false;
        filter.ignore = m_bodies.bodyOf(r.entity);
        physics::RayHit hit;
        const bool wall = distance > 0.01f && m_physics.raycast(m_earPosition, way / distance, distance, hit, filter);
        m_audio.setOcclusion(r.voice, wall ? 1.0f : 0.0f);
    }
}

void AudioSync::update(f32 dt, bool paused) {
    ++m_frame;
    placeListener(dt);
    m_sources.each<const AudioSource, const WorldTransform>(
        [&](Entity entity, const AudioSource& source, const WorldTransform& world) { updateSource(m_records.at(entity), source, world.matrix, dt, paused); });
    for (const Entity entity : m_ended) m_world.getMut<AudioSource>(entity)->playing = false;
    m_ended.clear();
    m_records.sweep<AudioSource, WorldTransform>(m_world, m_sources, [&](Record& record) { m_audio.stop(record.voice, 0.02f); });
}

} // namespace nt::runtime
