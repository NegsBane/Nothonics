#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Core/Optional.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Physics/Vehicle.h>

namespace sandbox {

// A car on springs with an engine, gears and tires that slide: a ground with ramps, bumps, cones and boxes.
class VehicleDemo final : public WorldDemo {
public:
    VehicleDemo() : WorldDemo("Vehicle") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void clear() override { m_vehicle.reset(); }
    void buildGround();
    void buildCar();
    void place();

    static constexpr nt::u32 kWheels = 4;
    nt::Optional<nt::physics::Vehicle> m_vehicle; // made when the chassis has its body
    nt::physics::CompoundData m_shape;
    nt::physics::ConvexHullData m_ramps[2];
    nt::physics::VehicleDesc m_desc;
    nt::physics::WheelDesc m_wheelDescs[kWheels];
    Entity m_chassis, m_wheels[kWheels], m_smoke[kWheels], m_brakeLights[2];
    nt::render::MaterialId m_dark = 0, m_red = 0;
    nt::physics::VehicleInput m_drive;
    nt::gameplay::FollowCamera m_follow;
    nt::input::Action *m_steer = nullptr, *m_pedals = nullptr, *m_handbrake = nullptr, *m_again = nullptr;
    nt::f32 m_steering = 0.0f, m_slip = 0.0f;
    bool m_drawing = false, m_allWheels = false;
};

} // namespace sandbox
