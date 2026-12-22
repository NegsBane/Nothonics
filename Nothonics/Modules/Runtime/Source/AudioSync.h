#pragma once

#include "EntityTable.h"
#include "PhysicsSync.h"

#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

// Plays the AudioSources, as the AudioListener hears them.
class AudioSync {
public:
    AudioSync(ecs::World& world, audio::AudioSystem& audio, physics::World& physics, const PhysicsSync& bodies);

    // After the WorldTransforms are up to date. `paused`: the sources wait.
    void update(f32 dt, bool paused);
    audio::VoiceId voiceOf(Entity entity) const;
    void shiftOrigin(Vec3 offset);

private:
    struct Record {
        Entity entity;
        audio::VoiceId voice;
        audio::Sound sound; // the one that plays
        Vec3 position{};
        f32 volume = 1.0f, pitch = 1.0f, send = 0.0f;
        bool paused = false;
    };
    void placeListener(f32 dt);
    void updateSource(Record& record, const AudioSource& source, const Mat3x4& place, f32 dt, bool paused);

    ecs::World& m_world;
    audio::AudioSystem& m_audio;
    physics::World& m_physics;
    const PhysicsSync& m_bodies;
    EntityTable<Record> m_records;
    ecs::Query m_sources, m_listeners, m_cameras;
    Entity m_ear; // who listens
    Vec3 m_earPosition{};
    Array<Entity> m_ended;
    u32 m_frame = 0;
};

} // namespace nt::runtime
