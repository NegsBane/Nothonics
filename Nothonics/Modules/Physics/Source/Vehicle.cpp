#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Vehicle.h>

namespace nt::physics {

namespace {

constexpr f32 kRadiansPerSecondToRpm = 60.0f / kTwoPi;

} // namespace

Vehicle::Vehicle(World& world, const VehicleDesc& desc, Span<const WheelDesc> wheels) : m_world(world), m_desc(desc) {
    m_desc.filter.ignore = desc.chassis;
    for (const WheelDesc& wheel : wheels) {
        Wheel w;
        w.desc = wheel;
        w.length = wheel.suspensionLength;
        m_wheels.push(w);
    }
    m_rpm = desc.idleRpm;
}

f32 Vehicle::forwardSpeed() const { return dot(m_world.velocity(m_desc.chassis), m_world.rotation(m_desc.chassis).rotate(Vec3{0, 0, -1})); }

Pose Vehicle::wheelPose(u32 index) const {
    const Wheel& w = m_wheels[index];
    const Quat steer = Quat::fromAxisAngle(Vec3{0, 1, 0}, -w.steerAngle), roll = Quat::fromAxisAngle(Vec3{1, 0, 0}, -w.rotation);
    return m_world.pose(m_desc.chassis) * Pose{w.desc.mount - Vec3{0, w.length, 0}, steer * roll};
}

Vec3 Vehicle::up() const {
    const Vec3 gravity = m_world.gravity();
    const f32 strength = length(gravity);
    return strength > 0.0f ? gravity * (-1.0f / strength) : Vec3{0, 1, 0};
}

bool Vehicle::overturned() const { return dot(m_world.rotation(m_desc.chassis).rotate(Vec3{0, 1, 0}), up()) < 0.4f; }

void Vehicle::reset() {
    for (Wheel& w : m_wheels) {
        const WheelDesc desc = w.desc;
        w = {};
        w.desc = desc;
        w.length = desc.suspensionLength;
    }
    m_gear = 1;
    m_rpm = m_desc.idleRpm;
    m_shiftDelay = 0.0f;
}

bool Vehicle::findUpright(Pose& pose, f32 radius) const {
    const Body& chassis = m_world.body(m_desc.chassis);
    const Vec3 y = up();
    Vec3 forward = chassis.rotation.rotate(Vec3{0, 0, -1});
    forward -= y * dot(forward, y);
    if (length(forward) < 0.3f) forward = cross(y, chassis.rotation.rotate(Vec3{1, 0, 0})); // it stands on its nose
    if (length(forward) < 1e-3f) return false;
    const Quat rotation = Quat::lookRotation(normalize(forward), y);
    // Of its origin above the ground, with relaxed springs
    f32 height = 0.0f;
    for (const Wheel& w : m_wheels) height = max(height, w.desc.suspensionLength + w.desc.radius - w.desc.mount.y);
    QueryFilter walls = m_desc.filter, ground = m_desc.filter, all;
    walls.dynamics = walls.kinematics = false;
    ground.dynamics = false; // not on top of something that may roll away
    all.ignore = m_desc.chassis;

    constexpr f32 kStep = 1.5f, kSteepest = 0.6f;
    const auto fits = [&](Vec3 at, f32 lift) {
        // The ground under the middle and all wheels, about level
        f32 lowest = kMaxF32, highest = -kMaxF32;
        for (u32 i = 0; i <= m_wheels.size(); ++i) {
            Vec3 mount = i ? m_wheels[i - 1].desc.mount : Vec3{};
            mount.y = 0.0f;
            const Vec3 from = at + rotation.rotate(mount) + y * lift;
            RayHit hit;
            if (!m_world.raycast(from, -y, lift + height + 3.0f, hit, ground) || dot(hit.normal, y) < kSteepest) return false;
            const f32 level = dot(hit.position - at, y);
            lowest = min(lowest, level), highest = max(highest, level);
        }
        if (highest - lowest > 0.6f) return false;
        pose = Pose{at + y * (highest + height + 0.02f), rotation};
        return !m_world.overlaps(chassis.shape, pose, all);
    };
    const Vec3 side = cross(forward = normalize(forward), y);
    const f32 lifts[] = {0.5f, 3.0f}; // first from below what is above it, then also uphill
    for (const f32 lift : lifts) {
        if (fits(chassis.position, lift)) return true;
        for (f32 away = kStep; away <= radius; away += kStep) {
            const u32 places = 8 * static_cast<u32>(away / kStep);
            for (u32 i = 0; i < places; ++i) {
                const f32 angle = kTwoPi * static_cast<f32>(i) / static_cast<f32>(places);
                const Vec3 direction = side * cos(angle) + forward * sin(angle);
                RayHit wall;
                if (m_world.raycast(chassis.position + y * lift, direction, away, wall, walls)) continue;
                if (fits(chassis.position + direction * away, lift)) return true;
            }
        }
    }
    return false;
}

void Vehicle::update(const VehicleInput& input, f32 dt) {
    if (dt <= 0.0f || m_wheels.empty()) return;
    if (input.throttle != 0.0f || input.steer != 0.0f) m_world.wake(m_desc.chassis);
    if (!m_world.awake(m_desc.chassis)) return;
    const Body& chassis = m_world.body(m_desc.chassis);
    const Vec3 up = chassis.rotation.rotate(Vec3{0, 1, 0});
    const Mat3 r = chassis.rotation.toMat3();
    const Mat3 inverseInertia = r * chassis.inverseInertia * transpose(r);
    const Vec3 center = chassis.centerOfMass();
    const u32 count = m_wheels.size();
    const f32 shareOfMass = chassis.mass() / static_cast<f32>(count);

    // Suspension.
    u32 grounded = 0;
    for (Wheel& w : m_wheels) {
        const Vec3 mount = chassis.pose().toWorld(w.desc.mount);
        const f32 reach = w.desc.suspensionLength + w.desc.radius;
        RayHit hit;
        w.grounded = m_world.raycast(mount, -up, reach, hit, m_desc.filter) && dot(hit.normal, up) > 0.1f;
        w.load = 0.0f;
        w.slip = 0.0f;
        const f32 previous = w.length;
        w.length = w.grounded ? max(hit.distance - w.desc.radius, 0.0f) : min(previous + 2.0f * dt, w.desc.suspensionLength);
        if (!w.grounded) continue;
        ++grounded;
        w.ground = hit.body;
        w.contact = hit.position;
        w.normal = hit.normal;
        const f32 omega = kTwoPi * w.desc.suspensionFrequency;
        const f32 stiffness = shareOfMass * omega * omega, damping = 2.0f * w.desc.suspensionDamping * shareOfMass * omega;
        const Vec3 relative = chassis.velocityAt(w.contact) - m_world.body(w.ground).velocityAt(w.contact);
        const f32 compression = w.desc.suspensionLength - w.length;
        // The spring's force at the end of the step, for stability.
        const f32 speed = -dot(relative, up);
        w.load = max((stiffness * (compression + speed * dt) + damping * speed) / (1.0f + (damping + stiffness * dt) * dt / shareOfMass), 0.0f);
        // Fully compressed: a hard stop.
        if (w.length <= 0.0f && speed > 0.0f) w.load += shareOfMass * speed / dt * 0.5f;
    }
    if (m_desc.antiRoll > 0.0f) {
        for (u32 i = 0; i + 1 < count; i += 2) {
            Wheel &a = m_wheels[i], &b = m_wheels[i + 1];
            const f32 transfer = clamp((b.length - a.length) * m_desc.antiRoll, -b.load, a.grounded || b.grounded ? kMaxF32 : 0.0f);
            if (a.grounded) a.load = max(a.load + transfer, 0.0f);
            if (b.grounded) b.load = max(b.load - transfer, 0.0f);
        }
    }

    // Engine and gearbox.
    u32 driven = 0, gearCount = 0;
    f32 driveSpeed = 0.0f;
    for (const Wheel& w : m_wheels) {
        if (!w.desc.driven) continue;
        ++driven;
        driveSpeed += w.angularVelocity;
    }
    while (gearCount < 6 && m_desc.gears[gearCount] > 0.0f) ++gearCount;
    if (driven > 0) driveSpeed /= static_cast<f32>(driven);
    m_shiftDelay = max(m_shiftDelay - dt, 0.0f);
    if (input.reverse) {
        m_gear = -1;
    } else {
        if (m_gear < 1) m_gear = 1;
        if (m_shiftDelay == 0.0f) {
            const f32 rpm = abs(driveSpeed) * m_desc.gears[m_gear - 1] * m_desc.finalDrive * kRadiansPerSecondToRpm;
            if (rpm > 0.88f * m_desc.maxRpm && static_cast<u32>(m_gear) < gearCount) {
                ++m_gear;
                m_shiftDelay = 0.4f;
            } else if (rpm < 0.4f * m_desc.peakRpm && m_gear > 1) {
                --m_gear;
                m_shiftDelay = 0.4f;
            }
        }
    }
    const f32 ratio = (m_gear < 0 ? -m_desc.reverseGear : m_desc.gears[m_gear - 1]) * m_desc.finalDrive;
    m_rpm = max(abs(driveSpeed * ratio) * kRadiansPerSecondToRpm, m_desc.idleRpm);
    const f32 offPeak = (m_rpm - m_desc.peakRpm) / m_desc.maxRpm;
    const f32 torque = m_rpm >= m_desc.maxRpm ? 0.0f : m_desc.engineTorque * max(1.0f - 1.5f * offPeak * offPeak, 0.2f) * saturate(input.throttle);
    const f32 wheelTorque = driven > 0 ? torque * ratio / static_cast<f32>(driven) : 0.0f;

    // Tires.
    Vec3 force{}, moment{};
    auto apply = [&](Vec3 f, Vec3 point) {
        force += f;
        moment += cross(point - center, f);
    };
    for (Wheel& w : m_wheels) {
        w.steerAngle = w.desc.steered ? clamp(input.steer, -1.0f, 1.0f) * m_desc.maxSteerAngle : 0.0f;
        const f32 radius = w.desc.radius, inertia = w.desc.inertia;
        const f32 spinUp = (w.desc.driven ? wheelTorque : 0.0f) * dt / inertia;
        f32 brake = saturate(input.brake) * m_desc.brakeTorque;
        if (input.handbrake && w.desc.handbraked) brake += m_desc.handbrakeTorque;
        if (input.throttle == 0.0f) brake += 15.0f; // rolling resistance and engine drag
        const f32 brakeSpin = brake * dt / inertia;
        const f32 free = w.angularVelocity + spinUp;
        auto braked = [&](f32 spin) { return spin > 0.0f ? max(spin - brakeSpin, 0.0f) : min(spin + brakeSpin, 0.0f); };
        if (!w.grounded || w.load <= 0.0f) {
            w.angularVelocity = braked(free);
        } else {
            const Vec3 heading = (chassis.rotation * Quat::fromAxisAngle(Vec3{0, 1, 0}, -w.steerAngle)).rotate(Vec3{0, 0, -1});
            const Vec3 forward = normalize(heading - w.normal * dot(heading, w.normal)), side = cross(forward, w.normal);
            const Body& ground = m_world.body(w.ground);
            const Vec3 relative = chassis.velocityAt(w.contact) - ground.velocityAt(w.contact);
            const f32 v = dot(relative, forward), lateral = dot(relative, side);
            // The chassis' mass as this contact feels it, shared among the wheels on the ground.
            auto mass = [&](Vec3 direction) {
                const Vec3 arm = cross(w.contact - center, direction);
                return 1.0f / ((chassis.inverseMass + dot(arm, inverseInertia * arm)) * static_cast<f32>(grounded));
            };
            const f32 massForward = mass(forward), massSide = mass(side);
            // The impulses that make the wheel roll without slipping. The brakes stop wheel and car
            // together, as far as their torque goes.
            const f32 spin = brakeSpin > 0.0f ? clamp(-v * massForward * radius / inertia, free - brakeSpin, free + brakeSpin) : free;
            f32 along = (spin * radius - v) / (1.0f / massForward + radius * radius / inertia);
            f32 across = -lateral * massSide;
            const f32 limit = w.desc.grip * (ground.material.friction / 0.5f) * w.load * dt;
            const f32 wanted = sqrt(along * along + across * across);
            if (wanted > limit) {
                along *= limit / wanted;
                across *= limit / wanted;
                w.angularVelocity = braked(free - along * radius / inertia);
            } else {
                w.angularVelocity = spin - along * radius / inertia;
            }
            w.slip = length(Vec2{w.angularVelocity * radius - (v + along / massForward), lateral + across / massSide});
            const Vec3 tire = (forward * along + side * across) / dt;
            // The side force acts higher up, which keeps the car from tipping over in corners.
            const Vec3 raised = w.contact + up * (0.3f * dot(center - w.contact, up));
            apply(up * w.load + forward * (along / dt), w.contact);
            apply(side * (across / dt), raised);
            if (ground.type == BodyType::Dynamic) m_world.applyForceAt(w.ground, -(tire + up * w.load), w.contact);
        }
        w.rotation = wrapAngle(w.rotation + w.angularVelocity * dt);
    }
    force -= chassis.velocity * (length(chassis.velocity) * m_desc.drag);
    const bool still = input.throttle == 0.0f && lengthSquared(chassis.velocity) < 1e-4f && lengthSquared(chassis.angularVelocity) < 1e-4f;
    if (still) {
        // Do not keep a parked car awake.
        Body& body = m_world.body(m_desc.chassis);
        body.force += force;
        body.torque += moment;
        return;
    }
    m_world.applyForce(m_desc.chassis, force);
    m_world.applyTorque(m_desc.chassis, moment);
}

} // namespace nt::physics
