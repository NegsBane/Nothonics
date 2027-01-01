#include <Nothonics/Characters/Mount.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

bool Mount::reachable(const Person& person, f32 reach) const {
    if (!m_animal || m_rider || person.sits() || m_animal->doing() == Creature::Act::Dead) return false;
    const Vec3 off = person.feet() - m_animal->feet();
    return length(Vec3{off.x, 0, off.z}) < m_animal->radius() + reach && abs(off.y) < 1.2f;
}

void Mount::getOn(Person& person) {
    if (m_rider || !m_animal) return;
    m_rider = &person;
    m_speed = 0.0f;
    // Wide backs push the knees apart
    // Short legs lie across the back instead of hanging beside it, and whoever has them sits a little higher
    const Lengths& lengths = person.lengths();
    const f32 wide = m_animal->kit().rig.radius * m_animal->size() / (person.size() * lengths.legs()), higher = lengths.usual ? 0.0f : 0.2f * clamp(wide - 0.4f, 0.0f, 0.6f);
    person.astride = clamp(0.3f + 1.45f * wide, 0.35f, lengths.usual ? 1.05f : 1.4f);
    person.saddle = m_animal->kit().rig.radius * m_animal->size();
    person.sitOn(m_animal->body, 0, m_animal->kit().rig.saddle + Vec3{0, (0.09f * person.size() + higher) / m_animal->size(), 0}, m_animal->size());
}

void Mount::getOff() {
    if (!m_rider) return;
    Person& person = *m_rider;
    m_rider = nullptr;
    // To the left, as one does, or else where nothing is in the way
    const Vec3 feet = m_animal->feet(), ahead = m_animal->facing(), left{ahead.z, 0, -ahead.x};
    runtime::Engine& engine = *m_animal->engine();
    physics::QueryFilter filter;
    filter.ignore = engine.bodyOf(m_animal->entity);
    const f32 far = m_animal->radius() + person.radius() + 0.12f;
    Vec3 to = feet + left * far;
    const Vec3 ways[] = {left, -left, -ahead, ahead};
    for (const Vec3 way : ways) {
        physics::RayHit hit;
        if (engine.physics().raycast(feet + Vec3{0, 0.9f, 0}, way, far + person.radius(), hit, filter)) continue;
        to = feet + way * far;
        break;
    }
    person.standUp(to + Vec3{0, 0.05f, 0}, m_animal->yaw);
}

void Mount::ride(Vec3 wanted, bool gallops, bool jumps, f32 dt) {
    if (!m_animal) return;
    Creature& animal = *m_animal;
    const f32 much = min(length(wanted), 1.0f), scale = sqrt(animal.size());
    gallops &= wind > 0.02f && much > 0.4f;
    const f32 goal = (gallops ? speeds.gallop : much > 0.6f ? speeds.trot : much > 0.05f ? speeds.walk : 0.0f) * scale;
    m_speed += clamp(goal - m_speed, -9.0f * dt, (gallops ? 5.0f : 4.0f) * dt);
    wind = clamp(wind + (m_speed > speeds.trot * scale + 1.0f ? -0.055f : 0.09f) * dt, 0.0f, 1.0f);
    const f32 toYaw = much > 0.05f ? atan2(-wanted.x, -wanted.z) : animal.yaw;
    // It goes where its nose is, and slows down for sharp turns
    const f32 off = abs(wrapAngle(toYaw - animal.yaw));
    animal.turns = speeds.turn * (1.0f - 0.45f * saturate(m_speed / (speeds.gallop * scale)));
    animal.agility = 16.0f;
    animal.walk(animal.facing() * (m_speed * (1.0f - 0.6f * saturate((off - 0.5f) / 2.0f))), toYaw, dt);
    if (jumps) animal.jump(speeds.jump * scale);
}

void Mount::stand(f32 dt) {
    if (!m_animal || m_rider) return;
    m_speed = 0.0f;
    wind = min(wind + 0.12f * dt, 1.0f);
    m_animal->walk({}, m_animal->yaw, dt);
}

} // namespace nt::characters
