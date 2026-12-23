#pragma once

#include <Nothonics/Physics/Shape.h>
#include <Nothonics/Runtime/Driving.h>
#include <Nothonics/Runtime/WorldBuilder.h>

namespace nt::packs::vehicles {

struct CarLook {
    u32 color = 0xC1272D;    // sRGB
    f32 torque = 340.0f;     // of the engine, N m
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
    void drive(const runtime::Driver::Controls& controls, f32 dt);
    void follow(); // smoke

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
    runtime::Entity m_smoke[kWheels], m_brakeLights[2];
    render::MaterialId m_dark = 0, m_red = 0;
    f32 m_slip = 0.0f;
};

} // namespace nt::packs::vehicles
