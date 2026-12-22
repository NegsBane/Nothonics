#include <Nothonics/AI/Perception.h>
#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::ai {
namespace {

template <typename Id>
void removeFrom(Array<Id>& order, Id id) {
    for (u32 i = 0; i < order.size(); ++i) {
        if (order[i] == id) {
            order.removeAt(i);
            return;
        }
    }
}

} // namespace

ObserverId Perception::addObserver(const ObserverDesc& desc) {
    const ObserverId id = m_observers.emplace();
    m_observers.get(id)->desc = desc;
    m_observerOrder.push(id);
    return id;
}

void Perception::removeObserver(ObserverId id) {
    if (m_observers.remove(id)) removeFrom(m_observerOrder, id);
}

ObserverDesc* Perception::observer(ObserverId id) {
    Observer* observer = m_observers.get(id);
    return observer ? &observer->desc : nullptr;
}

void Perception::moveObserver(ObserverId id, Vec3 eyes, Vec3 forward) {
    if (Observer* observer = m_observers.get(id)) {
        observer->eyes = eyes;
        if (const f32 size = length(forward); size > 1e-6f) observer->forward = forward / size;
    }
}

TargetId Perception::addTarget(const TargetDesc& desc) {
    const TargetId id = m_targets.emplace();
    m_targets.get(id)->desc = desc;
    m_targetOrder.push(id);
    return id;
}

void Perception::removeTarget(TargetId id) {
    if (!m_targets.remove(id)) return;
    removeFrom(m_targetOrder, id);
    for (const ObserverId observer : m_observerOrder) {
        Array<Percept>& percepts = m_observers.get(observer)->percepts;
        for (u32 i = percepts.size(); i-- > 0;) {
            if (percepts[i].target == id) percepts.removeAt(i);
        }
    }
}

TargetDesc* Perception::target(TargetId id) {
    Target* target = m_targets.get(id);
    return target ? &target->desc : nullptr;
}

void Perception::moveTarget(TargetId id, Vec3 position) {
    Target* target = m_targets.get(id);
    if (!target) return;
    target->position = position;
    if (!target->placed) target->before = position;
    target->placed = true;
}

void Perception::makeNoise(Vec3 position, f32 radius, TargetId source, u32 group) {
    if (const Target* target = m_targets.get(source)) group = target->desc.group;
    m_noises.push({position, radius, source, group});
}

void Perception::tell(ObserverId id, TargetId target, Vec3 position) { m_told.push({PerceptionEvent::Kind::Heard, id, target, position}); }

Percept& Perception::perceptOf(Observer& observer, TargetId target) {
    for (Percept& percept : observer.percepts) {
        if (percept.target == target) return percept;
    }
    Percept& percept = observer.percepts.emplace();
    percept.target = target;
    return percept;
}

void Perception::look(ObserverId id, Observer& observer, f32 dt, FunctionRef<bool(Vec3, Vec3)> isBlocked, u32& rays) {
    const ObserverDesc& desc = observer.desc;
    const f32 edge = cos(clamp(desc.viewAngle * 0.5f, 0.0f, 180.0f) * kDegreesToRadians);
    for (const TargetId targetId : m_targetOrder) {
        const Target& target = *m_targets.get(targetId);
        if ((desc.detects & target.desc.group) == 0 || !target.placed || target.desc.visibility <= 0.0f) continue;
        const Vec3 way = target.position - observer.eyes;
        const f32 distance = length(way), range = desc.sight * min(target.desc.visibility, 1.0f);
        if (distance > max(range, desc.nearby)) continue;
        if (distance > desc.nearby && dot(way, observer.forward) < edge * distance) continue;
        if (rays == 0) continue; // (observers that begin next time come first then)
        --rays;
        if (isBlocked(observer.eyes, target.position)) continue;
        Percept& percept = perceptOf(observer, targetId);
        percept.visible = true;
        percept.sense = Sense::Sight;
        percept.position = target.position;
        percept.velocity = target.velocity;
        percept.age = 0.0f;
        // Four times as fast directly in front of it.
        const f32 near = 1.0f - saturate(distance / max(range, 1e-3f));
        const f32 speed = (1.0f + 3.0f * near) * target.desc.visibility / max(desc.reactionTime, 1e-3f);
        percept.awareness = desc.reactionTime <= 0.0f ? 1.0f : min(percept.awareness + speed * dt, 1.0f);
        if (percept.awareness >= 1.0f && !percept.noticed) {
            percept.noticed = true;
            m_events.push({PerceptionEvent::Kind::Noticed, id, targetId, percept.position});
        }
    }
}

void Perception::hear(ObserverId id, Observer& observer, FunctionRef<bool(Vec3, Vec3)> isBlocked, u32& rays) {
    const auto notice = [&](TargetId target, Vec3 position, f32 loudness) {
        Percept& percept = perceptOf(observer, target);
        if (percept.visible) return; // it knows better
        percept.sense = Sense::Hearing;
        percept.position = position;
        percept.age = 0.0f;
        percept.awareness = min(max(percept.awareness, 0.25f) + loudness, 1.0f);
        m_events.push({PerceptionEvent::Kind::Heard, id, target, position});
        if (percept.awareness >= 1.0f && !percept.noticed) {
            percept.noticed = true;
            m_events.push({PerceptionEvent::Kind::Noticed, id, target, position});
        }
    };
    for (const Noise& noise : m_noises) {
        if ((observer.desc.detects & noise.group) == 0) continue;
        const f32 distance = length(noise.position - observer.eyes);
        f32 radius = noise.radius * observer.desc.hearing;
        if (distance > radius) continue;
        if (distance > radius * 0.5f) { // near enough to be heard through a wall, otherwise
            if (rays == 0) continue;
            --rays;
            if (isBlocked(observer.eyes, noise.position)) continue;
        }
        notice(noise.source, noise.position, 1.0f - distance / radius);
    }
    for (const PerceptionEvent& told : m_told) {
        if (told.observer == id) notice(told.target, told.position, 1.0f);
    }
}

void Perception::update(f32 dt, FunctionRef<bool(Vec3 from, Vec3 to)> isBlocked, u32 maxRays) {
    m_events.clear();
    for (const TargetId id : m_targetOrder) {
        Target& target = *m_targets.get(id);
        if (dt > 0.0f) target.velocity = (target.position - target.before) / dt;
        target.before = target.position;
    }
    u32 rays = maxRays;
    const u32 count = m_observerOrder.size();
    u32 looked = 0;
    for (u32 i = 0; i < count; ++i) {
        const ObserverId id = m_observerOrder[(m_next + i) % count];
        Observer& observer = *m_observers.get(id);
        struct Before {
            TargetId target;
            bool visible;
        };
        Array<Before> before;
        // Without rays left, it goes on seeing what it saw.
        const bool looks = rays > 0;
        for (Percept& percept : observer.percepts) {
            before.push({percept.target, percept.visible});
            if (looks) percept.visible = false;
        }
        if (looks) {
            look(id, observer, dt, isBlocked, rays);
            if (rays > 0 || looked == 0) ++looked;
        }
        hear(id, observer, isBlocked, rays);
        for (const Before& b : before) {
            const Percept& percept = perceptOf(observer, b.target);
            if (b.visible && !percept.visible && percept.noticed) m_events.push({PerceptionEvent::Kind::LostSight, id, b.target, percept.position});
        }
        for (u32 p = observer.percepts.size(); p-- > 0;) {
            Percept& percept = observer.percepts[p];
            if (percept.visible || percept.age == 0.0f) {
                if (!percept.visible) percept.age += dt;
                continue;
            }
            percept.age += dt;
            percept.awareness -= dt / max(observer.desc.forgetTime, 1e-3f);
            if (percept.awareness > 0.0f) continue;
            if (percept.noticed) m_events.push({PerceptionEvent::Kind::Forgotten, id, percept.target, percept.position});
            observer.percepts.removeAt(p);
        }
        sort(observer.percepts.span(), [](const Percept& a, const Percept& b) {
            if (a.noticed != b.noticed) return a.noticed;
            if (a.visible != b.visible) return a.visible;
            return a.awareness != b.awareness ? a.awareness > b.awareness : a.target.index < b.target.index;
        });
    }
    if (count > 0) m_next = (m_next + looked) % count;
    m_noises.clear();
    m_told.clear();
}

Span<const Percept> Perception::percepts(ObserverId id) const {
    const Observer* observer = m_observers.get(id);
    return observer ? observer->percepts.span() : Span<const Percept>();
}

const Percept* Perception::best(ObserverId id) const {
    const Span<const Percept> all = percepts(id);
    return !all.empty() && all[0].noticed ? &all[0] : nullptr;
}

void Perception::shift(Vec3 offset) {
    for (const ObserverId id : m_observerOrder) {
        Observer& observer = *m_observers.get(id);
        observer.eyes += offset;
        for (Percept& percept : observer.percepts) percept.position += offset;
    }
    for (const TargetId id : m_targetOrder) {
        Target& target = *m_targets.get(id);
        target.position += offset;
        target.before += offset;
    }
    for (Noise& noise : m_noises) noise.position += offset;
    for (PerceptionEvent& told : m_told) told.position += offset;
}

} // namespace nt::ai
