#pragma once

#include <Nothonics/Physics/Shape.h>
#include <Nothonics/Runtime/Driving.h>
#include <Nothonics/Runtime/Model.h>
#include <Nothonics/Runtime/WorldBuilder.h>

namespace nt::packs::vehicles {

struct CarLook {
    u32 color = 0xC1272D;    // sRGB, of the paint
    // Instead of the simple boxes: a model that stands on the ground at y = 0 and looks along +z. What its parts are is told by
    // their names: "tire", "rim" and "brake_disc" turn with the wheels and show where they are, "brake_caliper" does not spin,
    // "body", "windshield", "headlight_strips", "tail_light_strips" and others get their paint, glass and light; see Car.cpp.
    // Must outlive the car.
    const runtime::Model* model = nullptr;
    f32 torque = 340.0f;     // of the engine, N m
    f32 grip = 1.0f;         // of the tires
    bool allWheels = false;  // driven, not only those at the back
};

// A small sports car of 1250 kg that faces -z, with an engine to hear, brake lights, and tires that smoke when they slide.
//
//   Car car;                                       // must outlive the entity
//   car.create(engine, builder, {0, 0.9f, 0});
//   each frame:  car.drive({.pedal = 1.0f, .steer = 0.2f}, dt);
//   when everything is placed (lateSystems):  car.follow();
class Car {
public:
    void create(runtime::Engine& engine, runtime::WorldBuilder& build, const Transform& at, const CarLook& look = {});
    void destroy(); // before the engine ends, if at all. create() does it with the car before
    bool exists() const { return m_engine != nullptr; }
    void repaint(u32 color); // sRGB
    void drive(const runtime::Driver::Controls& controls, f32 dt);
    void follow(); // smoke, and what steers without spinning

    // Somewhere else, at rest.
    void move(const Transform& at);
    bool putUpright(); // on its wheels, here or nearby. False: there is no room
    void setAllWheels(bool all);

    physics::Vehicle* vehicle() const { return m_engine ? m_engine->vehicleOf(chassis) : nullptr; } // null in the first step
    f32 speed() const; // forward, m/s
    f32 sliding() const { return m_slip; } // the most of all tires, m/s
    const physics::VehicleInput& input() const;
    f32 maxRpm() const;

    runtime::Entity chassis;
    runtime::Driver driver;

private:
    static constexpr u32 kWheels = 4;
    runtime::Engine* m_engine = nullptr;
    physics::CompoundData m_shape;
    physics::ConvexHullData m_cabin;
    struct Caliper {
        runtime::Entity entity;
        u32 wheel;
        Transform place; // from the middle of the wheel
    };
    void dress(runtime::WorldBuilder& build, const runtime::Model& model, runtime::WheeledVehicle& car, Vec3 lift);

    runtime::Entity m_smoke[kWheels];
    Array<runtime::Entity> m_brakeLights;
    Array<Caliper> m_calipers;
    render::MaterialId m_paint = render::kInvalidId, m_glass = 0, m_lens = 0; // of this car
    render::MaterialId m_dark = 0, m_red = 0;
    f32 m_slip = 0.0f;
};

} // namespace nt::packs::vehicles
