// What games are made of, without a GPU: health, notes, things to smash, flames, cars.

#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Driving.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Runtime/Mover.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;
using physics::Shape;

namespace {

struct Headless {
    Engine engine;
    ecs::World* world = nullptr;
    Headless() {
        if (engine.initialize(nullptr)) world = &engine.world();
    }
    void run(u32 frames) {
        for (u32 i = 0; i < frames; ++i) engine.update(1.0 / 60.0);
    }
    Entity ground() { return world->create(LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, Collider{Shape::makeBox({80, 0.5f, 80}), {}, {}, false}); }
};

// A cube in pieces
bool blocks(BreakableModel& model) {
    geometry::FractureSettings settings;
    settings.pieces = 24;
    return model.build(nullptr, geometry::makeCube(Vec3{1.0f}).toMesh(), settings, {});
}

} // namespace

NT_TEST(Overlay, BarsShowWhatWasLostAMomentLonger) {
    Headless h;
    NT_REQUIRE(h.world);
    const Entity goblin = h.world->create(LocalTransform{}, Health{80.0f, 80.0f}, HealthBar{});
    h.run(2);
    NT_EXPECT_NEAR(h.world->get<HealthBar>(goblin)->shown, 1.0f, 1e-5f);
    h.world->getMut<Health>(goblin)->hurt(40.0f);
    h.run(3);
    NT_EXPECT_NEAR(h.world->get<Health>(goblin)->part(), 0.5f, 1e-5f);
    NT_EXPECT_NEAR(h.world->get<HealthBar>(goblin)->shown, 1.0f, 1e-3f);
    NT_EXPECT(h.world->get<HealthBar>(goblin)->since < 0.1f);
    h.run(120);
    NT_EXPECT_NEAR(h.world->get<HealthBar>(goblin)->shown, 0.5f, 1e-3f);
    h.world->getMut<Health>(goblin)->heal(1000.0f);
    h.run(1);
    NT_EXPECT_NEAR(h.world->get<HealthBar>(goblin)->shown, 1.0f, 1e-5f);
    h.world->getMut<Health>(goblin)->hurt(1000.0f);
    NT_EXPECT(h.world->get<Health>(goblin)->gone());
}

NT_TEST(Overlay, NotesGoAway) {
    Headless h;
    NT_REQUIRE(h.world);
    h.engine.overlay().note({}, "25", {.seconds = 0.5f});
    h.engine.overlay().note({}, "Gold!", {.seconds = 1.5f});
    h.run(12);
    NT_EXPECT_EQ(h.engine.overlay().notes(), 2u);
    h.run(24);
    NT_EXPECT_EQ(h.engine.overlay().notes(), 1u);
    h.engine.overlay().clear();
    NT_EXPECT_EQ(h.engine.overlay().notes(), 0u);
}

// 5 m in front of the camera, on a screen of 1280 x 720 of which 10 m are 720 pixels
NT_TEST(Overlay, DrawsOverWhatTheCameraSees) {
    Headless h;
    NT_REQUIRE(h.world);
    CameraView view;
    view.lens.fovY = kPi * 0.5f;
    h.world->create(LocalTransform{Transform::fromTranslation({0, 0, 5})}, move(view));
    const Entity goblin = h.world->create(LocalTransform{Transform::fromTranslation({1, -1, 0})}, Health{1.0f, 2.0f}, HealthBar{.offset = {0, 2, 0}, .width = 2.0f});
    h.run(2);
    Vec2 pixel;
    NT_EXPECT(h.engine.pixelOf({1, 1, 0}, pixel));
    NT_EXPECT_NEAR(length(pixel - Vec2{712, 288}), 0.0f, 0.05f);
    Ray ray;
    NT_EXPECT(h.engine.rayThrough(pixel, ray));
    NT_EXPECT_NEAR(length(ray.origin + ray.direction * (length(Vec3{1, 1, 0} - ray.origin)) - Vec3{1, 1, 0}), 0.0f, 0.01f);
    NT_EXPECT(!h.engine.pixelOf({0, 0, 9}, pixel)); // behind the camera

    ui::Rect drawn;
    const auto draw = [&] {
        ui::DrawList list;
        list.begin(nullptr, {{0, 0}, {1280, 720}});
        h.engine.overlay().draw(h.engine, list, *h.engine.ui().fontFamily(), {1280, 720});
        drawn = {{1e9f, 1e9f}, {-1e9f, -1e9f}};
        for (const ui::DrawList::Quad& quad : list.quads()) drawn = {min(drawn.min, Vec2{quad.rect.x, quad.rect.y}), max(drawn.max, Vec2{quad.rect.z, quad.rect.w})};
        return list.quads().size();
    };
    NT_EXPECT(draw() >= 3u);
    NT_EXPECT_NEAR(drawn.center().x, 712.0f, 1.0f);
    NT_EXPECT_NEAR(drawn.center().y, 288.0f, 1.0f);
    NT_EXPECT_NEAR(drawn.max.x - drawn.min.x, 144.0f, 6.0f); // 2 m
    h.engine.overlay().bars = false;
    NT_EXPECT_EQ(draw(), 0u);
    h.engine.overlay().bars = true;
    // Behind a wall
    const Entity wall = h.world->create(LocalTransform{Transform::fromTranslation({0, 0, 2})}, Collider{Shape::makeBox({4, 4, 0.1f}), {}, {}, false});
    h.run(2);
    NT_EXPECT_EQ(draw(), 0u);
    h.world->getMut<HealthBar>(goblin)->behindWalls = true;
    NT_EXPECT(draw() >= 3u);
    h.world->destroy(wall);
    // Only when something is missing
    h.world->getMut<HealthBar>(goblin)->whenHurt = true;
    h.world->getMut<Health>(goblin)->heal(1.0f);
    h.run(2);
    NT_EXPECT_EQ(draw(), 0u);
}

// Something out of the picture is pointed at from its edge, on the side where it is, also when it is behind the camera
NT_TEST(Overlay, PointsAtWhatIsOutOfThePicture) {
    Headless h;
    NT_REQUIRE(h.world);
    CameraView view;
    view.lens.fovY = kPi * 0.5f;
    h.world->create(LocalTransform{Transform::fromTranslation({0, 1, 5})}, move(view));
    h.run(2);
    const Vec2 screen{1280, 720};
    const ui::Rect free{{0.1f, 0.2f}, {0.9f, 0.55f}}; // panels lie below it
    Vec2 pixel, toward;
    const auto edge = [&](Vec3 at) { return Overlay::edgeOf(h.engine, at, screen, free, pixel, toward); };
    NT_EXPECT(edge({1, 1, 0}));
    NT_EXPECT_NEAR(pixel.x, 712.0f, 0.1f);
    NT_EXPECT(!edge({40, 1, 0}));
    NT_EXPECT_NEAR(pixel.x, 1280.0f * 0.9f, 0.5f);
    NT_EXPECT(toward.x > 0.99f);
    NT_EXPECT(!edge({-5, 1, 30})); // behind, to the left
    NT_EXPECT_NEAR(pixel.x, 128.0f, 0.5f);
    NT_EXPECT(!edge({0, 0, 30})); // right behind, and lower
    NT_EXPECT(toward.y > 0.9f && pixel.y <= 397.0f && (pixel.x < 129.0f || pixel.x > 1151.0f)); // not below what is free, nor in the middle of the picture
    ui::DrawList list;
    list.begin(nullptr, {{0, 0}, screen});
    Overlay::drawEdgeMark(h.engine, list, *h.engine.ui().fontFamily(), {1, 1, 0}, "Gate   5 m", screen);
    NT_EXPECT_EQ(list.quads().size(), 0u);
    Overlay::drawEdgeMark(h.engine, list, *h.engine.ui().fontFamily(), {40, 1, 0}, "Gate   40 m", screen);
    NT_EXPECT(list.quads().size() > 0u);
}

NT_TEST(Flicker, BurnsUntilItIsPutOut) {
    Headless h;
    NT_REQUIRE(h.world);
    LightSource light;
    light.light.intensity = 300.0f;
    const Entity torch = h.world->create(LocalTransform{}, light, LightFlicker{.intensity = 300.0f});
    f32 least = 1e9f, most = 0.0f;
    for (u32 i = 0; i < 180; ++i) {
        h.run(1);
        const f32 now = h.world->get<LightSource>(torch)->light.intensity;
        least = min(least, now), most = max(most, now);
    }
    NT_EXPECT(least > 220.0f && least < 290.0f && most > 310.0f && most < 380.0f);
    putOut(*h.world, torch);
    h.run(90);
    NT_EXPECT_NEAR(h.world->get<LightSource>(torch)->light.intensity, 0.0f, 0.5f);
}

NT_TEST(Smashing, TakesAsManyBlowsAsItSays) {
    Headless h;
    NT_REQUIRE(h.world);
    BreakableModel model;
    NT_REQUIRE(blocks(model));
    h.ground();
    Breakable breakable;
    breakable.model = &model;
    breakable.desc.toughness = 1e9f; // only by blows
    const Entity light = h.world->create(LocalTransform{}, LightSource{}, LightFlicker{});
    const Entity crate = h.world->create(LocalTransform{Transform::fromTranslation({0, 0.5f, -1.5f})}, breakable, Smashable{.blows = 3, .light = light}, Health{3, 3});
    h.run(2);
    Smashing& smashing = h.engine.smashing();
    NT_EXPECT(smashing.find({}, {0, 0, -1}, 2.0f) == crate);
    NT_EXPECT(smashing.find({}, {0, 0, 1}, 2.0f).isNull()); // behind
    NT_EXPECT(smashing.find({0, 0, 4}, {0, 0, -1}, 2.0f).isNull()); // too far
    const Vec3 near = smashing.nearestOn(crate, {0, 0.7f, 0});
    NT_EXPECT_NEAR(length(near - Vec3{0, 0.7f, -1.0f}), 0.0f, 0.05f);

    ecs::EventCursor<SmashEvent> cursor;
    u32 struck = 0, ruined = 0;
    const auto read = [&] {
        h.world->read(cursor, [&](const SmashEvent& e) { struck += e.struck, ruined += e.ruined; });
    };
    for (u32 blow = 1; blow <= 3; ++blow) {
        NT_EXPECT_EQ(smashing.wouldRuin(crate), blow == 3);
        NT_EXPECT(smashing.strike(crate, {.at = near, .way = {0, 0.4f, -0.9f}}));
        NT_EXPECT_NEAR(h.world->get<Health>(crate)->now, static_cast<f32>(3 - blow), 1e-4f);
        read();
        NT_EXPECT_EQ(struck, blow);
        NT_EXPECT_EQ(ruined, blow == 3 ? 1u : 0u);
        NT_EXPECT(h.engine.destructibleOf(crate)->groupCount() > blow);
        h.run(20);
    }
    read();
    NT_EXPECT_EQ(ruined, 1u); // only once
    NT_EXPECT(!smashing.strike(crate, {.at = near}));
    NT_EXPECT(!h.world->get<LightFlicker>(light)->burns);
    NT_EXPECT(smashing.find({}, {0, 0, -1}, 2.0f).isNull());
}

NT_TEST(Smashing, HeavyBlowsCountMore) {
    Headless h;
    NT_REQUIRE(h.world);
    BreakableModel model;
    NT_REQUIRE(blocks(model));
    h.ground();
    Breakable breakable;
    breakable.model = &model;
    breakable.desc.toughness = 1e9f;
    const Entity one = h.world->create(LocalTransform{Transform::fromTranslation({0, 0.5f, 0})}, breakable, Smashable{.blows = 3});
    const Entity other = h.world->create(LocalTransform{Transform::fromTranslation({5, 0.5f, 0})}, breakable, Smashable{.blows = 9});
    h.run(2);
    NT_EXPECT(h.engine.smashing().strike(one, {.at = {0, 0.5f, 0.5f}, .weight = 2}));
    NT_EXPECT(!h.world->get<Smashable>(one)->ruined);
    NT_EXPECT(h.engine.smashing().strike(one, {.at = {0, 0.5f, 0.5f}, .weight = 2}));
    NT_EXPECT(h.world->get<Smashable>(one)->ruined);
    NT_EXPECT(h.engine.smashing().strike(other, {.at = {5, 0.5f, 0.5f}, .ruins = true}));
    NT_EXPECT(h.world->get<Smashable>(other)->ruined);
}

NT_TEST(Driving, CarsOfTheWorldDriveAndStop) {
    Headless h;
    NT_REQUIRE(h.world);
    h.ground();
    const Entity car = h.world->create(LocalTransform{Transform::fromTranslation({0, 0.8f, 0})}, Collider{Shape::makeBox({0.8f, 0.25f, 2.0f}), {}, {}, false});
    RigidBody body;
    body.mass = 1200.0f;
    body.allowSleeping = false;
    h.world->add(car, move(body));
    WheeledVehicle vehicle;
    for (u32 i = 0; i < 4; ++i) {
        physics::WheelDesc& wheel = vehicle.wheels.emplace();
        wheel.mount = {i % 2 ? 0.8f : -0.8f, 0.0f, i < 2 ? -1.3f : 1.3f};
        wheel.radius = 0.34f, wheel.suspensionLength = 0.38f, wheel.steered = i < 2, wheel.driven = i >= 2;
        const Entity shown = vehicle.shown.push(h.world->create(LocalTransform{}));
        ecs::setParent(*h.world, shown, car);
    }
    const Entity wheel = vehicle.shown[1];
    h.world->add(car, move(vehicle));
    h.run(60);
    const physics::Vehicle* const wheels = h.engine.vehicleOf(car);
    NT_REQUIRE(wheels);
    const Vec3 at = h.world->get<LocalTransform>(wheel)->value.translation;
    NT_EXPECT_NEAR(at.x, 0.8f, 0.05f);
    NT_EXPECT(at.y < 0.0f && at.y > -0.5f);

    Driver driver;
    const auto drive = [&](f32 pedal, f32 steer, u32 frames) {
        for (u32 i = 0; i < frames; ++i) {
            driver.drive(h.world->getMut<WheeledVehicle>(car)->input, {.pedal = pedal, .steer = steer}, wheels->forwardSpeed(), 1.0f / 60.0f);
            h.run(1);
        }
    };
    drive(1.0f, 0.0f, 180);
    NT_EXPECT(wheels->forwardSpeed() > 5.0f);
    NT_EXPECT(h.world->get<LocalTransform>(car)->value.translation.z < -5.0f);
    drive(-1.0f, 0.0f, 20); // the other pedal brakes first
    NT_EXPECT(h.world->get<WheeledVehicle>(car)->input.brake > 0.5f && !h.world->get<WheeledVehicle>(car)->input.reverse);
    drive(-1.0f, 0.0f, 400);
    NT_EXPECT(wheels->forwardSpeed() < -1.0f);
    // Another number: made again
    ++h.world->getMut<WheeledVehicle>(car)->version;
    h.run(2);
    NT_REQUIRE(h.engine.vehicleOf(car));
    h.world->destroy(car);
    h.run(2);
    NT_EXPECT(h.engine.vehicleOf(car) == nullptr);
}

NT_TEST(Driving, TheWheelsTurnSlowlyAndLessWhenFast) {
    Driver driver;
    physics::VehicleInput input;
    driver.drive(input, {.steer = 1.0f}, 0.0f, 0.1f);
    NT_EXPECT_NEAR(input.steer, 0.35f, 1e-4f);
    for (u32 i = 0; i < 20; ++i) driver.drive(input, {.steer = 1.0f}, 0.0f, 0.1f);
    NT_EXPECT_NEAR(input.steer, 1.0f, 1e-4f);
    for (u32 i = 0; i < 20; ++i) driver.drive(input, {.steer = 1.0f}, 30.0f, 0.1f);
    NT_EXPECT(input.steer < 0.5f && input.steer > 0.3f);
}

NT_TEST(Mover, GoesThereAndBackAndTakesAlong) {
    Headless h;
    NT_REQUIRE(h.world);
    RigidBody rigid;
    rigid.type = physics::BodyType::Kinematic;
    const Entity raft = h.world->create(LocalTransform{}, Collider{Shape::makeBox({1.5f, 0.1f, 1.5f}), {}, {}, false}, move(rigid), Mover{.from = {0, 0, 0}, .to = {6, 0, 0}, .seconds = 12.0f, .rest = 0.1f});
    const Entity box = h.world->create(LocalTransform{Transform::fromTranslation({0, 0.35f, 0})}, Collider{Shape::makeBox(Vec3{0.25f}), {}, {}, false}, RigidBody{});
    const auto x = [&](Entity e) { return h.world->get<LocalTransform>(e)->value.translation.x; };
    h.run(10);
    NT_EXPECT_NEAR(x(raft), 0.0f, 1e-3f); // rests at the end
    h.run(350);
    NT_EXPECT_NEAR(x(raft), 6.0f, 0.01f);
    NT_EXPECT_NEAR(x(box), 6.0f, 0.4f);
    h.run(360);
    NT_EXPECT_NEAR(x(raft), 0.0f, 0.01f);
    h.world->getMut<Mover>(raft)->moves = false;
    h.run(60);
    NT_EXPECT_NEAR(x(raft), 0.0f, 0.01f);
}
