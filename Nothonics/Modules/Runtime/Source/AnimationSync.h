#pragma once

#include "EntityTable.h"

#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

// Plays the animations of AnimationPlayers and Animators.
class AnimationSync {
public:
    explicit AnimationSync(ecs::World& world);
    ~AnimationSync();

    void update(f32 dt);

    struct Record {
        Entity entity;
        const animation::Skeleton* skeleton = nullptr;
        const animation::Clip* clip = nullptr; // of an AnimationPlayer
        f32 from = 0.0f, to = 0.0f;            // running times passed in this update
        animation::StateMachine* machine = nullptr; // of an Animator
        const animation::AnimationGraph* graph = nullptr;
        f32 dt = 0.0f;
        bool rootMotion = false;
        bool dirty = true; // the pose has to be computed
        bool covered = false; // there was something over the animation in the last frame
        animation::Pose pose;
        Array<Transform> model;  // joints relative to the entity
        Array<Mat4> skinning;
        Array<AnimationEvent> events;
        UniquePtr<animation::ActionPlayer> actions; // on demand
        UniquePtr<animation::Face> face;
        const animation::FaceRig* rig = nullptr;
        struct Overlay {
            const animation::Clip* clip;
            f32 time, weight;
        };
        Array<Overlay> overlays; // of cutscenes, for this frame
    };
    const Record* find(Entity entity) const { return m_records.find(entity); }
    // Created on demand, so that parameters can be set at once. Null without an Animator.
    animation::StateMachine* machineOf(Entity entity);

    // Null without an animation.
    animation::ActionPlayer* actionsOf(Entity entity);
    animation::Face* faceOf(Entity entity);
    // Over the pose of the next update only.
    void overlay(Entity entity, const animation::Clip& clip, f32 time, f32 weight);
    // Where the voice of an entity is, seconds; negative: silent.
    Delegate<f32(Entity)> voiceTime;

private:
    animation::StateMachine* prepareMachine(Record& record, const Animator& animator);
    void moveByAnimation(Record& record);

    ecs::World& m_world;
    EntityTable<Record> m_records;
    ecs::Query m_players, m_animators, m_attachments, m_faces;
};

} // namespace nt::runtime
