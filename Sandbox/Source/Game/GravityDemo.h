#pragma once

#include <Game/Demo.h>

#include <Nothonics/Gameplay/FixedTimestep.h>
#include <Nothonics/Input/Input.h>
#include <Nothonics/Physics/Gravity.h>
#include <Nothonics/Physics/World.h>

namespace sandbox {

// Drops identical balls onto platforms on the Moon, Mars, Earth and Jupiter at the same moment.
// Each lane is its own physics world whose gravity comes from the body's mass and radius (g = GM/r^2);
// the simulation runs in meters and real-time seconds, and each lane shows its measured fall time
// against the vacuum free-fall prediction t = sqrt(2h/g).
//
// Controls (input actions): drop = Space / gamepad A / tap; reset = R / gamepad Y / double tap;
// height = Up/Down / D-pad / swipe up or down (holding repeats); bounce = B / gamepad X.
class GravityDemo final : public Demo {
public:
    bool onStart(DemoContext& context) override;
    void onEvent(DemoContext& context, const nt::platform::Event& event) override;
    void onUpdate(DemoContext& context, nt::f64 deltaSeconds) override;
    void onRender(DemoContext& context, nt::rhi::CommandList* commands) override;

    // Runs unattended for `seconds` (cycling drop heights and bouncing), then quits. Used for PGO training.
    void setAutorun(nt::u32 seconds) override { m_autorunRemaining = seconds; }

private:
    static constexpr nt::u32 kLaneCount = 4;

    struct Lane {
        const nt::physics::CelestialBody* body = nullptr;
        nt::f64 gravity = 0.0; // m/s^2
        nt::LinearColor color;
        nt::physics::World world;
        nt::physics::BodyId ball;
        nt::Vec3 previousBallPosition{};
        bool landed = false;
        bool justLanded = false;   // landed during the last step (reported on the main thread)
        nt::f64 fallTime = 0.0;    // measured, s
        nt::f64 impactSpeed = 0.0; // measured, m/s
    };

    enum class State : nt::u8 { Holding, Dropping };

    void resetLanes();
    void startDrop();
    void stepSimulation();
    void stepLane(Lane& lane, nt::f32 dt); // one lane; lanes step in parallel
    void drawHud(DemoContext& context, nt::rhi::CommandList* commands, nt::f32 viewTop, nt::f32 viewHeight);
    void setupInput();
    void handleActions(nt::f64 deltaSeconds);
    void changeHeight(nt::f32 direction);

    nt::input::InputSystem m_input;
    nt::input::Action* m_drop = nullptr;
    nt::input::Action* m_reset = nullptr;
    nt::input::Action* m_height = nullptr;
    nt::input::Action* m_toggleBounce = nullptr;
    nt::f32 m_heightRepeat = 0.0f; // seconds until the held height control steps again

    Lane m_lanes[kLaneCount];
    nt::gameplay::FixedTimestep m_timestep{1.0 / 240.0};
    State m_state = State::Holding;
    nt::f64 m_simulationTime = 0.0; // since release, s
    nt::f64 m_dropWallClock = 0.0;  // real time at release, s (for checking real-time pacing)
    bool m_releasedThisFrame = false;
    nt::f64 m_autoDropTimer = 1.0; // drop automatically shortly after the demo starts
    nt::f32 m_dropHeight = 10.0f;  // ball bottom above the platform, m
    bool m_bounce = true;

    nt::f64 m_autorunRemaining = 0.0; // > 0 while running unattended
    nt::f64 m_autorunNextDrop = 0.0;
    nt::u32 m_autorunPhase = 0;
};

} // namespace sandbox
