#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/Crowd.h>
#include <Nothonics/Navigation/NavDebug.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::navigation;

namespace {

constexpr f32 kDt = 1.0f / 60.0f;

NavMesh makeGround(f32 width, f32 depth, f32 x = 0.0f, f32 z = 0.0f, f32 y = 0.0f) {
    Array<Vec3> positions;
    positions.pushAll(Vec3{x, y, z}, Vec3{x, y, z + depth}, Vec3{x + width, y, z + depth}, Vec3{x + width, y, z});
    Array<u32> corners;
    corners.pushAll(0u, 1u, 2u, 3u);
    const u16 counts[] = {4};
    NavMesh mesh;
    NT_ASSERT(mesh.build(move(positions), move(corners), counts), "");
    return mesh;
}

f32 flatDistance(Vec3 a, Vec3 b) { return length(Vec2{a.x - b.x, a.z - b.z}); }

// How deep two agents are in each other, at most.
f32 deepest(const Crowd& crowd) {
    f32 most = 0.0f;
    crowd.forEach([&](AgentId a, const Agent& x) {
        crowd.forEach([&](AgentId b, const Agent& y) {
            if (a.index < b.index) most = max(most, x.desc.radius + y.desc.radius - flatDistance(x.position, y.position));
        });
    });
    return most;
}

} // namespace

NT_TEST(Crowd, OneAgentFollowsItsPath) {
    NavWorld world;
    world.add(makeGround(20, 10));
    world.addObstacle(NavObstacle::makeBox({10, 1, 3}, {0.5f, 1, 4}));
    world.update();
    Crowd crowd(world);
    const AgentId id = crowd.add({.position = {2, 0, 2}});
    NT_EXPECT(crowd.agent(id)->state == AgentState::Idle && crowd.size() == 1);
    crowd.setGoal(id, {18, 0, 2});
    NT_EXPECT(crowd.agent(id)->state == AgentState::Waiting);
    f32 time = 0.0f, fastest = 0.0f, walked = 0.0f;
    bool outside = true;
    while (time < 20.0f && crowd.agent(id)->state != AgentState::Arrived) {
        const Vec3 before = crowd.agent(id)->position;
        crowd.update(kDt);
        const Agent& agent = *crowd.agent(id);
        time += kDt;
        walked += flatDistance(before, agent.position);
        fastest = max(fastest, length(agent.velocity));
        outside &= abs(agent.position.x - 10.0f) > 0.88f || agent.position.z > 7.38f;
    }
    const f32 best = 2.0f * length(Vec2{7.1f, 5.4f}) + 1.8f;
    NT_EXPECT(outside && flatDistance(crowd.agent(id)->position, {18, 0, 2}) < 0.2f && walked < best * 1.03f && fastest < 3.51f && time < best / 3.5f + 1.5f);
    // It stands still there.
    const Vec3 there = crowd.agent(id)->position;
    for (u32 i = 0; i < 60; ++i) crowd.update(kDt);
    NT_EXPECT(flatDistance(crowd.agent(id)->position, there) < 0.05f);
    crowd.setGoal(id, {2, 0, 2});
    for (u32 i = 0; i < 60; ++i) crowd.update(kDt);
    crowd.stop(id);
    for (u32 i = 0; i < 60; ++i) crowd.update(kDt);
    NT_EXPECT(crowd.agent(id)->state == AgentState::Idle && length(crowd.agent(id)->velocity) < 1e-3f && flatDistance(crowd.agent(id)->position, there) > 1.0f);
    crowd.remove(id);
    NT_EXPECT(crowd.size() == 0 && !crowd.agent(id));
    crowd.update(kDt);
}

NT_TEST(Crowd, EveryoneToTheOtherSideOfACircle) {
    NavWorld world;
    world.add(makeGround(60, 60, -30, -30));
    world.update();
    Crowd crowd(world);
    constexpr u32 kCount = 40;
    Array<AgentId> ids;
    for (u32 i = 0; i < kCount; ++i) {
        const f32 angle = kTwoPi * static_cast<f32>(i) / static_cast<f32>(kCount);
        const Vec3 at{cos(angle) * 12.0f, 0, sin(angle) * 12.0f};
        ids.push(crowd.add({.position = at}));
        crowd.setGoal(ids.back(), -at);
    }
    f32 worst = 0.0f, time = 0.0f;
    u32 arrived = 0;
    while (time < 40.0f && arrived < kCount) {
        crowd.update(kDt);
        time += kDt;
        worst = max(worst, deepest(crowd));
        arrived = 0;
        for (const AgentId id : ids) arrived += crowd.agent(id)->state == AgentState::Arrived;
    }
    NT_LOG_INFO("NavigationTests", "%u of %u arrived after %.1f s, at most %.3f m into each other", arrived, kCount, static_cast<f64>(time), static_cast<f64>(worst));
    NT_EXPECT(arrived == kCount && worst < 0.1f && time < 25.0f);
}

NT_TEST(Crowd, ThroughADoorAndToOnePlace) {
    // 30 agents through a gap that lets one or two pass, all to the same goal.
    NavWorld world;
    world.add(makeGround(30, 20));
    world.addObstacle(NavObstacle::makeBox({15, 1, 4}, {0.3f, 1, 5}));
    world.addObstacle(NavObstacle::makeBox({15, 1, 16}, {0.3f, 1, 5}));
    world.update();
    Crowd crowd(world);
    Array<AgentId> ids;
    for (u32 i = 0; i < 30; ++i) {
        ids.push(crowd.add({.position = {3.0f + static_cast<f32>(i % 5), 0, 7.0f + static_cast<f32>(i / 5)}}));
        crowd.setGoal(ids.back(), {25, 0, 10});
    }
    f32 time = 0.0f, worst = 0.0f;
    u32 arrived = 0;
    while (time < 90.0f && arrived < 30) {
        crowd.update(kDt);
        time += kDt;
        worst = max(worst, deepest(crowd));
        arrived = 0;
        for (const AgentId id : ids) arrived += crowd.agent(id)->state == AgentState::Arrived;
    }
    f32 farthest = 0.0f;
    for (const AgentId id : ids) farthest = max(farthest, flatDistance(crowd.agent(id)->position, {25, 0, 10}));
    NT_LOG_INFO("NavigationTests", "%u of 30 arrived after %.1f s, within %.1f m, at most %.3f m into each other", arrived, static_cast<f64>(time), static_cast<f64>(farthest), static_cast<f64>(worst));
    NT_EXPECT(arrived == 30 && worst < 0.3f && farthest < 5.0f);
}

NT_TEST(Crowd, WorldChanges) {
    NavWorld world;
    world.add(makeGround(20, 10));
    const Handle wall = world.addObstacle(NavObstacle::makeBox({10, 1, 3}, {0.5f, 1, 4}));
    world.update();
    Crowd crowd(world);
    const AgentId id = crowd.add({.position = {2, 0, 2}});
    crowd.setGoal(id, {18, 0, 2});
    for (u32 i = 0; i < 60; ++i) crowd.update(kDt);
    // The way is closed while it walks: it goes as near as it can. Then it opens again.
    world.setObstacle(wall, NavObstacle::makeBox({10, 1, 5}, {0.5f, 1, 6}));
    world.update();
    for (u32 i = 0; i < 600; ++i) crowd.update(kDt);
    NT_EXPECT(crowd.agent(id)->state == AgentState::Unreachable && abs(crowd.agent(id)->position.x - 9.1f) < 0.3f);
    world.removeObstacle(wall);
    world.update();
    for (u32 i = 0; i < 600; ++i) crowd.update(kDt);
    NT_EXPECT(crowd.agent(id)->state == AgentState::Arrived && flatDistance(crowd.agent(id)->position, {18, 0, 2}) < 0.2f);
    // Everything moves, and it does not notice.
    crowd.setGoal(id, {2, 0, 8});
    for (u32 i = 0; i < 60; ++i) crowd.update(kDt);
    const Vec3 offset{500, 0, -300};
    world.shift(offset);
    crowd.shift(offset);
    for (u32 i = 0; i < 400; ++i) crowd.update(kDt);
    NT_EXPECT(crowd.agent(id)->state == AgentState::Arrived && flatDistance(crowd.agent(id)->position, Vec3{2, 0, 8} + offset) < 0.2f);
}

NT_TEST(Crowd, Links) {
    NavWorld world;
    world.add(makeGround(5, 5));
    world.add(makeGround(5, 5, 8, 0, 1));
    NavLink jump;
    jump.from = {4.5f, 0, 2.5f};
    jump.to = {8.5f, 1, 2.5f};
    const Handle link = world.addLink(jump);
    world.update();
    Crowd crowd(world);
    const AgentId id = crowd.add({.position = {1, 0, 1}}), other = crowd.add({.position = {1, 0, 4}, .takesLinks = false});
    crowd.setGoal(id, {12, 1, 4});
    crowd.setGoal(other, {12, 1, 1});
    bool jumped = false;
    f32 highest = 0.0f;
    for (u32 i = 0; i < 600; ++i) {
        crowd.update(kDt);
        jumped |= crowd.agent(id)->state == AgentState::OnLink && crowd.agent(id)->link == link;
        highest = max(highest, crowd.agent(id)->position.y);
    }
    NT_EXPECT(jumped && highest > 1.2f && crowd.agent(id)->state == AgentState::Arrived && abs(crowd.agent(id)->position.y - 1.0f) < 1e-3f);
    // This one waits for the game, which plays an animation.
    NT_EXPECT(crowd.agent(other)->state == AgentState::OnLink && length(crowd.agent(other)->linkTo - jump.to) < 1e-4f && crowd.agent(other)->position.y == 0.0f);
    crowd.finishLink(other);
    for (u32 i = 0; i < 300; ++i) crowd.update(kDt);
    NT_EXPECT(crowd.agent(other)->state == AgentState::Arrived);
}

NT_TEST(Crowd, OthersMakeWay) {
    NavWorld world;
    world.add(makeGround(20, 20));
    world.update();
    Crowd crowd(world);
    // A player who does not look, straight through some who stand around.
    const AgentId player = crowd.add({.position = {2, 0, 10}});
    for (u32 i = 0; i < 5; ++i) crowd.add({.position = {6.0f + 1.5f * static_cast<f32>(i), 0, 10.0f + 0.1f * static_cast<f32>(i % 3)}});
    f32 worst = 0.0f;
    for (u32 i = 0; i < 300; ++i) {
        crowd.setVelocity(player, {3, 0, 0});
        crowd.update(kDt);
        worst = max(worst, deepest(crowd));
    }
    NT_EXPECT(abs(crowd.agent(player)->position.x - 17.0f) < 0.1f && abs(crowd.agent(player)->position.z - 10.0f) < 0.01f && worst < 0.1f);
    crowd.setPosition(player, {5, 0, 5});
    NT_EXPECT(length(crowd.agent(player)->position - Vec3{5, 0, 5}) < 1e-3f);
}

NT_TEST(Crowd, DebugDrawing) {
    struct Counter : NavDrawer {
        void line(Vec3 a, Vec3 b, Vec4 color) override {
            ++lines;
            fine &= isFinite(a.x + a.y + a.z + b.x + b.y + b.z) && color.w > 0.0f;
            red += color.x == 1.0f && color.y == 0.15f ? length(b - a) : 0.0f;
        }
        u32 lines = 0;
        bool fine = true;
        f32 red = 0.0f;
    } counter;
    NavWorld world;
    world.add(makeGround(10, 10));
    world.add(makeGround(5, 5, 10, 2));
    NavLink link;
    link.from = {1, 0, 1};
    link.to = {14, 0, 3};
    world.addLink(link);
    world.addObstacle(NavObstacle::makeCylinder({5, 0, 5}, 1, 1));
    world.update();
    Crowd crowd(world);
    crowd.setGoal(crowd.add({.position = {2, 0, 5}}), {14, 0, 6});
    for (u32 i = 0; i < 10; ++i) crowd.update(kDt);
    NavDrawOptions options;
    options.obstacles = options.links = options.polygons = false;
    draw(counter, world, options);
    const f32 hole = 16.0f * tan(kPi / 8.0f) * 1.4f; // an octagon around the cylinder and the radius
    NT_EXPECT(abs(counter.red - (40.0f + 20.0f - 10.0f + hole)) < 0.2f);
    draw(counter, world);
    draw(counter, crowd);
    crowd.forEach([&](AgentId, const Agent& agent) { draw(counter, agent.path); });
    GridMap map(8, 8);
    map.setCost({3, 3}, 0);
    FlowField field;
    const Vec2i goal{6, 6};
    field.build(map, {&goal, 1});
    draw(counter, map, field, {}, 1.0f);
    NT_EXPECT(counter.fine && counter.lines > 200);
}
