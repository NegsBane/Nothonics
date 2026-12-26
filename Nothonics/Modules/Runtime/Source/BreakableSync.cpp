#include "BreakableSync.h"

#include <Nothonics/Core/Profiler.h>

namespace nt::runtime {

using ecs::QueryDesc;
using physics::BodyId;
using physics::Pose;

bool BreakableModel::build(render::Scene* scene, const geometry::Mesh& mesh, const geometry::FractureSettings& settings, Span<const render::MaterialId> materials) {
    geometry::Fracture broken;
    geometry::Mesh whole = mesh;
    if (!geometry::fractureMesh(mesh, settings, broken) || !prepare(move(broken), move(whole))) return false;
    show(scene, materials);
    return true;
}

bool BreakableModel::build(render::Scene* scene, Span<const geometry::FracturePart> parts, const geometry::FractureSettings& settings, f32 gap, Span<const render::MaterialId> materials) {
    geometry::Fracture broken;
    geometry::Mesh whole;
    if (!geometry::assembleFracture(parts, settings, gap, broken, &whole) || !prepare(move(broken), move(whole))) return false;
    show(scene, materials);
    return true;
}

bool BreakableModel::prepare(geometry::Fracture&& broken, geometry::Mesh&& whole) {
    if (!m_data.build(broken)) return false;
    m_wholeShape = move(whole);
    geometry::mergeSubmeshes(m_wholeShape); // thirty boards of one wood are drawn at once
    m_pieceShapes.clear();
    for (geometry::FracturePiece& piece : broken.pieces) m_pieceShapes.push(move(piece.mesh));
    return true;
}

void BreakableModel::show(render::Scene* scene, Span<const render::MaterialId> materials) {
    const geometry::Mesh whole = move(m_wholeShape);
    const Array<geometry::Mesh> pieces = move(m_pieceShapes);
    m_wholeShape = {}, m_pieceShapes = {};
    if (!scene) return;
    m_materials.clear();
    for (const render::MaterialId material : materials) m_materials.push(material);
    m_whole = scene->addMesh(whole, "Breakable");
    m_pieces.clear();
    for (const geometry::Mesh& piece : pieces) m_pieces.push(scene->addMesh(piece, "Piece"));
}

void BreakableModel::release(render::Scene& scene) {
    if (m_whole != render::kInvalidMesh) scene.meshes().remove(m_whole);
    for (const render::MeshId mesh : m_pieces) {
        if (mesh != render::kInvalidMesh) scene.meshes().remove(mesh);
    }
    m_whole = render::kInvalidMesh;
    m_pieces.clear();
}

BreakableSync::BreakableSync(ecs::World& world, physics::World& physics) : m_world(world), m_physics(physics) {
    m_all = world.query(QueryDesc().read<Breakable>().read<LocalTransform>());
    m_changed = world.query(QueryDesc().changed<Breakable>().read<LocalTransform>());
}

physics::Destructible* BreakableSync::find(Entity entity) {
    Record* record = m_records.find(entity);
    return record ? record->thing.get() : nullptr;
}

Entity BreakableSync::entityOf(BodyId body) const {
    if (!m_physics.alive(body)) return Entity::null();
    const u64 owner = m_physics.body(body).userData; // the entity, if it is one of these
    for (const Record& record : m_records.records()) {
        if (!record.thing || record.entity.bits() != owner) continue;
        for (u32 g = 0; g < record.thing->groupCount(); ++g) {
            if (record.thing->group(g).body == body) return record.entity;
        }
    }
    return Entity::null();
}

void BreakableSync::place(Entity entity, const Transform& world) {
    LocalTransform* transform = m_world.getMut<LocalTransform>(entity);
    if (!transform) return;
    const Entity parent = ecs::parentOf(m_world, entity);
    const Transform local = parent.isNull() ? world : inverse(currentWorldTransform(m_world, parent)) * world;
    transform->value.translation = local.translation;
    transform->value.rotation = local.rotation;
}

void BreakableSync::beforeStep() {
    const auto release = [&](Record& record) {
        for (const Piece& piece : record.pieces) {
            if (m_world.alive(piece.entity)) m_world.destroy(piece.entity);
        }
        record.pieces.clear();
        record.thing.reset();
    };
    Array<Entity> changed;
    m_changed.each<>([&](Entity entity) { changed.push(entity); });
    for (const Entity entity : changed) {
        const Breakable breakable = *m_world.get<Breakable>(entity);
        Record& record = m_records.at(entity);
        if (record.thing && record.model == breakable.model) continue; // settings are read when it is made
        release(record);
        record.model = breakable.model;
        if (!breakable.model) continue;
        const Transform at = currentWorldTransform(m_world, entity);
        physics::DestructibleDesc desc = breakable.desc;
        desc.pose = Pose{at.translation, at.rotation};
        desc.userData = entity.bits();
        record.thing = makeUnique<physics::Destructible>(m_physics, breakable.model->data(), desc);
        record.previous = record.current = at;
        record.written = m_world.get<LocalTransform>(entity)->value;
        if (breakable.model->whole() != render::kInvalidMesh) {
            MeshRenderer mesh;
            mesh.mesh = breakable.model->whole();
            for (const render::MaterialId material : breakable.materials.empty() ? breakable.model->materials() : breakable.materials) mesh.materials.push(material);
            m_world.add<MeshRenderer>(entity, move(mesh));
        }
    }
    m_records.sweep<Breakable, LocalTransform>(m_world, m_all, release);
    // Moved by the game, as long as it is whole
    for (Record& record : m_records.records()) {
        const Transform& local = m_world.get<LocalTransform>(record.entity)->value;
        if (!record.thing || record.thing->groupCount() != 1 || !record.pieces.empty()) continue;
        if (local.translation == record.written.translation && local.rotation == record.written.rotation) continue;
        const Transform at = currentWorldTransform(m_world, record.entity);
        m_physics.setPose(record.thing->group(0).body, Pose{at.translation, at.rotation});
        record.previous = record.current = at;
        record.written = local;
    }
}

void BreakableSync::breakUp(Record& record) {
    if (MeshRenderer* mesh = m_world.getMut<MeshRenderer>(record.entity)) mesh->visible = false;
    const Breakable* const breakable = m_world.get<Breakable>(record.entity);
    const Array<render::MaterialId> materials = breakable && !breakable->materials.empty() ? breakable->materials : record.model->materials();
    for (u32 i = 0; i < record.model->data().pieces().size(); ++i) {
        Piece piece;
        const Pose pose = record.thing->piecePose(i);
        piece.previous = piece.current = Transform{pose.position, pose.rotation, Vec3{1, 1, 1}};
        piece.entity = makePiece(record, i, materials.span());
        record.pieces.push(piece);
    }
}

Entity BreakableSync::makePiece(const Record& record, u32 index, Span<const render::MaterialId> materials) {
    const Pose pose = record.thing->piecePose(index);
    const Entity entity = m_world.create(LocalTransform{Transform{pose.position, pose.rotation, Vec3{1, 1, 1}}}, BreakablePiece{record.entity, index});
    if (record.model->piece(index) != render::kInvalidMesh) {
        MeshRenderer mesh;
        mesh.mesh = record.model->piece(index);
        for (const render::MaterialId material : materials) mesh.materials.push(material);
        m_world.add<MeshRenderer>(entity, move(mesh));
    }
    return entity;
}

u32 BreakableSync::mend(Entity whole, Span<const u32> pieces, Span<const render::MaterialId> materials) {
    Record* const record = m_records.find(whole);
    if (!record || !record->thing || record->pieces.empty()) return 0;
    Array<u32> away;
    for (const u32 i : pieces) {
        if (i < record->pieces.size() && record->thing->groupOf(i) != 0) away.push(i);
    }
    const u32 back = record->thing->mend(away.span());
    const Breakable* const breakable = m_world.get<Breakable>(whole);
    const Array<render::MaterialId> usual = breakable && !breakable->materials.empty() ? breakable->materials : record->model->materials();
    for (const u32 i : away) {
        if (record->thing->groupOf(i) != 0) continue;
        Piece& piece = record->pieces[i];
        if (piece.entity.isNull() || !m_world.alive(piece.entity)) piece.entity = makePiece(*record, i, usual.span());
        const Pose pose = record->thing->piecePose(i);
        piece.previous = piece.current = Transform{pose.position, pose.rotation, Vec3{1, 1, 1}};
        if (MeshRenderer* const mesh = materials.empty() ? nullptr : m_world.getMut<MeshRenderer>(piece.entity)) {
            mesh->materials.clear();
            for (const render::MaterialId material : materials) mesh->materials.push(material);
        }
    }
    return back;
}

void BreakableSync::afterStep(f32 dt) {
    NT_PROFILE_ZONE("breakables");
    for (Record& record : m_records.records()) {
        if (!record.thing) continue;
        physics::Destructible& thing = *record.thing;
        const bool first = record.pieces.empty();
        const bool broke = thing.update(dt);
        if (first && thing.groupCount() != 1) breakUp(record);
        if (broke) m_world.send(BreakEvent{record.entity, thing.groupCount(), first && !record.pieces.empty()});
        for (u32 i = 0; i < record.pieces.size(); ++i) {
            Piece& piece = record.pieces[i];
            if (piece.entity.isNull()) continue;
            if (thing.groupOf(i) == physics::Destructible::kGone) {
                if (m_world.alive(piece.entity)) m_world.destroy(piece.entity);
                piece.entity = {};
                continue;
            }
            const Pose pose = thing.piecePose(i);
            piece.previous = piece.current;
            piece.current = Transform{pose.position, pose.rotation, Vec3{1, 1, 1}};
        }
        if (thing.groupCount() == 0) continue;
        const Pose pose = m_physics.pose(thing.group(0).body);
        record.previous = record.current;
        record.current.translation = pose.position;
        record.current.rotation = pose.rotation;
        if (record.previous.translation == pose.position && record.previous.rotation == pose.rotation) continue;
        place(record.entity, record.current);
        record.written = m_world.get<LocalTransform>(record.entity)->value;
    }
}

bool BreakableSync::shownAt(Entity entity, f32 alpha, Transform& out) const {
    const Record* const record = m_records.find(entity);
    if (!record || !record->thing || !(out.translation == record->written.translation)) return false;
    out.translation = lerp(record->previous.translation, record->current.translation, alpha);
    out.rotation = slerp(record->previous.rotation, record->current.rotation, alpha);
    return true;
}

Entity BreakableSync::pieceOf(Entity whole, u32 index) const {
    const Record* const record = m_records.find(whole);
    return record && index < record->pieces.size() ? record->pieces[index].entity : Entity{};
}

void BreakableSync::restore() {
    for (Record& record : m_records.records()) {
        if (!record.shown) continue;
        record.shown = false;
        if (LocalTransform* const at = m_world.alive(record.entity) ? m_world.getMut<LocalTransform>(record.entity) : nullptr) at->value = record.saved;
    }
}

void BreakableSync::show(f32 alpha) {
    for (Record& record : m_records.records()) {
        // The whole, for all that is fixed to it
        const LocalTransform* const whole = m_world.alive(record.entity) ? m_world.get<LocalTransform>(record.entity) : nullptr;
        if (whole && record.thing && !record.shown && whole->value.translation == record.written.translation && whole->value.rotation == record.written.rotation &&
            !(record.previous.translation == record.current.translation && record.previous.rotation == record.current.rotation)) {
            record.saved = whole->value;
            Transform at = record.current;
            at.translation = lerp(record.previous.translation, record.current.translation, alpha);
            at.rotation = slerp(record.previous.rotation, record.current.rotation, alpha);
            place(record.entity, at);
            record.shown = true;
        }
        for (const Piece& piece : record.pieces) {
            if (piece.entity.isNull() || !m_world.alive(piece.entity)) continue;
            const LocalTransform* now = m_world.get<LocalTransform>(piece.entity);
            const bool rests = piece.previous.translation == piece.current.translation && piece.previous.rotation == piece.current.rotation;
            const Vec3 at = rests ? piece.current.translation : lerp(piece.previous.translation, piece.current.translation, alpha);
            const Quat turn = rests ? piece.current.rotation : slerp(piece.previous.rotation, piece.current.rotation, alpha);
            if (!now || (now->value.translation == at && now->value.rotation == turn)) continue;
            Transform& value = m_world.getMut<LocalTransform>(piece.entity)->value;
            value.translation = at;
            value.rotation = turn;
        }
    }
}

void BreakableSync::shiftOrigin(Vec3 offset) {
    for (Record& record : m_records.records()) {
        record.previous.translation -= offset;
        record.current.translation -= offset;
        if (ecs::parentOf(m_world, record.entity).isNull()) record.written.translation -= offset;
        for (Piece& piece : record.pieces) {
            piece.previous.translation -= offset;
            piece.current.translation -= offset;
        }
    }
}

} // namespace nt::runtime
