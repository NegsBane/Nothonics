#include "AnimationSync.h"

#include <Nothonics/Jobs/Jobs.h>

namespace nt::runtime {

using namespace animation;
using ecs::QueryDesc;

namespace {
constexpr u32 kBatch = 4; // characters per job

void setLocal(ecs::World& world, Entity entity, const Transform& value) {
    const LocalTransform* local = world.get<LocalTransform>(entity);
    if (!local || (local->value.translation == value.translation && local->value.rotation == value.rotation && local->value.scale == value.scale)) return;
    world.getMut<LocalTransform>(entity)->value = value;
}
} // namespace

AnimationSync::AnimationSync(ecs::World& world) : m_world(world) {
    m_players = world.query(QueryDesc().write<AnimationPlayer>().without<Animator>());
    m_animators = world.query(QueryDesc().read<Animator>());
    m_faces = world.query(QueryDesc().read<FaceAnimator>());
    m_attachments = world.query(QueryDesc().read<JointAttachment>().read<LocalTransform>().read<ecs::Parent>());
}

AnimationSync::~AnimationSync() {
    for (Record& record : m_records.records()) deleteObject(heapAllocator(), record.machine);
}

StateMachine* AnimationSync::prepareMachine(Record& record, const Animator& animator) {
    if (!animator.skeleton || !animator.graph) return nullptr;
    if (!record.machine || record.graph != animator.graph || record.skeleton != animator.skeleton) {
        deleteObject(heapAllocator(), record.machine);
        record.machine = newObject<StateMachine>(heapAllocator(), *animator.graph, *animator.skeleton);
        record.graph = animator.graph;
        record.skeleton = animator.skeleton;
        record.clip = nullptr;
    }
    record.machine->extractRootMotion = animator.rootMotion;
    return record.machine;
}

StateMachine* AnimationSync::machineOf(Entity entity) {
    const Animator* animator = m_world.get<Animator>(entity);
    return animator ? prepareMachine(m_records.at(entity), *animator) : nullptr;
}

ActionPlayer* AnimationSync::actionsOf(Entity entity) {
    if (!m_world.has<Animator>(entity) && !m_world.has<AnimationPlayer>(entity)) return nullptr;
    Record& record = m_records.at(entity);
    if (!record.actions) record.actions = makeUnique<ActionPlayer>();
    return record.actions.get();
}

Face* AnimationSync::faceOf(Entity entity) {
    const FaceAnimator* animator = m_world.get<FaceAnimator>(entity);
    if (!animator || !animator->rig || (!m_world.has<Animator>(entity) && !m_world.has<AnimationPlayer>(entity))) return nullptr;
    Record& record = m_records.at(entity);
    if (!record.face || record.rig != animator->rig) record.face = makeUnique<Face>(*animator->rig, entity.bits() + 1);
    record.rig = animator->rig;
    return record.face.get();
}

void AnimationSync::overlay(Entity entity, const Clip& clip, f32 time, f32 weight) {
    if (weight <= 0.0f || (!m_world.has<Animator>(entity) && !m_world.has<AnimationPlayer>(entity))) return;
    m_records.at(entity).overlays.push(Record::Overlay{&clip, time, weight});
}

// Root motion: turns the entity, and moves it or makes its Character walk.
void AnimationSync::moveByAnimation(Record& record) {
    LocalTransform* local = record.dt > 0.0f ? m_world.getMut<LocalTransform>(record.entity) : nullptr;
    if (!local) return;
    const Transform base = record.machine && record.rootMotion ? record.machine->rootMotion() : Transform{};
    const Transform motion = record.actions ? record.actions->rootMotion(base) : base;
    const Vec3 moved = local->value.rotation.rotate(motion.translation * local->value.scale);
    if (Character* character = m_world.getMut<Character>(record.entity)) {
        character->velocity = Vec3{moved.x, 0.0f, moved.z} / record.dt;
    } else {
        local->value.translation += moved;
    }
    local->value.rotation = normalize(local->value.rotation * motion.rotation);
}

void AnimationSync::update(f32 dt) {
    m_players.eachChunk([&](ecs::ChunkView& chunk) {
        const AnimationPlayer* players = chunk.read<AnimationPlayer>();
        for (u32 row = 0; row < chunk.count(); ++row) {
            const AnimationPlayer& player = players[row];
            Record& record = m_records.at(chunk.entity(row));
            if (record.machine) {
                deleteObject(heapAllocator(), record.machine);
                record.machine = nullptr;
                record.graph = nullptr;
            }
            const bool changed = record.skeleton != player.skeleton || record.clip != player.clip || record.to != player.time;
            record.skeleton = player.skeleton;
            record.clip = player.clip;
            record.dt = dt;
            record.from = record.to = player.time;
            const bool advances = player.playing && player.clip && dt > 0.0f && player.speed != 0.0f;
            record.dirty |= changed || advances || m_world.has<PoseModifier>(record.entity);
            if (!advances) continue;
            AnimationPlayer& written = *chunk.writeRow<AnimationPlayer>(row);
            record.to = player.time + dt * player.speed;
            const f32 duration = player.clip->duration;
            if (player.clip->loops) {
                written.time = player.clip->wrap(record.to);
            } else {
                record.to = clamp(record.to, 0.0f, duration);
                written.time = record.to;
                written.playing = player.speed > 0.0f ? record.to < duration : record.to > 0.0f;
            }
        }
    });
    m_animators.each<const Animator>([&](Entity entity, const Animator& animator) {
        Record& record = m_records.at(entity);
        prepareMachine(record, animator);
        record.dt = dt * animator.speed;
        record.rootMotion = animator.rootMotion;
        record.dirty = true;
    });
    if (m_records.records().size() != m_players.count() + m_animators.count()) {
        m_records.removeIf([&](const Record& record) { return !m_world.has<AnimationPlayer>(record.entity) && !m_world.has<Animator>(record.entity); },
                           [](Record& record) { deleteObject(heapAllocator(), record.machine); });
    }

    // What lies over the animations
    m_faces.each<>([&](Entity entity) {
        Face* face = faceOf(entity);
        if (!face) return;
        const f32 time = face->speaking() && voiceTime ? voiceTime(entity) : -1.0f;
        if (time >= 0.0f) face->setSpeechTime(time);
        face->update(dt);
        m_records.find(entity)->dirty = true;
    });
    for (Record& record : m_records.records()) {
        const bool lies = !record.overlays.empty() || (record.actions && record.actions->active());
        record.dirty = record.dirty || lies || record.covered;
        record.covered = lies; // once more without it
        if (record.face && !m_world.has<FaceAnimator>(record.entity)) record.face.reset();
    }

    // Poses
    Array<Record>& records = m_records.records();
    jobs::parallelFor(records.size(), kBatch, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            Record& record = records[i];
            if (!record.dirty || !record.skeleton) continue;
            const auto onEvent = [&](const ClipEvent& event) { record.events.push(AnimationEvent{record.entity, event.name, event.value}); };
            if (record.machine) {
                record.machine->update(record.dt, record.pose, onEvent);
            } else if (record.clip) {
                record.clip->sample(record.clip->wrap(record.to), *record.skeleton, record.pose);
                if (record.from != record.to) record.clip->eventsBetween(record.from, record.to, onEvent);
            } else {
                record.pose = record.skeleton->restPose();
            }
            if (record.actions) record.actions->update(record.machine ? record.dt : dt, *record.skeleton, record.pose, onEvent);
            for (const Record::Overlay& overlay : record.overlays) {
                Pose pose;
                pose.morphs.resize(record.pose.morphs.size());
                overlay.clip->sample(overlay.time, *record.skeleton, pose);
                blend(record.pose, pose, overlay.weight, record.pose);
            }
            record.overlays.clear();
        }
    });
    // What reaches beyond one character
    for (u32 i = 0; i < records.size(); ++i) {
        Record& record = records[i];
        if (!record.dirty || !record.skeleton) continue;
        bool moves = record.machine && record.rootMotion;
        if (record.actions) {
            moves = moves || record.actions->moves();
            for (const ActionPlayer::End& end : record.actions->ended()) m_world.send(ActionEnded{record.entity, end.id, end.interrupted});
        }
        if (moves) moveByAnimation(record);
        if (record.face) record.face->apply(*record.skeleton, currentWorldTransform(m_world, record.entity), record.pose);
        const PoseModifier* modifier = m_world.get<PoseModifier>(record.entity);
        if (modifier && modifier->function) modifier->function(m_world, record.entity, *record.skeleton, record.pose.joints.span(), modifier->user);
        for (const AnimationEvent& event : record.events) m_world.send(event);
        record.events.clear();
        if (!record.machine && record.clip) record.to = record.clip->loops ? record.clip->wrap(record.to) : record.to;
    }
    jobs::parallelFor(records.size(), kBatch, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            Record& record = records[i];
            if (!record.dirty || !record.skeleton) continue;
            record.model.resize(record.pose.joints.size());
            record.skinning.resize(record.pose.joints.size());
            localToModel(*record.skeleton, record.pose.joints.span(), record.model.span());
            skinningMatrices(*record.skeleton, record.model.span(), record.skinning.span());
        }
    });
    for (Record& record : records) {
        if (!record.dirty || !record.skeleton) continue;
        record.dirty = false;
        const JointEntities* joints = m_world.get<JointEntities>(record.entity);
        if (!joints) continue;
        const u32 count = min(joints->entities.size(), record.pose.joints.size());
        for (u32 j = 0; j < count; ++j) {
            if (!joints->entities[j].isNull()) setLocal(m_world, joints->entities[j], record.pose.joints[j]);
        }
    }
    m_attachments.each<const JointAttachment, const ecs::Parent>([&](Entity entity, const JointAttachment& attachment, const ecs::Parent& parent) {
        const Record* record = m_records.find(parent.entity);
        if (record && attachment.joint < record->model.size()) setLocal(m_world, entity, record->model[attachment.joint] * attachment.offset);
    });
}

} // namespace nt::runtime
