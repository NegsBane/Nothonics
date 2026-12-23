// Agents that find their way, and interfaces on the screen, without a GPU.

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/PathFinder.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Runtime/LevelGround.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;
using navigation::AgentState;
using navigation::NavMesh;

namespace {

constexpr f64 kStep = 1.0 / 60.0;

// A rectangle, with the middle at the origin.
NavMesh makeFloor(f32 width, f32 depth) {
    const f32 x = width * 0.5f, z = depth * 0.5f;
    Array<Vec3> positions;
    positions.pushAll(Vec3{-x, 0, -z}, Vec3{-x, 0, z}, Vec3{x, 0, z}, Vec3{x, 0, -z});
    Array<u32> corners;
    corners.pushAll(0u, 1u, 2u, 3u);
    const u16 count = 4;
    NavMesh mesh;
    NT_ASSERT(mesh.build(move(positions), move(corners), {&count, 1}), "");
    return mesh;
}

struct Game {
    Engine engine;
    ecs::World* world = nullptr;
    ecs::EventCursor<NavEvent> events;
    explicit Game(const EngineDesc& desc = {}) {
        if (engine.initialize(nullptr, desc)) world = &engine.world();
    }
    Entity at(Vec3 position) { return world->create(LocalTransform{Transform::fromTranslation(position)}); }
    Vec3 position(Entity e) const { return world->get<LocalTransform>(e)->value.translation; }
    AgentState state(Entity e) const { return world->get<NavAgent>(e)->state; }
    // Seconds until it is there, or -1. nearest: to a place, on the way.
    f32 walk(Entity e, f32 most, Vec3 beside = {}, f32* nearest = nullptr) {
        for (u32 i = 0; i < static_cast<u32>(most * 60.0f); ++i) {
            engine.update(kStep);
            if (nearest) *nearest = min(*nearest, length(Vec3{position(e).x - beside.x, 0, position(e).z - beside.z}));
            if (state(e) == AgentState::Arrived) return static_cast<f32>(i) / 60.0f;
        }
        return -1.0f;
    }
};

} // namespace

NT_TEST(RuntimeNavigation, AgentsWalkAroundThings) {
    Game g;
    const NavMesh floor = makeFloor(20, 20);
    g.world->add(g.at({}), NavSurface{&floor});
    const Entity crate = g.at({0, 0.5f, 0});
    g.world->add(crate, NavBlocker{.halfExtents = {2, 0.5f, 2}});
    const Entity guard = g.at({-6, 0, 0});
    NavAgent agent;
    agent.goal = Vec3{6, 0, 0};
    g.world->add(guard, agent);
    f32 nearest = 100.0f;
    const f32 time = g.walk(guard, 10.0f, {}, &nearest);
    NT_EXPECT(time > 3.5f && time < 5.5f && nearest > 2.3f && length(g.position(guard) - Vec3(6, 0, 0)) < 0.3f);
    // -z of the entity is ahead: it came from the side.
    NT_EXPECT(g.world->get<LocalTransform>(guard)->value.rotation.rotate({0, 0, -1}).x > 0.6f);
    u32 arrived = 0;
    g.world->read(g.events, [&](const NavEvent& e) { arrived += e.entity == guard && e.state == AgentState::Arrived; });
    NT_EXPECT(arrived == 1 && g.engine.entityOf(g.engine.agentOf(guard)) == guard);

    // The crate is gone: straight back. It is drawn between the steps.
    g.world->destroy(crate);
    g.world->getMut<NavAgent>(guard)->goal = Vec3{-6, 0, 0};
    for (u32 i = 0; i < 60; ++i) g.engine.update(kStep);
    const Vec3 before = g.position(guard);
    g.engine.update(1.5 * kStep);
    const f32 drawn = g.world->get<WorldTransform>(guard)->matrix.translation().x, now = g.position(guard).x;
    NT_EXPECT(now < before.x && drawn > now + 0.005f && drawn < before.x + 0.05f);
    nearest = 100.0f;
    NT_EXPECT(g.walk(guard, 10.0f, {}, &nearest) > 0.0f && nearest < 0.2f);

    // Put elsewhere by the game, it goes on from there. Without a goal it stops.
    g.world->getMut<NavAgent>(guard)->goal = Vec3{0, 0, 8};
    g.engine.update(kStep);
    g.world->getMut<LocalTransform>(guard)->value.translation = {5, 0, -8};
    for (u32 i = 0; i < 30; ++i) g.engine.update(kStep);
    NT_EXPECT(g.position(guard).z > -8.0f && g.position(guard).z < -5.0f && g.position(guard).x > 3.0f);
    g.world->getMut<NavAgent>(guard)->goal.reset();
    for (u32 i = 0; i < 60; ++i) g.engine.update(kStep);
    NT_EXPECT(g.state(guard) == AgentState::Idle && length(g.world->get<NavAgent>(guard)->velocity) < 0.01f);
    // One goes and one comes in the same step.
    g.world->remove<NavAgent>(guard);
    const Entity other = g.at({3, 0, 3});
    g.world->add(other, agent);
    g.engine.update(kStep);
    NT_EXPECT(g.engine.crowd().size() == 1 && !g.engine.agentOf(guard).valid() && g.engine.agentOf(other).valid());
    g.world->destroy(other);
    g.engine.update(kStep);
    NT_EXPECT(g.engine.crowd().size() == 0 && !g.engine.agentOf(guard).valid());
}

NT_TEST(RuntimeNavigation, CharactersAndBodies) {
    Game g;
    const NavMesh floor = makeFloor(20, 20);
    g.world->add(g.at({}), NavSurface{&floor});
    g.world->add(g.at({0, -0.5f, 0}), Collider{physics::Shape::makeBox({20, 0.5f, 20}), {}, {}, false});
    const Entity walker = g.at({-5, 1.0f, 0}), robot = g.at({-5, 0.5f, 4});
    Character character;
    const f32 center = character.desc.halfHeight + character.desc.radius;
    g.world->add(walker, character);
    NavAgent agent;
    agent.goal = Vec3{5, 0, 0};
    g.world->add(walker, agent);
    g.world->add(robot, Collider{physics::Shape::makeBox({0.4f, 0.5f, 0.4f}), {}, {}, false});
    g.world->add(robot, RigidBody{.type = physics::BodyType::Kinematic});
    agent.goal = Vec3{5, 0, 4};
    agent.lift = 0.5f;
    g.world->add(robot, agent);
    const f32 time = g.walk(walker, 10.0f);
    NT_EXPECT(time > 2.5f && time < 5.0f);
    NT_EXPECT(length(g.position(walker) - Vec3(5, center, 0)) < 0.4f && g.world->get<Character>(walker)->grounded);
    NT_EXPECT(g.state(robot) == AgentState::Arrived || g.walk(robot, 2.0f) >= 0.0f);
    NT_EXPECT(length(g.position(robot) - Vec3(5, 0.5f, 4)) < 0.4f && length(g.engine.physics().position(g.engine.bodyOf(robot)) - g.position(robot)) < 0.1f);
    // Far from any ground: it does not fall over it.
    g.world->getMut<NavAgent>(robot)->goal = Vec3{5, 0, 400};
    for (u32 i = 0; i < 300; ++i) g.engine.update(kStep);
    NT_EXPECT(g.state(robot) == AgentState::Unreachable && g.position(robot).z < 10.1f);
}

NT_TEST(RuntimeNavigation, FollowsOthers) {
    Game g;
    const NavMesh floor = makeFloor(40, 40);
    g.world->add(g.at({}), NavSurface{&floor});
    const Entity player = g.at({0, 0, 15}), dog = g.at({0, 0, -15});
    NavAgent agent;
    agent.follow = player;
    agent.stopDistance = 3.0f;
    g.world->add(dog, agent);
    NT_EXPECT(g.walk(dog, 12.0f) > 6.0f);
    const f32 distance = length(g.position(dog) - g.position(player));
    NT_EXPECT(distance > 2.3f && distance < 3.1f);
    for (u32 i = 0; i < 600; ++i) {
        g.world->getMut<LocalTransform>(player)->value.translation = Vec3{sin(static_cast<f32>(i) * 0.003f) * 15.0f, 0, cos(static_cast<f32>(i) * 0.003f) * 15.0f};
        g.engine.update(kStep);
    }
    NT_EXPECT(length(g.position(dog) - g.position(player)) < 5.0f);
    g.world->destroy(player);
    for (u32 i = 0; i < 60; ++i) g.engine.update(kStep);
    NT_EXPECT(g.state(dog) == AgentState::Idle);
}

NT_TEST(RuntimeNavigation, ConnectorsAndTheOrigin) {
    Game g;
    const NavMesh floor = makeFloor(10, 10);
    g.world->add(g.at({}), NavSurface{&floor});
    g.world->add(g.at({14, 1, 0}), NavSurface{&floor}); // 4 meters farther, and higher
    const Entity landing = g.at({9.5f, 1, 0}), jump = g.at({4.5f, 0, 0});
    g.world->add(jump, NavConnector{.target = landing, .enabled = false});
    const Entity cat = g.at({-3, 0, 2});
    NavAgent agent;
    agent.goal = Vec3{16, 1, -2};
    g.world->add(cat, agent);
    for (u32 i = 0; i < 300; ++i) g.engine.update(kStep);
    NT_EXPECT(g.state(cat) == AgentState::Unreachable && g.position(cat).x < 5.1f);
    // The ground does not change when the way is opened.
    const u32 revision = g.engine.navigation().revision();
    g.world->getMut<NavConnector>(jump)->enabled = true;
    g.engine.update(kStep);
    NT_EXPECT(g.engine.navigation().revision() == revision && g.engine.navigation().linkEnabled(g.engine.navLinkOf(jump)));
    g.world->getMut<NavAgent>(cat)->goal = Vec3{16, 1, -2.05f};
    f32 highest = 0.0f;
    bool shifted = false;
    Vec3 origin{};
    for (u32 i = 0; i < 600 && g.state(cat) != AgentState::Arrived; ++i) {
        g.engine.update(kStep);
        highest = max(highest, g.position(cat).y);
        if (g.state(cat) == AgentState::OnLink && !shifted) {
            // Everything moves in the middle of the jump.
            g.engine.shiftOrigin({640, 0, -64});
            origin = {640, 0, -64};
            shifted = true;
        }
    }
    NT_EXPECT(shifted && g.state(cat) == AgentState::Arrived && highest > 1.05f);
    NT_EXPECT(length(g.position(cat) + origin - Vec3(16, 1, -2.05f)) < 0.3f);
    NT_EXPECT(g.engine.navigation().revision() == revision);
}

NT_TEST(RuntimeInterface, ScreensInOrder) {
    Game g;
    ui::View behind, front;
    NT_REQUIRE(behind.load(R"({"root": {"flow": "stack", "children": [{"id": "a", "button": true, "width": 100, "height": 100}, {"id": "b", "button": true, "width": 100, "height": 100, "anchor": [1, 1]}]}})"));
    NT_REQUIRE(front.load(R"({"root": {"flow": "stack", "children": [{"id": "a", "button": true, "width": 100, "height": 100}]}})"));
    const Entity first = g.world->create(UiScreen{.view = &front, .order = 5});
    g.world->create(UiScreen{.view = &behind});
    const auto click = [&](Vec2 at) {
        platform::Event event{};
        event.type = platform::EventType::MouseMove;
        event.mouseMove = {static_cast<i32>(at.x), static_cast<i32>(at.y)};
        g.engine.handleEvent(event);
        g.engine.update(kStep);
        event.type = platform::EventType::MouseButtonDown;
        event.mouseButton = {};
        event.mouseButton.x = static_cast<i32>(at.x);
        event.mouseButton.y = static_cast<i32>(at.y);
        const bool taken = g.engine.handleEvent(event);
        g.engine.update(kStep);
        event.type = platform::EventType::MouseButtonUp;
        g.engine.handleEvent(event);
        g.engine.update(kStep);
        return taken;
    };
    g.engine.update(kStep);
    g.engine.update(kStep);
    NT_EXPECT(click({50, 50}) && front.clicked(front.find("a")) && !behind.clicked(behind.find("a")) && behind.hovered() == 0);
    NT_EXPECT(click({1230, 700}) && behind.clicked(behind.find("b"))); // the screen has 1280 x 720 pixels
    NT_EXPECT(!click({640, 360})); // for the game
    g.world->getMut<UiScreen>(first)->visible = false;
    g.engine.update(kStep);
    NT_EXPECT(click({50, 50}) && behind.clicked(behind.find("a")));
    g.world->getMut<UiScreen>(first)->visible = true;
    g.world->getMut<UiScreen>(first)->takesInput = false;
    NT_EXPECT(click({50, 50}) && behind.clicked(behind.find("a")));
}

NT_TEST(RuntimeNavigation, GroundOfALevel) {
    using namespace navigation;
    Game g;
    ecs::World& world = *g.world;
    const auto solid = [&](Vec3 at, const physics::Shape& shape) {
        const Entity entity = g.at(at);
        Collider collider;
        collider.shape = shape;
        world.add(entity, collider);
        return entity;
    };
    // Hills to the left, a floor at the same height to the right, with all kinds of things on it
    terrain::Heightfield field(41, 41, 0.5f, {-20, 0, -10});
    for (u32 z = 0; z < 41; ++z) {
        for (u32 x = 0; x < 41; ++x) field.setHeight(x, z, x > 30 ? 0.0f : 0.5f * sin(static_cast<f32>(x) * 0.2f) * sin(static_cast<f32>(z) * 0.2f));
    }
    field.setHole(10, 10, true);
    TerrainSurface surface;
    surface.field = &field;
    world.add(g.at({}), surface);
    solid({10, -0.5f, 0}, physics::Shape::makeBox({10, 0.5f, 10}));
    solid({4, 1, 4}, physics::Shape::makeSphere(1.0f));
    solid({8, 1, 4}, physics::Shape::makeCapsule(0.5f, 0.5f));
    physics::ConvexHullData hull;
    const Vec3 corners[] = {{-1, 0, -1}, {1, 0, -1}, {1, 0, 1}, {-1, 0, 1}, {0, 2, 0}};
    NT_REQUIRE(hull.build(corners));
    solid({12, 0, 4}, physics::Shape::makeConvexHull(hull));
    physics::CompoundData gate;
    gate.add(physics::Shape::makeBox({0.25f, 1.5f, 0.25f}), {{-1.5f, 1.5f, 0}, {}});
    gate.add(physics::Shape::makeBox({0.25f, 1.5f, 0.25f}), {{1.5f, 1.5f, 0}, {}});
    gate.finish();
    solid({16, 0, 4}, physics::Shape::makeCompound(gate));
    // These are not in the way: one is moved, the other is only a place.
    world.add(solid({4, 1, -4}, physics::Shape::makeBox({1, 1, 1})), RigidBody{});
    world.getMut<Collider>(solid({8, 1, -4}, physics::Shape::makeBox({1, 1, 1})))->trigger = true;
    // A crate that was turned by 45 degrees
    world.getMut<LocalTransform>(solid({14, 0.5f, -4}, physics::Shape::makeBox({1, 0.5f, 1})))->value.rotation = Quat::fromAxisAngle({0, 1, 0}, kPi * 0.25f);

    NavGeometry level;
    collectGround(world, level);
    NavMesh ground;
    NavMeshSettings settings;
    settings.cellSize = 0.1f;
    settings.agentRadius = 0.2f;
    NT_REQUIRE(NavMeshBuilder(settings, level).build(ground));
    const auto open = [&](Vec3 at) { return ground.nearest(at, 0.12f).valid(); };
    NT_EXPECT(open({2, 0, 0}) && open({4, 0, -4}) && open({8, 0, -4}) && open({16, 0, 4}) && open({6, 0, 4}));
    NT_EXPECT(!open({4, 0, 4}) && !open({8, 0, 4}) && !open({12, 0, 4.5f}) && !open({14.5f, 0, 4}) && !open({17.5f, 0, 4}));
    NT_EXPECT(!open({15.3f, 0, -4}) && open({15.1f, 0, -2.9f})); // the crate's corner, and what is beside it
    NT_EXPECT(open({-15, field.sample(-15, 3), 3}) && !open({-14.75f, field.sample(-14.75f, -4.75f), -4.75f})); // the hole
    // From the hills to the floor
    NavWorld ways;
    ways.add(ground);
    ways.update();
    PathFinder finder;
    NavPath path;
    NT_EXPECT(finder.find(ways, ways.nearest({-18, field.sample(-18, 0), 0}), ways.nearest({18, 0, 0}), path) && path.complete);
}
