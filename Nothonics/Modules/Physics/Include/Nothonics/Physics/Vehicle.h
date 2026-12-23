#pragma once

#include <Nothonics/Physics/World.h>

namespace nt::physics {

struct WheelDesc {
    Vec3 mount{};              // top of the suspension, in the chassis' space (y up, -z forward)
    f32 radius = 0.35f;
    f32 inertia = 1.0f;        // about the axle, kg m^2
    f32 suspensionLength = 0.4f; // from the mount to the wheel's center with the spring relaxed
    f32 suspensionFrequency = 1.6f; // Hz, of the chassis on its springs
    f32 suspensionDamping = 0.5f;   // 1: critically damped
    f32 grip = 1.0f;           // tire friction coefficient, multiplied by the ground's friction / 0.5
    bool steered = false;
    bool driven = false;
    bool handbraked = false;
};

struct VehicleDesc {
    BodyId chassis;            // a dynamic body with its center of mass low
    f32 maxSteerAngle = 0.6f;  // radians
    f32 engineTorque = 300.0f; // peak, N m
    f32 idleRpm = 900.0f;
    f32 peakRpm = 4500.0f;     // of the highest torque
    f32 maxRpm = 7000.0f;
    f32 gears[6] = {3.6f, 2.1f, 1.4f, 1.0f, 0.8f, 0.0f}; // ratios, 0 ends the list
    f32 reverseGear = 3.4f;
    f32 finalDrive = 3.7f;
    f32 brakeTorque = 3000.0f; // per wheel, N m
    f32 handbrakeTorque = 5000.0f;
    f32 antiRoll = 0.0f;       // stiffness against roll between wheels 2k and 2k + 1, N/m
    f32 drag = 0.4f;           // air resistance, N per (m/s)^2
    QueryFilter filter;        // what the wheels can stand on (the chassis is always ignored)
};

struct VehicleInput {
    f32 throttle = 0.0f; // 0 to 1
    f32 brake = 0.0f;    // 0 to 1
    f32 steer = 0.0f;    // -1 (left) to 1 (right)
    bool handbrake = false;
    bool reverse = false;
};

// A car: a dynamic body carried by wheels that are rays with springs. The tires hold the ground up to
// their friction, shared between driving, braking and cornering; wheels spin up, lock and slide.
// Call update() before every World::step(), with the same dt.
class Vehicle {
public:
    Vehicle(World& world, const VehicleDesc& desc, Span<const WheelDesc> wheels);

    void update(const VehicleInput& input, f32 dt);

    struct Wheel {
        WheelDesc desc;
        bool grounded = false;
        BodyId ground;
        Vec3 contact{};
        Vec3 normal{};
        f32 length = 0.0f;       // current suspension length
        f32 load = 0.0f;         // N
        f32 angularVelocity = 0.0f; // rad/s, positive rolling forward
        f32 rotation = 0.0f;     // radians, for drawing
        f32 steerAngle = 0.0f;   // positive to the right
        f32 slip = 0.0f;         // sliding speed at the contact, m/s
    };
    Span<const Wheel> wheels() const { return m_wheels.span(); }
    // Pose of a wheel in the world: its x axis is the axle.
    Pose wheelPose(u32 index) const;
    f32 forwardSpeed() const; // m/s
    f32 rpm() const { return m_rpm; }
    i32 gear() const { return m_gear; } // -1: reverse, 1 is the lowest

    // On its side or its roof, where the wheels do not help.
    bool overturned() const;
    // Where the chassis could stand on its wheels with the same heading: here, or as near as there is room for it, at most
    // `radius` meters away and not behind a wall. False without such a place. Move it there, and call reset().
    bool findUpright(Pose& pose, f32 radius = 10.0f) const;
    void reset(); // the wheels stand still, in the first gear

private:
    Vec3 up() const; // against gravity

    World& m_world;
    VehicleDesc m_desc;
    Array<Wheel> m_wheels;
    f32 m_rpm = 0.0f;
    i32 m_gear = 1;
    f32 m_shiftDelay = 0.0f;
};

} // namespace nt::physics
