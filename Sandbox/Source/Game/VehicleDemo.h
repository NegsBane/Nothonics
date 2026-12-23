#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Packs/Vehicles/Car.h>

namespace sandbox {

// A car on springs with an engine, gears and tires that slide: a ground with ramps, bumps, cones and boxes.
class VehicleDemo final : public WorldDemo {
public:
    VehicleDemo() : WorldDemo("Vehicle") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void buildGround();
    void overlay(nt::ui::Context& ui) override;
    void putUpright(); // where it is, or nearby
    void startOver();  // everything back at its place

    nt::packs::vehicles::Car m_car;
    nt::physics::ConvexHullData m_ramps[2];
    struct Loose {
        Entity entity;
        nt::Transform start;
    };
    nt::Array<Loose> m_loose;
    nt::gameplay::FollowCamera m_follow;
    nt::input::Action *m_steer = nullptr, *m_pedals = nullptr, *m_handbrake = nullptr, *m_upright = nullptr, *m_again = nullptr;
    nt::f32 m_lain = 0.0f; // m_lain: seconds on the roof or a side
    bool m_drawing = false, m_allWheels = false;
};

} // namespace sandbox
