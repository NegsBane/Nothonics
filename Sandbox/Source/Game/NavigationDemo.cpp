#include <Game/NavigationDemo.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using ai::Call;
using ai::Status;
using input::Control;

namespace {
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
constexpr Vec3 kStart{-15.4f, 0, 15.8f};
constexpr f32 kLift = kHumanHeight * 0.5f;
constexpr Vec3 kPosts[3][4] = {{{-14, 0, -12}, {-14, 0, 2}, {-5, 0, 2}, {-5, 0, -12}}, {{14, 0, -12}, {14, 0, 6}, {4, 0, 6}, {4, 0, -12}}, {{-8, 0, 9}, {8, 0, 9}, {8, 0, 13}, {-8, 0, 13}}};
// What a guard does, best first. Read again in every frame, so that seeing somebody ends a patrol at once.
constexpr StringView kGuardTree = R"({
  "select": [
    {"sequence": [{"if": "Sees"}, {"do": "Chase", "speed": 4.4}]},
    {"sequence": [{"if": "$last"}, {"do": "Look", "speed": 3.2}, {"do": "Search", "seconds": 5}]},
    {"sequence": [{"do": "Patrol", "speed": 1.4}, {"wait": 1.5, "spread": 1}]}
  ],
  "reactive": true
})";
} // namespace

void NavigationDemo::Guard::go(Vec3 to, f32 speed) {
    ecs::World& world = demo->world();
    NavAgent& agent = *world.getMut<NavAgent>(person.entity);
    agent.agent.speed = speed;
    if (!agent.goal || length(*agent.goal - to) > 0.3f) agent.goal = to;
}
bool NavigationDemo::Guard::arrived() const {
    const NavAgent& agent = *demo->world().get<NavAgent>(person.entity);
    return agent.goal && length(Vec3{person.feet().x, 0, person.feet().z} - Vec3{agent.goal->x, 0, agent.goal->z}) < 0.7f;
}
void NavigationDemo::Guard::halt() { demo->world().getMut<NavAgent>(person.entity)->goal.reset(); }

void NavigationDemo::wall(Vec3 at, Vec3 size, render::MaterialId material, Quat turned) {
    block(at, size, material, 0.0f, turned);
    m_level.add(geometry::makeCube(size).toMesh(), Transform{at, turned, Vec3{1.0f}}.toMat4());
}

void NavigationDemo::buildYard() {
    ground(44.0f);
    m_level = {};
    m_level.add(geometry::makeCube({44, 1, 44}).toMesh(), Mat4::translation({0, -0.5f, 0}));
    const render::MaterialId stone = paint(0x8D99A6, 0.8f), brick = paint(0xA4583E, 0.85f), deck = paint(0xD08C4A, 0.7f), wood = paint(0x9C6B3C, 0.8f);
    // Around it
    wall({0, 1.0f, -18}, {37, 2, 0.6f}, brick), wall({0, 1.0f, 18}, {37, 2, 0.6f}, brick), wall({-18.2f, 1.0f, 0}, {0.6f, 2, 36.6f}, brick), wall({18.2f, 1.0f, 0}, {0.6f, 2, 36.6f}, brick);
    // Rooms in the middle, with a gate that opens
    wall({-7.2f, 1.2f, 4.5f}, {10, 2.4f, 0.5f}, brick), wall({7.2f, 1.2f, 4.5f}, {10, 2.4f, 0.5f}, brick);
    wall({-9.5f, 1.2f, -3.5f}, {0.5f, 2.4f, 10}, brick), wall({9.5f, 1.2f, -3.5f}, {0.5f, 2.4f, 10}, brick);
    wall({0, 1.2f, -6.0f}, {8, 2.4f, 0.5f}, brick), wall({0, 1.2f, -1.0f}, {0.5f, 2.4f, 5}, brick);
    m_gate = block({0, 1.1f, 4.5f}, {4.4f, 2.2f, 0.2f}, wood, 1.0f);
    world().getMut<RigidBody>(m_gate)->type = physics::BodyType::Kinematic;
    world().add(m_gate, NavBlocker{.halfExtents = {2.2f, 1.1f, 0.2f}});
    // Where the player starts, out of sight
    wall({-12.6f, 1.0f, 15.9f}, {0.4f, 2, 3.6f}, brick);
    // A deck with a ramp, from which one can jump down
    wall({12.5f, 0.75f, -14.0f}, {7, 1.5f, 5}, deck);
    const f32 slope = 0.33f, run = 1.5f / sin(slope);
    wall({9.0f - cos(slope) * run * 0.5f + sin(slope) * 0.1f, 0.75f - cos(slope) * 0.1f, -14.6f}, {run, 0.2f, 2.4f}, deck, about({0, 0, 1}, slope));
    // Things that stand around
    const Vec3 crates[] = {{-13, 0, 7}, {-12, 0, 8}, {-4, 0, 11}, {5, 0, 12}, {13, 0, 1}, {12, 0, -5}, {-13.5f, 0, -6}, {-5, 0, -10}, {3, 0, -11}, {-3, 0, 1}, {5, 0, -1}};
    for (const Vec3 at : crates) wall(at + Vec3{0, 0.55f, 0}, {1.5f, 1.1f, 1.5f}, stone, about({0, 1, 0}, at.x * 0.7f));
}

bool NavigationDemo::build() {
    free = false;
    buildYard();
    const navigation::NavMeshSettings settings{.cellSize = 0.15f, .agentRadius = 0.35f, .climb = 0.35f};
    if (!navigation::NavMeshBuilder(settings, m_level).build(m_mesh)) return false;
    world().create(LocalTransform{}, NavSurface{&m_mesh});
    NavConnector jump;
    jump.to = {12.5f, 0.0f, -10.4f};
    jump.twoWay = false;
    world().create(LocalTransform{Transform::fromTranslation({12.5f, 1.5f, -12.0f})}, move(jump));

    m_playerKit.make(engine(), {});
    static constexpr u32 kUniform[] = {0, 0, 0, 0x2B3A55, 0x23262C, 0x1C1410, 0, 0xB08A2E};
    m_guardKit.make(engine(), {.armor = true, .build = 1.06f}, kUniform);
    m_player.create(engine(), m_playerKit, kStart, 0.0f);
    m_player.led = true;
    NavAgent agent;
    agent.agent.speed = 2.2f, agent.agent.radius = 0.32f, agent.agent.priority = 0.8f;
    agent.lift = kLift;
    world().add(m_player.entity, move(agent));

    m_senses.emplace();
    m_target = m_senses->addTarget({.group = 1});
    buildGuards();
    m_chance = 1;
    while (m_walkers.size() < static_cast<u32>(m_crowd)) addWalker();

    m_go = &controls().addAction("go", input::ActionType::Button);
    m_go->bind(Control::mouse(input::MouseControl::Left));
    m_run = button("run", platform::Key::LeftShift, platform::GamepadButton::LeftShoulder);
    m_walk = &controls().addAction("walk", input::ActionType::Vector2);
    m_walk->bindComposite2D(Control::key(platform::Key::W), Control::key(platform::Key::S), Control::key(platform::Key::A), Control::key(platform::Key::D));
    m_walk->bindStick(Control::gamepadAxis(platform::GamepadAxis::LeftX), Control::gamepadAxis(platform::GamepadAxis::LeftY)).process(input::Processor::radialDeadZone(0.2f));
    m_again = button("again", platform::Key::R);
    m_door = button("gate", platform::Key::E, platform::GamepadButton::X);
    m_whistle = button("whistle", platform::Key::F, platform::GamepadButton::Y);
    m_marker = decor({0, -1, 0}, cylinder(0.3f, 0.02f), glow(0x40FF90, 2000.0f));
    m_orbit.angles.pitch = -0.95f;
    m_orbit.distance = 19.0f;
    m_orbit.nearest = 5.0f, m_orbit.farthest = 45.0f;
    m_orbit.target = kStart;
    m_orbit.jump();
    return true;
}

void NavigationDemo::buildGuards() {
    m_library.condition<Guard>("Sees", [](Guard& g, const Call& call) {
        const ai::Percept* const percept = g.demo->m_senses->best(g.observer);
        if (percept) call.memory.set(Name("last"), percept->position);
        return percept && percept->visible;
    });
    m_library.action<Guard>("Chase", [](Guard& g, const Call& call) {
        g.does = "Stop right there!";
        g.go(call.memory.get(Name("last")).asVector(), call.number("speed", 4.0f));
        // Friends who are near come too.
        for (Guard& other : g.demo->m_guards) {
            if (&other != &g && length(other.person.feet() - g.person.feet()) < 14.0f) g.demo->m_senses->tell(other.observer, g.demo->m_target, call.memory.get(Name("last")).asVector());
        }
        return Status::Running;
    });
    m_library.action<Guard>("Look", [](Guard& g, const Call& call) {
        g.does = "What was that?";
        g.go(call.memory.get(Name("last")).asVector(), call.number("speed", 3.0f));
        return g.arrived() || call.time > 12.0f ? Status::Success : Status::Running;
    });
    m_library.action<Guard>("Search", [](Guard& g, const Call& call) {
        g.does = "Where did they go?";
        if (call.first || g.arrived()) g.go(call.memory.get(Name("last")).asVector() + Vec3{call.random.nextFloat() - 0.5f, 0, call.random.nextFloat() - 0.5f} * 9.0f, 2.0f);
        if (call.time < call.number("seconds", 5.0f)) return Status::Running;
        call.memory.remove(Name("last"));
        return Status::Success;
    });
    m_library.action<Guard>("Patrol", [](Guard& g, const Call& call) {
        g.does = "";
        if (call.first) g.waypoint = (g.waypoint + 1) % 4;
        g.go(kPosts[g.post][g.waypoint], call.number("speed", 1.5f));
        return g.arrived() || call.time > 25.0f ? Status::Success : Status::Running;
    });
    String error;
    if (!ai::loadBehaviorTree(kGuardTree, m_library, m_tree, &error)) NT_LOG_ERROR("Navigation", "Guards: %s", error.cStr());
    for (u32 i = 0; i < kGuards; ++i) {
        Guard& guard = m_guards[i];
        guard.demo = this;
        guard.post = i, guard.waypoint = 0;
        guard.memory.clear();
        guard.person.create(engine(), m_guardKit, kPosts[i][0], 0.0f);
        guard.person.led = true;
        NavAgent agent;
        agent.agent.radius = 0.36f, agent.agent.priority = 0.7f;
        agent.lift = kLift;
        world().add(guard.person.entity, move(agent));
        guard.run = makeUnique<ai::BehaviorRun>(m_tree, i + 1);
        guard.observer = m_senses->addObserver({.sight = 13.0f, .viewAngle = 100.0f, .nearby = 1.5f, .reactionTime = 0.8f, .forgetTime = 6.0f});
    }
}

void NavigationDemo::hide() {
    m_player.teleport(kStart, 0.0f);
    world().getMut<NavAgent>(m_player.entity)->goal.reset();
    m_senses->removeTarget(m_target);
    m_target = m_senses->addTarget({.group = 1});
    for (Guard& guard : m_guards) guard.memory.remove(Name("last"));
    m_safe = kSafe;
}

void NavigationDemo::restart() {
    hide();
    for (Guard& guard : m_guards) {
        guard.person.teleport(kPosts[guard.post][0], 0.0f);
        guard.halt();
        guard.waypoint = 0;
        guard.memory.clear();
        guard.run = makeUnique<ai::BehaviorRun>(m_tree, guard.post + 1);
    }
    m_caught = 0;
    m_gateOpen = false;
    m_orbit.jump();
}

void NavigationDemo::clear() {
    for (Guard& guard : m_guards) guard.person.destroy(), guard.run.reset();
    m_player.destroy();
    m_walkers.clear();
    m_senses.reset();
}

Vec3 NavigationDemo::somewhere() {
    Pcg32 random(m_chance++ * 7919);
    return {random.nextFloat() * 33.0f - 16.5f, 0, random.nextFloat() * 33.0f - 16.5f};
}

void NavigationDemo::addWalker() {
    const u32 colors[] = {0xE4572E, 0x17BEBB, 0xFFC914, 0x2E86AB, 0x76B041, 0xA23B72};
    const navigation::NavPoint at = engine().navigation().nearest(somewhere(), 4.0f);
    const Vec3 place = at.valid() ? at.position : somewhere();
    const Entity walker = decor(place + Vec3{0, 0.55f, 0}, capsule(0.22f, 0.33f), paint(colors[m_walkers.size() % 6], 0.6f));
    NavAgent agent;
    agent.agent.radius = 0.28f, agent.agent.height = 1.1f, agent.agent.speed = 1.4f + 0.1f * static_cast<f32>(m_walkers.size() % 8), agent.agent.priority = 0.3f;
    agent.lift = 0.55f;
    agent.goal = somewhere();
    world().add(walker, move(agent));
    m_walkers.push(walker);
}

void NavigationDemo::frame(f32 dt) {
    m_orbit.rotate(lookInput(dt));
    m_orbit.zoom(exp(-0.12f * engine().input().state().wheel.y));
    if (m_door->pressed() || (unattended() && frames() == 60)) m_gateOpen = !m_gateOpen;
    NavAgent& agent = *world().getMut<NavAgent>(m_player.entity);
    agent.agent.speed = m_run->down() ? 5.2f : 2.4f;
    if (unattended() && frames() == 5) agent.goal = Vec3{-3.5f, 0, -4.0f};
    if (m_again->pressed()) restart();
    // By the keys: always to a place a little ahead
    const Vec2 stick = m_walk->vector();
    const Vec3 walk = about({0, 1, 0}, m_orbit.angles.yaw).rotate({stick.x, 0, -stick.y});
    if (length(walk) > 0.1f) agent.goal = m_player.feet() + walk * 1.5f, m_steers = true;
    else if (m_steers) agent.goal.reset(), m_steers = false;
    Ray ray;
    if (m_go->down() && rayFromMouse(ray)) {
        physics::RayHit hit;
        if (physics().raycast(ray.origin, ray.direction, 200.0f, hit)) agent.goal = hit.position, m_steers = false;
    }
    world().getMut<LocalTransform>(m_marker)->value.translation = agent.goal && !m_steers ? *agent.goal + Vec3{0, 0.03f, 0} : Vec3{0, -1, 0};
    engine().drawNavigation = m_drawing;

    while (m_walkers.size() < static_cast<u32>(m_crowd)) addWalker();
    while (m_walkers.size() > static_cast<u32>(m_crowd)) world().destroyRecursive(m_walkers.back()), m_walkers.pop();
    for (const Entity walker : m_walkers) {
        const NavAgent& walks = *world().get<NavAgent>(walker);
        if (walks.state == navigation::AgentState::Arrived || walks.state == navigation::AgentState::Unreachable || walks.state == navigation::AgentState::Idle) world().getMut<NavAgent>(walker)->goal = somewhere();
    }

    if (!m_cones) return;
    render::DebugDraw& draw = engine().debugDraw();
    for (const Guard& guard : m_guards) {
        const Vec3 eyes = guard.person.shownFeet() + Vec3{0, 0.05f, 0};
        const ai::Percept* const percept = m_senses->best(guard.observer);
        const LinearColor color = percept && percept->visible ? LinearColor{1, 0.15f, 0.1f, 1} : percept ? LinearColor{1, 0.7f, 0.1f, 1} : LinearColor{0.2f, 0.8f, 0.4f, 1};
        Vec3 before = eyes;
        for (u32 i = 0; i <= 20; ++i) {
            const Vec3 way = about({0, 1, 0}, (static_cast<f32>(i) / 20.0f - 0.5f) * 1.745f).rotate(guard.person.facing());
            physics::RayHit hit;
            physics::QueryFilter filter;
            filter.dynamics = filter.kinematics = false;
            const f32 far = physics().raycast(eyes + Vec3{0, 1.5f, 0}, way, 13.0f, hit, filter) ? hit.distance : 13.0f;
            const Vec3 end = eyes + way * far;
            draw.line(before, end, color);
            before = end;
        }
        draw.line(before, eyes, color);
    }
}

void NavigationDemo::step(f32 dt) {
    // The gate slides, and those who want through wait or go around.
    m_open += clamp((m_gateOpen ? 1.0f : 0.0f) - m_open, -dt * 0.8f, dt * 0.8f);
    world().getMut<LocalTransform>(m_gate)->value.translation = {4.4f * m_open, 1.1f, 4.5f + 0.4f * min(m_open * 6.0f, 1.0f)};

    const Vec3 feet = m_player.feet();
    m_senses->moveTarget(m_target, feet + Vec3{0, 1.3f, 0});
    m_sinceStep += dt * length(m_player.velocity());
    if (m_sinceStep > 1.4f) { // running is heard, walking hardly
        m_sinceStep = 0.0f;
        m_senses->makeNoise(feet, m_run->down() ? 9.0f : 2.0f, m_target);
    }
    if (m_whistle->pressed()) m_senses->makeNoise(feet, 25.0f, m_target);
    for (Guard& guard : m_guards) m_senses->moveObserver(guard.observer, guard.person.feet() + Vec3{0, 1.65f, 0}, guard.person.facing());
    m_senses->update(dt, [&](Vec3 from, Vec3 to) {
        if (m_safe > 0.0f) return true;
        physics::RayHit hit;
        physics::QueryFilter filter;
        filter.dynamics = false;
        filter.ignore = m_player.controller() ? m_player.controller()->body() : physics::BodyId{};
        // Guards see over each other, and the crowd hides nobody.
        return physics().raycast(from, normalize(to - from), length(to - from), hit, filter) && !world().has<Character>(engine().entityOf(hit.body));
    });
    m_safe = max(m_safe - dt, 0.0f);
    for (Guard& guard : m_guards) {
        guard.run->update(guard, guard.memory, dt);
        if (m_safe <= 0.0f && length(guard.person.feet() - feet) < 0.95f) {
            ++m_caught;
            hide();
            break;
        }
    }
}

void NavigationDemo::follow(f32 dt) {
    m_orbit.target = m_player.shownFeet() + Vec3{0, 0.8f, 0};
    m_orbit.update(dt, [&](Vec3 from, Vec3 to, f32 radius) {
        // From above, walls may stand between the camera and the player, as long as it is not inside of one.
        bool inside = to.y < radius;
        physics::QueryFilter filter;
        filter.dynamics = false;
        physics().overlap(physics::Shape::makeSphere(radius), {to, {}}, [&](const physics::OverlapHit& hit) { inside |= hit.depth > 0.0f; }, filter);
        return inside ? engine().cameraBlocked(from, to, radius, m_player.entity) : 1.0f;
    });
    look = m_orbit.pose().transform();
}

void NavigationDemo::overlay(ui::Context& ui) {
    // What the guards say, above their heads
    for (const Guard& guard : m_guards) {
        if (*guard.does) writeAt(ui, guard.person.shownFeet() + Vec3{0, 2.1f, 0}, 22.0f, guard.does, ui::Color::hex(0xFFD23F));
    }
}

void NavigationDemo::widgets(ui::Context& ui) {
    ui.labelFormat("%u walkers, %u polygons, caught %u times", m_walkers.size(), static_cast<u32>(m_mesh.polygons().size()), m_caught);
    ui.slider("Walkers", m_crowd, 0, 200);
    ui.checkbox("Gate is open (E)", m_gateOpen);
    ui.checkbox("What the guards see", m_cones);
    ui.checkbox("Navigation mesh and ways", m_drawing);
    if (ui.button("Start again (R)")) restart();
    ui.paragraph("Left mouse button: go there. WASD: walk. Shift: run, which is heard. F: whistle. E: the gate. R: start again. Right mouse button and wheel: the camera.");
}

} // namespace sandbox
