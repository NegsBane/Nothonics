#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::gameplay {
namespace {

constexpr f32 kSoon = 0.3f; // seconds that a FollowCamera feels ahead

// The part of the way that is left after dt.
f32 decay(f32 seconds, f32 dt) { return seconds > 0.0f ? exp(-dt * 3.0f / seconds) : 0.0f; }

// Critically damped: x is how far it is from where it should be, v its speed.
template <typename T>
void settle(T& x, T& v, f32 seconds, f32 dt) {
    if (seconds <= 0.0f) {
        x = v = T{};
        return;
    }
    const f32 omega = 4.0f / seconds, fade = exp(-omega * dt);
    const T rate = (v + x * omega) * dt;
    v = (v - rate * omega) * fade;
    x = (x + rate) * fade;
}

} // namespace

CameraPose mix(const CameraPose& a, const CameraPose& b, f32 t) { return {lerp(a.position, b.position, t), slerp(a.rotation, b.rotation, t)}; }

void CameraAngles::rotate(Vec2 radians) {
    yaw = wrapAngle(yaw + radians.x);
    pitch = clamp(pitch + radians.y, lowest, highest);
}

void CameraAngles::lookAlong(Vec3 direction) {
    const f32 flat = length(Vec2{direction.x, direction.z});
    if (flat > 1e-6f) yaw = atan2(-direction.x, -direction.z);
    if (flat > 1e-6f || direction.y != 0.0f) pitch = clamp(atan2(direction.y, flat), lowest, highest);
}

Quat CameraAngles::rotation() const { return Quat::fromAxisAngle({0, 1, 0}, yaw) * Quat::fromAxisAngle({1, 0, 0}, pitch); }

void SmoothVec3::update(Vec3 target, f32 seconds, f32 dt) {
    Vec3 x = value - target;
    settle(x, velocity, seconds, dt);
    value = target + x;
}

// --- Free -------------------------------------------------------------------------------------------------------------

void FreeCamera::place(Vec3 at, Vec3 lookAt) {
    position = at;
    m_velocity = {};
    angles.lookAlong(lookAt - at);
}

void FreeCamera::update(f32 dt, Vec3 move) {
    const auto free = [](Vec3, Vec3, f32) { return CameraHit{}; };
    update(dt, move, free);
}

void FreeCamera::update(f32 dt, Vec3 move, CameraTouches touches) {
    if (const f32 size = length(move); size > 1.0f) move = move / size;
    const Vec3 wanted = angles.rotation().rotate(move) * speed;
    // The exact distance of a speed that approaches another.
    const f32 left = decay(inertia, dt), rate = inertia > 0.0f ? 3.0f / inertia : 0.0f;
    const Vec3 way = wanted * dt + (rate > 0.0f ? (m_velocity - wanted) * ((1.0f - left) / rate) : Vec3{});
    m_velocity = wanted + (m_velocity - wanted) * left;
    shift(way, touches);
}

void FreeCamera::shift(Vec3 offset, CameraTouches touches) {
    constexpr f32 kGap = 0.005f; // touching exactly would hold it
    Vec3 before{};
    for (u32 i = 0; i < 4; ++i) {
        const f32 far = length(offset);
        if (far < 1e-6f) return;
        const CameraHit hit = touches(position, position + offset, radius);
        if (hit.part >= 1.0f) {
            position += offset;
            return;
        }
        const f32 into = -dot(offset, hit.normal);
        const f32 part = into > 0.0f ? clamp(hit.part - kGap / into, 0.0f, 1.0f) : hit.part;
        position += offset * part;
        offset = offset * (1.0f - part);
        offset -= hit.normal * min(dot(offset, hit.normal), 0.0f);
        if (i > 0 && dot(offset, before) < 0.0f) { // between two things: along both
            const Vec3 crease = cross(before, hit.normal);
            const f32 size = lengthSquared(crease);
            offset = size > 1e-6f ? crease * (dot(offset, crease) / size) : Vec3{};
        }
        before = hit.normal;
        m_velocity -= hit.normal * min(dot(m_velocity, hit.normal), 0.0f);
    }
}

// --- Orbit ------------------------------------------------------------------------------------------------------------

void OrbitCamera::zoom(f32 factor) { distance = clamp(distance * factor, nearest, farthest); }

void OrbitCamera::pan(Vec2 screens, f32 fovY, bool alongGround) {
    const Quat turn = angles.rotation();
    const f32 size = 2.0f * distance * tan(fovY * 0.5f);
    Vec3 up = turn.rotate({0, 1, 0});
    if (alongGround) up = Quat::fromAxisAngle({0, 1, 0}, angles.yaw).rotate({0, 0, -1}) / max(abs(sin(angles.pitch)), 0.2f);
    target -= (turn.rotate({1, 0, 0}) * screens.x + up * screens.y) * size;
}

void OrbitCamera::frame(const Aabb& bounds, f32 fovY, f32 aspect) {
    target = bounds.center();
    const f32 half = length(bounds.max - bounds.min) * 0.5f, narrow = min(fovY, 2.0f * atan(tan(fovY * 0.5f) * aspect));
    distance = clamp(half / max(sin(narrow * 0.5f), 1e-3f), nearest, farthest);
}

void OrbitCamera::update(f32 dt) {
    const auto free = [](Vec3, Vec3, f32) { return 1.0f; };
    update(dt, free);
}

void OrbitCamera::update(f32 dt, CameraBlocked blocked) {
    if (m_distance < 0.0f) jump();
    m_target.update(target, lag, dt);
    const f32 part = 1.0f - decay(lag, dt);
    m_distance += (distance - m_distance) * part;
    m_yaw = wrapAngle(m_yaw + wrapAngle(angles.yaw - m_yaw) * part);
    m_pitch += (angles.pitch - m_pitch) * part;
    m_part = 1.0f;
    const f32 most = saturate(blocked(m_target.value, pose().position, radius));
    m_part = max(most, min(nearest * 0.25f / max(m_distance, 1e-3f), 1.0f));
}

void OrbitCamera::jump() {
    m_target.reset(target);
    m_distance = distance;
    m_yaw = angles.yaw;
    m_pitch = angles.pitch;
    m_part = 1.0f;
}

CameraPose OrbitCamera::pose() const {
    const bool started = m_distance >= 0.0f;
    const Quat turn = Quat::fromAxisAngle({0, 1, 0}, started ? m_yaw : angles.yaw) * Quat::fromAxisAngle({1, 0, 0}, started ? m_pitch : angles.pitch);
    return {(started ? m_target.value : target) + turn.rotate({0, 0, started ? m_distance * m_part : distance}), turn};
}

// --- Behind a character -----------------------------------------------------------------------------------------------

void FollowCamera::rotate(Vec2 radians) {
    angles.rotate(radians);
    if (radians.x != 0.0f || radians.y != 0.0f) m_sinceTurned = 0.0f;
}

void FollowCamera::update(f32 dt, Vec3 targetPosition) {
    const auto free = [](Vec3, Vec3, f32) { return 1.0f; };
    update(dt, targetPosition, free);
}

void FollowCamera::update(f32 dt, Vec3 targetPosition, CameraBlocked blocked) {
    if (!m_started) jump(targetPosition);
    const Vec3 walked = targetPosition - m_before;
    m_before = targetPosition;
    m_sinceTurned += dt;
    if (dt > 0.0f) m_turning = lerp(clamp(wrapAngle(angles.yaw - m_yaw) / dt, -6.0f, 6.0f), m_turning, decay(0.15f, dt));
    m_yaw = angles.yaw;
    if (alignAfter > 0.0f && m_sinceTurned > alignAfter && length(Vec2{walked.x, walked.z}) > 0.5f * dt) {
        // Slowly when it is almost there, and not when the character walks towards the camera.
        const f32 turn = wrapAngle(atan2(-walked.x, -walked.z) - angles.yaw);
        if (abs(turn) < 2.6f) angles.yaw = wrapAngle(angles.yaw + clamp(turn * 2.0f, -1.0f, 1.0f) * min(alignSpeed * dt, abs(turn)));
    }
    m_target.update(targetPosition, lag, dt);
    const Quat turn = angles.rotation();
    // First to the side, from inside of the character, then back.
    const Vec3 center = m_target.value + pivot, aside = turn.rotate(shoulder);
    // Where they will be in a moment, unless something is there: what comes between by their walking is felt from there
    Vec3 later[2] = {center, center};
    if (const Vec3 goes{m_target.velocity.x, 0, m_target.velocity.z}; feel > 0.0f && lengthSquared(goes) > 0.25f) {
        const f32 far = saturate(blocked(center, center + goes * kSoon, radius));
        later[0] = center + goes * (0.5f * kSoon * far), later[1] = center + goes * (kSoon * far);
    }
    const auto near = [](f32& soon, f32 part, f32 counts) { soon = min(soon, lerp(1.0f, part, counts)); }; // the further off, the less it counts
    f32 most = saturate(blocked(center, center + aside, radius)), soon = most;
    for (u32 i = 0; i < 2 && feel > 0.0f; ++i) near(soon, saturate(blocked(later[i], later[i] + aside, radius)), i ? 0.6f : 0.9f);
    m_side.update(most, soon, holdTime, returnTime, dt);
    const auto back = [&](Vec3 from, f32 yaw, f32 pitch) {
        const Quat way = Quat::fromAxisAngle({0, 1, 0}, angles.yaw + yaw) * Quat::fromAxisAngle({1, 0, 0}, angles.pitch - pitch);
        const Vec3 start = from + aside * m_side.part;
        return saturate(blocked(start, start + way.rotate({0, 0, distance}), radius));
    };
    most = soon = back(center, 0.0f, 0.0f);
    if (feel > 0.0f) {
        near(soon, back(later[0], 0.0f, 0.0f), 0.95f), near(soon, back(later[1], 0.0f, 0.0f), 0.8f);
        for (u32 i = 0; i < 4; ++i) near(soon, back(center, (i % 2 ? feel : -feel) * (i < 2 ? 0.45f : 1.0f), 0.0f), i < 2 ? 0.8f : 0.35f); // what the player may turn to
        // Where the player turns to, if they go on as they do
        for (u32 i = 1; i <= 2 && abs(m_turning) > 0.2f; ++i) near(soon, back(center, m_turning * kSoon * 0.5f * static_cast<f32>(i), 0.0f), i > 1 ? 0.8f : 0.95f);
        // The lintel of a door they come through: something that is lower there than the ceiling over the camera
        const f32 more = 0.4f * feel, rises = distance * sin(more - angles.pitch);
        if (rises > 0.1f) {
            const Vec3 up{0, rises, 0};
            const f32 ceiling = m_pose.position.y - (center + aside * m_side.part).y + rises * saturate(blocked(m_pose.position, m_pose.position + up, radius));
            const f32 over = back(later[0], 0.0f, more);
            near(soon, over, 0.8f * smoothstep(0.05f, 0.2f, saturate(ceiling / rises) - over));
        }
    }
    m_back.update(most, soon, holdTime, returnTime, dt);
    m_pose = {center + aside * m_side.part + turn.rotate({0, 0, distance * m_back.part}), turn};
}

void FollowCamera::Glide::update(f32 most, f32 soon, f32 hold, f32 out, f32 dt) {
    constexpr f32 kIn = 0.2f; // seconds
    soon = min(soon, most);
    free = soon < part ? 0.0f : free + dt;
    if (soon < part || free >= hold) {
        f32 off = part - soon;
        settle(off, speed, off > 0.0f ? kIn : out, dt);
        part = soon + off;
    } else speed = 0.0f;
    if (part > most) part = most, speed = min(speed, 0.0f);
}

f32 FollowCamera::clearYaw(Vec3 targetPosition, f32 wanted, CameraBlocked blocked) const {
    constexpr f32 kStep = kPi / 12.0f, kAhead = 7.0f;
    f32 best = wanted, most = -1e9f;
    for (i32 i = 0; i < 24; ++i) { // to both sides in turn, a little further each time
        const f32 off = kStep * static_cast<f32>((i + 1) / 2) * (i % 2 ? 1.0f : -1.0f);
        const Quat turn = Quat::fromAxisAngle({0, 1, 0}, wanted + off) * Quat::fromAxisAngle({1, 0, 0}, angles.pitch);
        const Vec3 center = targetPosition + pivot, start = lerp(center, center + turn.rotate(shoulder), saturate(blocked(center, center + turn.rotate(shoulder), radius)));
        const f32 room = saturate(blocked(start, start + turn.rotate({0, 0, distance}), radius) / 0.8f);
        const f32 view = saturate(blocked(center, center + Quat::fromAxisAngle({0, 1, 0}, wanted + off).rotate({0, 0, -kAhead}), radius) / 0.6f);
        const f32 good = room + 2.0f * view - 0.25f * abs(off);
        if (good > most + 1e-3f) most = good, best = wanted + off;
        if (i == 0 && room >= 1.0f && view >= 1.0f) return wanted; // nothing is wrong with it
    }
    return wrapAngle(best);
}

void FollowCamera::jump(Vec3 targetPosition) {
    m_started = true;
    m_target.reset(targetPosition);
    m_before = targetPosition;
    m_side = m_back = {};
    m_yaw = angles.yaw, m_turning = 0.0f;
    const Quat turn = angles.rotation();
    m_pose = {targetPosition + pivot + turn.rotate(shoulder + Vec3{0, 0, distance}), turn};
}

// --- Eyes -------------------------------------------------------------------------------------------------------------

void FirstPersonCamera::jump(Vec3 feet) {
    m_started = true;
    m_height = feet.y;
    m_heightSpeed = m_bob = 0.0f;
    m_eyes = eyeHeight;
    m_lean = leanAngle;
    m_kick = {};
    m_pose = {feet + Vec3{0, eyeHeight, 0}, angles.rotation()};
}

void FirstPersonCamera::update(f32 dt, Vec3 feet, f32 speed) {
    if (!m_started) jump(feet);
    // Steps are smoothed, falling and lifts are not: those are more than a step high in this time.
    f32 off = m_height - feet.y;
    if (abs(off) > 0.6f) off = 0.0f, m_heightSpeed = 0.0f;
    settle(off, m_heightSpeed, stepTime, dt);
    m_height = feet.y + off;
    m_eyes += (eyeHeight - m_eyes) * (1.0f - decay(0.2f, dt));
    m_lean += (leanAngle - m_lean) * (1.0f - decay(0.2f, dt));
    m_kick = m_kick * decay(recoilTime, dt);
    m_walked = modulo(m_walked + speed * dt, stride * 2.0f);
    m_bob += (saturate(speed / 2.0f) - m_bob) * (1.0f - decay(0.3f, dt));

    CameraAngles seen = angles;
    seen.rotate(m_kick);
    const Quat turn = seen.rotation(), heading = Quat::fromAxisAngle({0, 1, 0}, angles.yaw);
    const f32 phase = m_walked / stride * kPi;
    const Vec3 bob{cos(phase) * bobHeight * 0.5f * m_bob, (abs(sin(phase)) - 0.6f) * bobHeight * m_bob, 0};
    const Vec3 lean{sin(m_lean) * m_eyes * 0.5f, (cos(m_lean) - 1.0f) * m_eyes * 0.5f, 0};
    m_pose.position = Vec3{feet.x, m_height + m_eyes, feet.z} + heading.rotate(bob + lean);
    m_pose.rotation = turn * Quat::fromAxisAngle({0, 0, 1}, -m_lean);
}

// --- 2D ---------------------------------------------------------------------------------------------------------------

Vec2 FollowCamera2D::inside(Vec2 center, Vec2 view) const {
    for (u32 i = 0; i < 2; ++i) {
        const f32 low = lowest[i] + view[i] * 0.5f, high = highest[i] - view[i] * 0.5f;
        center[i] = low > high ? (lowest[i] + highest[i]) * 0.5f : clamp(center[i], low, high); // a level that is smaller: in the middle
    }
    return center;
}

void FollowCamera2D::jump(Vec2 target, Vec2 view) {
    m_started = true;
    m_aim = m_before = target;
    m_ahead = {};
    const Vec2 center = inside(target, view);
    m_center.reset({center.x, center.y, 0});
}

void FollowCamera2D::update(f32 dt, Vec2 target, Vec2 view) {
    if (!m_started) jump(target, view);
    for (u32 i = 0; i < 2; ++i) {
        const f32 aim = clamp(m_aim[i], target[i] - room[i], target[i] + room[i]);
        if (dt > 0.0f && aim != m_aim[i]) {
            // Slower in the same direction is no reason to go back
            const f32 wanted = (target[i] - m_before[i]) * lookAhead[i] / dt;
            if (wanted * m_ahead[i] <= 0.0f || abs(wanted) > abs(m_ahead[i])) m_ahead[i] = lerp(wanted, m_ahead[i], decay(lookAheadTime, dt));
        }
        m_aim[i] = aim;
    }
    m_before = target;
    const Vec2 center = inside(m_aim + m_ahead, view);
    m_center.update({center.x, center.y, 0}, lag, dt);
}

Vec2 FollowCamera2D::position() const {
    Vec2 at{m_center.value.x, m_center.value.y};
    if (pixelSize > 0.0f) at = {floor(at.x / pixelSize + 0.5f) * pixelSize, floor(at.y / pixelSize + 0.5f) * pixelSize};
    return at;
}

// --- Shaking and blending ---------------------------------------------------------------------------------------------

void CameraShake::add(f32 strength) { m_strength = min(m_strength + max(strength, 0.0f), 1.0f); }

void CameraShake::add(f32 strength, Vec3 at, Vec3 camera, f32 radius) {
    const f32 near = 1.0f - saturate(length(camera - at) / max(radius, 1e-3f));
    add(strength * near);
}

void CameraShake::update(f32 dt) {
    m_strength = max(m_strength - dt / max(calmTime, 1e-3f), 0.0f);
    m_time = m_strength > 0.0f ? m_time + dt * frequency : 0.0f;
}

CameraPose CameraShake::apply(const CameraPose& pose) const {
    const f32 amount = m_strength * m_strength * scale;
    if (amount <= 0.0f) return pose;
    // Two waves that never meet at the same place again, other ones for each direction.
    const auto wave = [&](f32 k) { return 0.6f * sin(m_time * kTwoPi * (0.71f + 0.13f * k) + k * 1.7f) + 0.4f * sin(m_time * kTwoPi * (1.37f - 0.11f * k) + k * 2.9f); };
    const Vec3 offset = Vec3{wave(0), wave(1), wave(2)} * distance * amount;
    const Vec3 turn = Vec3{wave(3), wave(4), wave(5)} * angles * amount;
    CameraPose result;
    result.position = pose.position + pose.rotation.rotate(offset);
    result.rotation = pose.rotation * Quat::fromAxisAngle({0, 1, 0}, turn.y) * Quat::fromAxisAngle({1, 0, 0}, turn.x) * Quat::fromAxisAngle({0, 0, 1}, turn.z);
    return result;
}

void CameraBlend::start(const CameraPose& from, f32 seconds, Ease ease) {
    m_from = from;
    m_time = 0.0f;
    m_seconds = seconds;
    m_ease = ease;
}

CameraPose CameraBlend::update(f32 dt, const CameraPose& to) {
    if (!active()) return to;
    m_time += dt;
    return active() ? mix(m_from, to, ease(m_ease, m_time / m_seconds)) : to;
}

} // namespace nt::gameplay
