// User interfaces in the world, used through the camera.

#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Runtime/NetworkPanel.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;
using platform::Event, platform::EventType, platform::Key;

namespace {

constexpr f64 kStep = 1.0 / 60.0;

// A display of 2 m x 1 m, 5 m in front of a camera with a screen of 1280 x 720.
struct Room {
    Engine engine;
    ecs::World* world = nullptr;
    Entity camera, display;
    u32 clicks = 0;
    String name;
    Vec2 button, field;

    Room() {
        if (!engine.initialize(nullptr)) return;
        world = &engine.world();
        CameraView view;
        view.lens.fovY = kPi * 0.5f; // 5 m away, 10 m are 720 pixels
        camera = world->create(LocalTransform{Transform::fromTranslation({0, 0, 5})}, move(view));
        UiPanel panel;
        panel.size = {2, 1};
        panel.pixelsPerMeter = 400.0f;
        panel.reach = 10.0f;
        display = world->create(LocalTransform{}, move(panel));
    }
    void frame() {
        engine.update(kStep);
        if (ui::Context* ui = engine.uiOf(display)) {
            if (ui->beginWindow("Door", {.position = {0, 0}, .size = {400, 300}})) {
                clicks += ui->button("Open");
                button = ui->lastRect().min + Vec2{10, 10};
                ui->textField("Name", name);
                field = ui->lastRect().max - Vec2{20, 10};
            }
            ui->endWindow();
        }
    }
    void frames(u32 count) {
        for (u32 i = 0; i < count; ++i) frame();
    }
    // From the panel's pixels (800 x 400) to the screen's
    static Vec2 onScreen(Vec2 p) { return {640.0f + (p.x / 400.0f - 1.0f) * 72.0f, 360.0f + (p.y / 400.0f - 0.5f) * 72.0f}; }
    bool mouse(EventType type, Vec2 p) {
        Event e{};
        e.type = type;
        if (type == EventType::MouseMove) e.mouseMove = {static_cast<i32>(p.x), static_cast<i32>(p.y)};
        else e.mouseButton = {platform::MouseButton::Left, 0, static_cast<i32>(p.x), static_cast<i32>(p.y)};
        return engine.handleEvent(e);
    }
    // Whether the panel took it
    bool click(Vec2 p) {
        mouse(EventType::MouseMove, p);
        frame();
        const bool taken = mouse(EventType::MouseButtonDown, p);
        frame();
        mouse(EventType::MouseButtonUp, p);
        frames(2);
        return taken;
    }
};

} // namespace

NT_TEST(UiPanels, MouseThroughTheCamera) {
    Room r;
    NT_REQUIRE(r.world != nullptr);
    NT_EXPECT(r.engine.uiOf(r.display) == nullptr);
    r.frames(4);
    NT_EXPECT(r.click(Room::onScreen(r.button + Vec2{4, 4})));
    NT_EXPECT_EQ(r.clicks, 1u);
    NT_EXPECT(r.engine.pointedPanel() == r.display);
    // Beside it, and on it but beside its window: the game's
    NT_EXPECT(!r.click({100, 100}));
    NT_EXPECT(r.engine.pointedPanel().isNull());
    NT_EXPECT(!r.click(Room::onScreen({700, 350})));
    NT_EXPECT_EQ(r.clicks, 1u);

    // Typing goes to the field that was clicked, until a click elsewhere.
    NT_EXPECT(r.click(Room::onScreen(r.field)));
    Event text{};
    text.type = EventType::TextInput;
    text.text.codepoint = 'x';
    text.text.utf8[0] = 'x';
    NT_EXPECT(r.engine.handleEvent(text));
    r.frame();
    NT_EXPECT(r.name.view() == StringView("x"));
    r.click({100, 100});
    NT_EXPECT(!r.engine.handleEvent(text));

    // Turned to the side, as large as half: the camera's ray still finds the button.
    r.world->getMut<LocalTransform>(r.display)->value.rotation = Quat::fromAxisAngle({0, 1, 0}, kPi / 3.0f);
    r.frames(3);
    // The button's place in the world, then on the screen
    const auto throughWorld = [&](Vec2 p) {
        const Vec3 local{(p.x / 800.0f - 0.5f) * 2.0f, 0.5f - p.y / 400.0f, 0.0f};
        const Vec3 at = r.world->get<LocalTransform>(r.display)->value.transformPoint(local) - Vec3{0, 0, 5};
        return Vec2{640.0f + at.x / -at.z * 360.0f, 360.0f - at.y / -at.z * 360.0f};
    };
    NT_EXPECT(r.click(throughWorld(r.button + Vec2{4, 4})));
    NT_EXPECT_EQ(r.clicks, 2u);
    // From behind there is nothing to use.
    r.world->getMut<LocalTransform>(r.display)->value.rotation = Quat::fromAxisAngle({0, 1, 0}, kPi);
    r.frames(3);
    NT_EXPECT(!r.click({640, 360}));
    r.world->getMut<LocalTransform>(r.display)->value.rotation = {};

    // Out of reach, or behind a wall
    r.world->getMut<UiPanel>(r.display)->reach = 4.0f;
    NT_EXPECT(!r.click(Room::onScreen(r.button + Vec2{4, 4})));
    r.world->getMut<UiPanel>(r.display)->reach = 10.0f;
    const Entity wall = r.world->create(LocalTransform{Transform::fromTranslation({0, 0, 2})}, Collider{physics::Shape::makeBox({2, 2, 0.1f}), {}, {}, false});
    r.frames(3);
    NT_EXPECT(!r.click(Room::onScreen(r.button + Vec2{4, 4})));
    r.world->destroy(wall);
    r.frames(3);
    NT_EXPECT(r.click(Room::onScreen(r.button + Vec2{4, 4})));
    NT_EXPECT_EQ(r.clicks, 3u);
    // A window of the screen is before it.
    r.engine.update(kStep);
    const auto cover = [&] {
        r.frame();
        r.engine.ui().beginWindow("Map", {.position = {500, 200}, .size = {300, 300}});
        r.engine.ui().endWindow();
    };
    for (u32 i = 0; i < 4; ++i) cover();
    const Vec2 at = Room::onScreen(r.button + Vec2{4, 4});
    NT_EXPECT(r.mouse(EventType::MouseButtonDown, at));
    cover();
    r.mouse(EventType::MouseButtonUp, at);
    cover();
    r.frame();
    NT_EXPECT_EQ(r.clicks, 3u);
    r.world->destroy(r.display);
    r.engine.update(kStep);
    NT_EXPECT(r.engine.uiOf(r.display) == nullptr);
}

NT_TEST(UiPanels, CrosshairAndViews) {
    Room r;
    NT_REQUIRE(r.world != nullptr);
    ui::View view;
    ui::ElementDesc desc;
    desc.width = 200.0f;
    desc.height = 100.0f;
    desc.button = true;
    desc.id = "lever";
    const ui::ElementId lever = view.add(view.root(), desc); // in the middle or a corner: found by its rect
    r.world->getMut<UiPanel>(r.display)->view = &view;
    r.world->getMut<UiPanel>(r.display)->scale = 2.0f;
    r.engine.panelPointerInCenter = true;
    const auto frame = [&] { r.engine.update(kStep); };
    for (u32 i = 0; i < 3; ++i) frame();
    NT_EXPECT_NEAR(view.rect(lever).width(), 400.0f, 1.0f);
    // The camera moves until the lever is in the middle of the screen.
    const Vec2 middle = view.rect(lever).center();
    r.world->getMut<LocalTransform>(r.camera)->value.translation = {(middle.x / 800.0f - 0.5f) * 2.0f, 0.5f - middle.y / 400.0f, 5.0f};
    for (u32 i = 0; i < 3; ++i) frame();
    NT_EXPECT(view.hovered() == lever);
    NT_EXPECT(r.mouse(EventType::MouseButtonDown, {3, 3})); // wherever the hidden pointer is
    frame();
    r.mouse(EventType::MouseButtonUp, {3, 3});
    u32 clicks = 0;
    for (u32 i = 0; i < 3; ++i) {
        frame();
        clicks += view.clicked(lever);
    }
    NT_EXPECT_EQ(clicks, 1u);
}

NT_TEST(UiPanels, CutscenesShowTheirSubtitles) {
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    Cutscene scene;
    scene.subtitle(0.1f, 0.5f, "Guard", "Who goes there?");
    scene.subtitle(0.8f, 9.0f, "Guard", "Halt!");
    scene.event(1.0f, "last");
    CutscenePlayer player;
    player.scene = &scene;
    const Entity stage = engine.world().create(LocalTransform{}, move(player));
    const auto run = [&](u32 frames) {
        for (u32 i = 0; i < frames; ++i) engine.update(kStep);
    };
    run(12);
    NT_REQUIRE(engine.subtitles().entries().size() == 1);
    NT_EXPECT(engine.subtitles().entries()[0].speaker.view() == StringView("Guard"));
    engine.setPaused(true);
    run(60);
    NT_EXPECT_EQ(engine.subtitles().entries().size(), 1u);
    engine.setPaused(false);
    run(24);
    NT_EXPECT_EQ(engine.subtitles().entries().size(), 0u);
    run(18);
    NT_EXPECT_EQ(engine.subtitles().entries().size(), 1u);
    engine.world().getMut<CutscenePlayer>(stage)->skip = true;
    run(2);
    NT_EXPECT_EQ(engine.subtitles().entries().size(), 0u);
}

NT_TEST(Panels, Network) {
    Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    network::LocalNetwork network;
    network::LocalNetwork::Port &a = network.add(), &b = network.add();
    network::SimulatedTransport bad(a, {.latency = 0.05f});
    network::Host server(bad, {}), client(b, {});
    server.listen();
    const network::PeerId peer = client.connect(a.endpoint());
    NetworkPanel panel;
    panel.open = true;
    f64 time = 0.0;
    for (u32 i = 0; i < 200; ++i) {
        engine.update(kStep);
        server.update(time += kStep);
        client.update(time);
        for (network::NetEvent e; server.next(e);) {}
        for (network::NetEvent e; client.next(e);) {}
        if (i == 150) client.disconnect(peer);
        panel.draw(engine.ui(), server, &bad);
        NT_EXPECT(engine.ui().lastRect().max.y > 0.0f);
        server.flush();
        client.flush();
    }
    NT_EXPECT(panel.open && server.peerCount() == 0);
}
