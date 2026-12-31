#include "WaterSync.h"

#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

WaterSync::WaterSync(ecs::World& world, physics::ForceFields& fields, render::Renderer* renderer, const render::Scene* scene) : m_world(world), m_fields(fields), m_renderer(renderer), m_scene(scene) {
    m_all = world.query(ecs::QueryDesc().read<WaterSurface>().read<LocalTransform>());
    m_wakes = world.query(ecs::QueryDesc().read<Wake>().read<LocalTransform>());
}

WaterSync::~WaterSync() {
    if (!m_ready) return;
    m_renderer->removeFeature(&m_water);
    m_water.shutdown();
}

WaterSync::Record& WaterSync::recordOf(Entity entity, const WaterSurface& water) {
    Record& record = m_records.at(entity);
    if (!record.made || !(record.sea == water.sea)) {
        record.made = true;
        record.sea = water.sea;
        makeSea(record.waves, water.sea);
    }
    return record;
}

void WaterSync::sweep() {
    m_records.sweep<WaterSurface, LocalTransform>(m_world, m_all, [&](Record& record) {
        if (record.field != ~0u) m_fields.remove(record.field);
        if (record.drawn != ~0u) m_water.remove(record.drawn);
    });
}

// --- Foam ---------------------------------------------------------------------------------------------------------------------------

void WaterSync::forgetMark(u32 index) {
    m_marks.removeAt(index);
    for (Trail& trail : m_trails.records()) {
        if (trail.mark == index) trail.mark = ~0u;
        else if (trail.mark != ~0u && trail.mark > index) --trail.mark;
    }
}

void WaterSync::foam(const FoamRing& ring) {
    if (m_marks.size() >= render::kMaxFoam) forgetMark(0);
    const Vec2 at{ring.at.x, ring.at.z};
    m_marks.push({.from = at, .to = at, .width = ring.radius, .spreads = ring.spreads, .strength = ring.strength, .seconds = max(ring.seconds, 0.05f), .hollow = ring.hollow});
}

void WaterSync::ring(const WaterRipple& ripple) {
    if (m_ripples.size() >= render::kMaxRings) m_ripples.removeAt(0);
    m_ripples.push({.what = ripple});
}

void WaterSync::leaveWakes(f32 dt) {
    for (u32 i = 0; i < m_ripples.size();) {
        m_ripples[i].age += dt, m_ripples[i].what.at += m_ripples[i].what.drift * dt;
        if (m_ripples[i].age >= m_ripples[i].what.seconds) m_ripples.removeAt(i);
        else ++i;
    }
    for (u32 i = 0; i < m_marks.size();) {
        Mark& mark = m_marks[i];
        mark.ageFrom += dt, mark.ageTo += dt;
        if (mark.ageTo >= mark.seconds) forgetMark(i);
        else ++i;
    }
    if (m_all.count() == 0) return;
    m_wakes.each<const Wake>([&](Entity entity, const Wake& wake) {
        Trail& trail = m_trails.at(entity);
        const Vec3 place = currentWorldTransform(m_world, entity).translation;
        const Vec2 at{place.x, place.z};
        const f32 speed = dt > 0.0f ? length(at - trail.at) / dt : 0.0f;
        trail.at = at;
        f32 surface;
        const bool swims = m_fields.fluidAt(place, surface) && abs(place.y - surface) < 1.6f;
        const f32 strength = wake.strength * saturate(speed / max(wake.speed, 0.1f) * 1.15f - 0.15f);
        if (!swims || speed > 40.0f || strength <= 0.02f) {
            trail.mark = ~0u;
            return;
        }
        // Long pieces, as long as they are straight and even enough
        const f32 longest = max(wake.width * 2.0f, 3.5f);
        if (trail.mark == ~0u || length(at - m_marks[trail.mark].from) > longest) {
            const Vec2 from = trail.mark == ~0u ? at : m_marks[trail.mark].to;
            const f32 age = trail.mark == ~0u ? 0.0f : m_marks[trail.mark].ageTo;
            if (m_marks.size() >= render::kMaxFoam) forgetMark(0);
            trail.mark = m_marks.size();
            m_marks.push({.from = from, .to = at, .width = wake.width, .spreads = wake.spreads, .strength = strength, .seconds = max(wake.seconds, 0.1f), .ageFrom = age, .hollow = wake.hollow});
        }
        Mark& mark = m_marks[trail.mark];
        mark.to = at;
        mark.ageTo = 0.0f;
    });
    m_trails.sweep<Wake, LocalTransform>(m_world, m_wakes, [](Trail&) {});
}

void WaterSync::step(f32 dt) {
    NT_PROFILE_ZONE("water");
    leaveWakes(dt);
    m_all.each<const WaterSurface>([&](Entity entity, const WaterSurface& water) {
        Record& record = recordOf(entity, water);
        if (!water.floats) {
            if (record.field != ~0u) m_fields.remove(record.field);
            record.field = ~0u;
            return;
        }
        const f32 deep = max(water.depth, 0.01f) * 0.5f;
        physics::ForceField field;
        field.type = physics::ForceField::Type::Fluid;
        field.everywhere = false;
        field.volume = physics::Shape::makeBox({water.look.size * 0.5f, deep, water.look.size * 0.5f});
        field.pose.position = currentWorldTransform(m_world, entity).translation - Vec3{0, deep, 0};
        field.density = water.density;
        field.drag = water.drag;
        field.viscosity = water.viscosity;
        field.turningDrag = water.turningDrag;
        field.velocity = water.flow;
        for (u32 i = 0; i < kMaxWaves; ++i) field.waves[i] = record.waves[i];
        if (record.field == ~0u) record.field = m_fields.add(field);
        else m_fields.at(record.field) = field;
    });
    sweep();
}

void WaterSync::show(f32 alpha, f32 stepSeconds, Span<const DryPlace> dry) {
    sweep();
    if (!m_renderer || m_failed) return;
    if (!m_ready) {
        if (m_all.count() == 0 && !(m_scene && m_scene->hasWater())) return;
        if (!m_water.initialize(*m_renderer)) {
            m_failed = true;
            return;
        }
        m_ready = true;
        m_water.shiftOrigin(m_origin); // that the fields have seen
        m_renderer->addFeature(&m_water);
    }
    Array<render::WaterFoam> foam;
    for (const Mark& mark : m_marks) {
        const auto left = [&](f32 age) { return mark.strength * square(saturate(1.0f - age / mark.seconds)); };
        const f32 sign = mark.hollow ? -1.0f : 1.0f;
        foam.push({mark.from, mark.to, sign * (mark.width + mark.spreads * mark.ageFrom), sign * (mark.width + mark.spreads * mark.ageTo), left(mark.ageFrom), left(mark.ageTo)});
    }
    m_water.setFoam(foam.span());
    Array<render::WaterRing> rings;
    for (const Ripple& r : m_ripples) {
        const f32 left = 1.0f - r.age / max(r.what.seconds, 0.05f);
        rings.push({{r.what.at.x, r.what.at.z}, r.what.radius + r.what.spreads * r.age, r.what.strength * left * smoothstep(0.0f, 0.15f, r.age + 0.03f)});
    }
    m_water.setRings(rings.span());
    m_water.setDry(dry);
    // Bodies are shown a little behind the last step, and so are the waves that carry them.
    m_water.setTime(m_fields.time - static_cast<f64>((1.0f - alpha) * stepSeconds));
    m_all.each<const WaterSurface>([&](Entity entity, const WaterSurface& water) {
        Record& record = recordOf(entity, water);
        render::WaterDesc look = water.look;
        look.center = currentWorldTransform(m_world, entity).translation;
        for (u32 i = 0; i < kMaxWaves; ++i) look.waves[i] = record.waves[i];
        if (record.drawn == ~0u) record.drawn = m_water.add(look);
        else m_water.water(record.drawn) = look;
    });
}

void WaterSync::shiftOrigin(Vec3 offset) {
    m_origin += offset;
    const Vec2 aside{offset.x, offset.z};
    for (Mark& mark : m_marks) mark.from -= aside, mark.to -= aside;
    for (Trail& trail : m_trails.records()) trail.at -= aside;
    for (Ripple& r : m_ripples) r.what.at -= offset;
    // (The renderer shifts its features itself, m_water too.)
}

} // namespace nt::runtime
