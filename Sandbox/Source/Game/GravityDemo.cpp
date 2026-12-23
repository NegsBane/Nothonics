#include <Game/GravityDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Render/BitmapFont.h>

namespace sandbox {

using namespace nt;

namespace {

constexpr const char* kLog = "Gravity";
constexpr f32 kBallRadius = 0.5f;                    // m
constexpr Vec3 kPlatformHalfSize{0.8f, 0.25f, 0.8f}; // m; top surface at y = 0
constexpr f32 kRestitution = 0.6f;
constexpr f32 kMinDropHeight = 1.0f;
constexpr f32 kMaxDropHeight = 100.0f;

// Fractions of the screen kept free of the scene for the header and the lane labels.
constexpr f32 kHeaderFraction = 0.10f;
constexpr f32 kFooterFraction = 0.32f;

CVar<f32> gDropHeight("sandbox.dropHeight", 10.0f, "Gravity demo: height of the ball's bottom above the platforms, m");
CVar<bool> gBounce("sandbox.bounce", true, "Gravity demo: whether the balls bounce (restitution 0.6) or stop dead");

const physics::CelestialBody* const kBodies[] = {
    &physics::bodies::kMoon, &physics::bodies::kMars, &physics::bodies::kEarth, &physics::bodies::kJupiter};

const LinearColor kBallColors[] = {
    colorFromSrgb8(205, 205, 200), // Moon: grey
    colorFromSrgb8(214, 98, 52),   // Mars: rust
    colorFromSrgb8(72, 140, 232),  // Earth: blue
    colorFromSrgb8(226, 178, 120), // Jupiter: tan
};

const LinearColor kTextColor = colorFromSrgb8(236, 238, 245);
const LinearColor kMutedColor = colorFromSrgb8(140, 146, 165);

f32 gridSpacingFor(f32 height) {
    if (height <= 15.0f) return 1.0f;
    if (height <= 40.0f) return 5.0f;
    return 10.0f;
}

f32 uiScale(platform::Extent2D extent) { return max(1.0f, floor(static_cast<f32>(extent.height) / 450.0f)); }

void drawCentered(render::ShapeRenderer2D& shapes, f32 centerX, f32 top, StringView text, f32 scale, LinearColor color, f32 room) {
    scale = render::fitText(text, room, scale);
    const Vec2 size = render::measureText(text, scale);
    render::drawText(shapes, Vec2{centerX - size.x * 0.5f, top}, text, scale, color);
}

} // namespace

bool GravityDemo::onStart(DemoContext&) {
    for (u32 i = 0; i < kLaneCount; ++i) {
        Lane& lane = m_lanes[i];
        lane.body = kBodies[i];
        lane.gravity = physics::surfaceGravity(*lane.body);
        lane.color = kBallColors[i];
        lane.world.setGravity(Vec3{0.0f, static_cast<f32>(-lane.gravity), 0.0f});
        NT_LOG_INFO(kLog, "%-8s mass %.4e kg, radius %.1f km -> g = GM/r^2 = %.3f m/s^2", lane.body->name,
                    lane.body->massKg, lane.body->equatorialRadiusM / 1000.0, lane.gravity);
    }
    m_dropHeight = clamp(gDropHeight.get(), kMinDropHeight, kMaxDropHeight);
    m_bounce = gBounce.get();
    setupInput();
    resetLanes();
    return true;
}

void GravityDemo::onEvent(DemoContext&, const platform::Event& event) { m_input.handleEvent(event); }

void GravityDemo::setupInput() {
    using input::Control;
    using platform::GamepadButton;
    using platform::Key;
    input::InputContext& play = m_input.addContext("gravity");
    m_drop = &play.addAction("drop", input::ActionType::Button);
    m_drop->bind(Control::key(Key::Space));
    m_drop->bind(Control::gamepadButton(GamepadButton::A));
    m_drop->bind(Control::touch(input::TouchControl::Tap));
    m_reset = &play.addAction("reset", input::ActionType::Button);
    m_reset->bind(Control::key(Key::R));
    m_reset->bind(Control::gamepadButton(GamepadButton::Y));
    m_reset->bind(Control::touch(input::TouchControl::DoubleTap));
    m_height = &play.addAction("height", input::ActionType::Axis);
    m_height->bindComposite1D(Control::key(Key::Down), Control::key(Key::Up));
    m_height->bindComposite1D(Control::gamepadButton(GamepadButton::DPadDown), Control::gamepadButton(GamepadButton::DPadUp));
    m_height->bindComposite1D(Control::touch(input::TouchControl::SwipeDown), Control::touch(input::TouchControl::SwipeUp));
    m_toggleBounce = &play.addAction("bounce", input::ActionType::Button);
    m_toggleBounce->bind(Control::key(Key::B));
    m_toggleBounce->bind(Control::gamepadButton(GamepadButton::X));
}

void GravityDemo::changeHeight(f32 direction) {
    const f32 step = (direction > 0 ? m_dropHeight >= 20.0f : m_dropHeight > 20.0f) ? 5.0f : 1.0f;
    m_dropHeight = clamp(m_dropHeight + (direction > 0 ? step : -step), kMinDropHeight, kMaxDropHeight);
    gDropHeight.set(m_dropHeight);
    resetLanes();
}

void GravityDemo::handleActions(f64 deltaSeconds) {
    m_input.update(deltaSeconds);
    if (m_drop->pressed()) startDrop();
    if (m_reset->pressed()) resetLanes();
    if (m_toggleBounce->pressed()) {
        m_bounce = !m_bounce;
        gBounce.set(m_bounce);
        resetLanes();
    }
    // Height steps once on press, then repeats while held.
    const f32 direction = m_height->value();
    if (direction == 0.0f) {
        m_heightRepeat = 0.0f;
    } else if (m_height->pressed()) {
        changeHeight(direction);
        m_heightRepeat = 0.4f;
    } else {
        m_heightRepeat -= static_cast<f32>(deltaSeconds);
        if (m_heightRepeat <= 0.0f) {
            changeHeight(direction);
            m_heightRepeat = 0.08f;
        }
    }
}

void GravityDemo::resetLanes() {
    for (Lane& lane : m_lanes) {
        lane.world.clear();

        physics::BodyDesc platform;
        platform.type = physics::BodyType::Static;
        platform.shape = physics::Shape::makeBox(kPlatformHalfSize);
        platform.position = Vec3{0.0f, -kPlatformHalfSize.y, 0.0f};
        lane.world.createBody(platform);

        physics::BodyDesc ball;
        ball.shape = physics::Shape::makeSphere(kBallRadius);
        ball.position = Vec3{0.0f, m_dropHeight + kBallRadius, 0.0f};
        ball.material.restitution = m_bounce ? kRestitution : 0.0f;
        lane.ball = lane.world.createBody(ball);

        lane.previousBallPosition = ball.position;
        lane.landed = false;
        lane.fallTime = 0.0;
        lane.impactSpeed = 0.0;
    }
    m_state = State::Holding;
    m_simulationTime = 0.0;
    m_timestep.reset();
}

void GravityDemo::startDrop() {
    resetLanes();
    m_state = State::Dropping;
    m_autoDropTimer = 0.0;
    m_dropWallClock = platform::secondsNow();
    m_releasedThisFrame = true;
    NT_LOG_INFO(kLog, "Dropping from %.1f m%s", m_dropHeight, m_bounce ? " (bouncing)" : "");
}

void GravityDemo::stepLane(Lane& lane, f32 dt) {
    lane.previousBallPosition = lane.world.position(lane.ball);
    lane.world.step(dt);
    if (lane.landed) {
        return;
    }
    for (const physics::Contact& contact : lane.world.contacts()) {
        if (contact.approachSpeed <= 0.0f) {
            continue;
        }
        // The contact was found at the end of this step; recover the exact moment of impact.
        const f64 sinceImpact = physics::timeSinceImpact(contact.depth, contact.approachSpeed, lane.gravity);
        lane.landed = true;
        lane.justLanded = true;
        lane.fallTime = m_simulationTime + dt - sinceImpact;
        lane.impactSpeed = contact.approachSpeed - lane.gravity * sinceImpact;
        return;
    }
}

void GravityDemo::stepSimulation() {
    NT_PROFILE_ZONE("physics step");
    const f32 dt = static_cast<f32>(m_timestep.stepSeconds());
    // Each lane is its own physics world: step them in parallel on the job system.
    jobs::parallelFor(kLaneCount, 1, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            stepLane(m_lanes[i], dt);
        }
    }, jobs::Priority::High, "gravity lane");

    // Report landings here, on the main thread.
    for (Lane& lane : m_lanes) {
        if (lane.justLanded) {
            lane.justLanded = false;
            const f64 expectedTime = physics::freeFallTime(m_dropHeight, lane.gravity);
            const f64 expectedSpeed = physics::freeFallSpeed(m_dropHeight, lane.gravity);
            NT_LOG_INFO(kLog,
                        "%-8s g = %6.3f m/s^2  fall %.4f s (theory %.4f s, error %+.3f ms)  impact %6.3f m/s "
                        "(theory %6.3f m/s)  wall clock %.3f s",
                        lane.body->name, lane.gravity, lane.fallTime, expectedTime, (lane.fallTime - expectedTime) * 1000.0,
                        lane.impactSpeed, expectedSpeed, platform::secondsNow() - m_dropWallClock);
        }
    }
    m_simulationTime += dt;
}

void GravityDemo::onUpdate(DemoContext& context, f64 deltaSeconds) {
    NT_PROFILE_FUNCTION();
    handleActions(deltaSeconds);
    if (m_autorunRemaining > 0.0) {
        m_autorunRemaining -= deltaSeconds;
        if (m_autorunRemaining <= 0.0) {
            NT_LOG_INFO(kLog, "Autorun finished");
            context.requestQuit();
            return;
        }
        m_autorunNextDrop -= deltaSeconds;
        if (m_autorunNextDrop <= 0.0) {
            static constexpr f32 kHeights[] = {10.0f, 40.0f, 3.0f, 100.0f};
            m_dropHeight = kHeights[m_autorunPhase % NT_ARRAY_COUNT(kHeights)];
            m_bounce = (m_autorunPhase % 2) == 0;
            ++m_autorunPhase;
            m_autorunNextDrop = 5.0;
            startDrop();
        }
    }

    if (m_state == State::Holding && m_autoDropTimer > 0.0) {
        m_autoDropTimer -= deltaSeconds;
        if (m_autoDropTimer <= 0.0) {
            startDrop();
        }
    }

    if (m_state == State::Dropping) {
        // The frame that releases the balls must not simulate time that passed before the release.
        const u32 steps = m_timestep.advance(m_releasedThisFrame ? 0.0 : deltaSeconds);
        m_releasedThisFrame = false;
        for (u32 i = 0; i < steps; ++i) {
            stepSimulation();
        }
    }
}

void GravityDemo::onRender(DemoContext& context, rhi::CommandList* commands) {
    NT_PROFILE_FUNCTION();
    render::ShapeRenderer2D& shapes = *context.shapes;
    const platform::Extent2D extent = context.extent;
    const f32 aspect = static_cast<f32>(extent.width) / static_cast<f32>(extent.height);

    // Frame the scene from the platform bottoms to just above the starting ball, leaving room at the
    // top for the header and at the bottom for the lane labels.
    const f32 sceneTop = m_dropHeight + 2.0f * kBallRadius + 0.5f;
    const f32 sceneBottom = -2.0f * kPlatformHalfSize.y;
    render::Camera2D camera;
    camera.viewHeight = max((sceneTop - sceneBottom) / (1.0f - kHeaderFraction - kFooterFraction), 6.0f);
    const f32 viewBottom = sceneBottom - camera.viewHeight * kFooterFraction;
    camera.center = Vec2{0.0f, viewBottom + camera.viewHeight * 0.5f};
    const f32 viewTop = viewBottom + camera.viewHeight;
    const f32 viewWidth = camera.viewWidth(aspect);
    const f32 pixel = camera.worldUnitsPerPixel(extent.height);
    const f32 laneWidth = viewWidth / kLaneCount;

    shapes.begin(camera, extent);

    // Height grid lines (every 1, 5 or 10 m depending on the drop height).
    const f32 spacing = gridSpacingFor(m_dropHeight);
    const LinearColor gridColor = colorFromSrgb8(255, 255, 255, 18);
    const u32 gridLines = static_cast<u32>(sceneTop / spacing);
    for (u32 line = 1; line <= gridLines; ++line) {
        const f32 y = spacing * static_cast<f32>(line);
        shapes.drawRect(Vec2{0.0f, y}, Vec2{viewWidth * 0.5f, pixel * 0.5f}, gridColor);
    }

    // Lane dividers.
    const LinearColor dividerColor = colorFromSrgb8(255, 255, 255, 28);
    for (u32 i = 1; i < kLaneCount; ++i) {
        const f32 x = -viewWidth * 0.5f + laneWidth * static_cast<f32>(i);
        shapes.drawRect(Vec2{x, (viewTop + viewBottom) * 0.5f}, Vec2{pixel * 0.5f, camera.viewHeight * 0.5f}, dividerColor);
    }

    const f32 alpha = m_state == State::Dropping ? static_cast<f32>(m_timestep.alpha()) : 1.0f;
    const LinearColor startColor = colorFromSrgb8(255, 214, 102, 70);
    const LinearColor platformColor = colorFromSrgb8(120, 124, 136);
    for (u32 i = 0; i < kLaneCount; ++i) {
        const Lane& lane = m_lanes[i];
        const f32 laneX = -viewWidth * 0.5f + laneWidth * (static_cast<f32>(i) + 0.5f);

        // Starting height marker.
        shapes.drawRect(Vec2{laneX, m_dropHeight}, Vec2{laneWidth * 0.3f, pixel}, startColor);

        // Platform (drawn from its physics shape).
        shapes.drawRect(Vec2{laneX, -kPlatformHalfSize.y}, Vec2{kPlatformHalfSize.x, kPlatformHalfSize.y}, platformColor);

        // Ball, interpolated between the last two physics steps for smooth motion at any frame rate.
        const Vec3 position = lerp(lane.previousBallPosition, lane.world.position(lane.ball), alpha);
        shapes.drawCircle(Vec2{laneX + position.x, position.y}, kBallRadius, lane.color);
    }
    shapes.render(commands);

    drawHud(context, commands, viewTop, camera.viewHeight);
}

void GravityDemo::drawHud(DemoContext& context, rhi::CommandList* commands, f32 viewTop, f32 viewHeight) {
    render::ShapeRenderer2D& shapes = *context.shapes;
    const platform::Extent2D extent = context.extent;
    const f32 s = uiScale(extent);
    const f32 width = static_cast<f32>(extent.width);
    const f32 height = static_cast<f32>(extent.height);
    char text[128];

    shapes.beginScreen(extent);

    // Header.
    render::drawText(shapes, Vec2{20.0f * s, 16.0f * s}, "GRAVITY", 3.0f * s, kTextColor);
    formatString(text, sizeof(text), "drop %.0f m  \xC2\xB7  %s  \xC2\xB7  vacuum, real time", static_cast<f64>(m_dropHeight),
                 m_bounce ? "bouncing" : "no bounce");
    render::drawText(shapes, Vec2{20.0f * s, 16.0f * s + 30.0f * s}, text, 2.0f * s, kMutedColor);
    if (m_state == State::Dropping) {
        formatString(text, sizeof(text), "t = %.2f s", m_simulationTime);
        const Vec2 size = render::measureText(text, 3.0f * s);
        render::drawText(shapes, Vec2{width - size.x - 20.0f * s, 16.0f * s}, text, 3.0f * s, kTextColor);
    }

    // Lane labels, starting just below the platforms.
    const f32 platformBottomY = (viewTop - (-2.0f * kPlatformHalfSize.y)) / viewHeight * height;
    const f32 laneWidth = width / kLaneCount, room = laneWidth - 12.0f;
    for (u32 i = 0; i < kLaneCount; ++i) {
        const Lane& lane = m_lanes[i];
        const f32 centerX = laneWidth * (static_cast<f32>(i) + 0.5f);
        f32 y = platformBottomY + 12.0f * s;
        drawCentered(shapes, centerX, y, lane.body->name, 3.0f * s, lane.color, room);
        y += 30.0f * s;
        formatString(text, sizeof(text), "g = %.3f m/s\xC2\xB2", lane.gravity);
        drawCentered(shapes, centerX, y, text, 2.0f * s, kTextColor, room);
        y += 20.0f * s;
        if (lane.landed) {
            formatString(text, sizeof(text), "fell in %.3f s", lane.fallTime);
            drawCentered(shapes, centerX, y, text, 2.0f * s, kTextColor, room);
        } else if (m_state == State::Dropping) {
            drawCentered(shapes, centerX, y, "falling\xE2\x80\xA6", 2.0f * s, kMutedColor, room);
        } else {
            drawCentered(shapes, centerX, y, "ready", 2.0f * s, kMutedColor, room);
        }
        y += 20.0f * s;
        formatString(text, sizeof(text), "theory %.3f s", physics::freeFallTime(m_dropHeight, lane.gravity));
        drawCentered(shapes, centerX, y, text, 2.0f * s, kMutedColor, room);
    }

    // Controls.
    const char* help = "SPACE/A/tap drop   R/Y reset   \xE2\x86\x91\xE2\x86\x93 height   B/X bounce   P profile   ESC menu";
    const f32 helpWidth = width - 40.0f, helpScale = render::fitText(help, helpWidth, 2.0f * s, min(2.0f * s, 2.0f));
    const String lines = render::wrapText(help, helpWidth, helpScale);
    const Vec2 helpSize = render::measureText(lines, helpScale);
    render::drawText(shapes, Vec2{(width - helpSize.x) * 0.5f, height - helpSize.y - 14.0f * s}, lines, helpScale, kMutedColor);

    shapes.render(commands);
}

} // namespace sandbox
