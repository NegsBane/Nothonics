#include <Nothonics/Packs/Seafaring/Captain.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::seafaring {

namespace {
Vec2 flat(const Ship& ship) { return {ship.place().translation.x, ship.place().translation.z}; }
f32 yawOf(Vec2 way) { return atan2(-way.x, -way.y); }
} // namespace

void Captain::command(Ship& ship, const Ship* enemy, Vec3 wind, f32 dt) {
    if (!ship.exists() || ship.sunk()) return;
    const Vec2 at = flat(ship);
    const f32 yaw = ship.yaw();
    f32 course = yaw;
    f32 away = 1e9f;
    const bool fights = enemy && enemy->exists() && !enemy->sunk();
    if (fights) {
        const Vec2 to = flat(*enemy) - at;
        away = length(to);
        const f32 bearing = yawOf(to);
        // Straight at it from afar, side by side at the right distance, and off when it is too near
        const f32 off = away > range ? kHalfPi * (1.0f - saturate((away - range) / range)) : lerp(2.1f, kHalfPi, saturate(away / range));
        const f32 left = bearing + off, right = bearing - off;
        course = abs(wrapAngle(left - yaw)) < abs(wrapAngle(right - yaw)) ? left : right;
    } else {
        const Vec2 to = home - at;
        course = length(to) > 60.0f ? yawOf(to) : yaw + 0.25f;
    }
    // Nobody sails into the wind: along it, to the side that is nearer
    if (length(Vec2{wind.x, wind.z}) > 0.5f) {
        const f32 against = yawOf(Vec2{-wind.x, -wind.z});
        const f32 off = wrapAngle(course - against);
        constexpr f32 kNearest = 0.95f;
        if (abs(off) < kNearest) course = against + (wrapAngle(yaw - against) >= 0.0f ? kNearest : -kNearest);
    }
    // Land ahead: along the shore
    for (const Shoal& shoal : shoals) {
        const Vec2 to = shoal.at - at;
        const f32 off = length(to), near = off - shoal.radius;
        if (near > 70.0f) continue;
        const f32 bearing = yawOf(to), open = near < 0.0f ? kPi * 0.75f : lerp(kHalfPi * 1.15f, asin(min(shoal.radius / max(off, 1.0f), 1.0f)), saturate(near / 70.0f));
        const f32 turned = wrapAngle(course - bearing);
        if (abs(turned) < open) course = bearing + (wrapAngle(yaw - bearing) >= 0.0f ? open : -open);
    }
    m_course = course;
    // The rudder gives way before it is there, so that the ship does not swing past
    const f32 error = wrapAngle(course - yaw);
    ship.orders.wheel = clamp(error * 1.8f - ship.spin() * 5.0f, -1.0f, 1.0f);
    ship.orders.trims = true;
    ship.orders.set = fights && away < range * 0.6f ? 0.6f : 1.0f;

    m_wait -= dt;
    if (!fires || !fights || m_wait > 0.0f || away > farthest) return;
    const u32 first = m_random.nextU32() % kGuns;
    for (u32 k = 0; k < kGuns; ++k) {
        const u32 gun = (first + k) % kGuns;
        if (!ship.ready(gun)) continue;
        const f32 miss = (1.0f - skill) * away * 0.06f;
        const Vec3 spot = enemy->toWorld({0, 0.4f, -6.0f + 12.0f * m_random.nextFloat()}) + Vec3{m_random.nextFloat() - 0.5f, m_random.nextFloat() - 0.45f, m_random.nextFloat() - 0.5f} * (2.0f * miss);
        if (!ship.aim(gun, spot, enemy->velocity())) continue;
        ship.fire(gun);
        m_wait = 0.25f + 0.7f * m_random.nextFloat();
        break;
    }
}

} // namespace nt::packs::seafaring
