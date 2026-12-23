#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>
#include <Nothonics/UI/Context.h>

using namespace nt;
using namespace nt::ui;
using platform::Event, platform::EventType;

namespace {

// Three windows and a space that fills the screen of 800x600.
struct Editor {
    Context ui;
    Rect middle, rects[3];
    bool contents[3] = {}, open[3] = {true, true, true};
    static constexpr StringView kNames[] = {"Objects", "Details", "Log"};

    void frame(f64 seconds = 1.0 / 60.0) {
        ui.beginFrame({800, 600}, seconds);
        middle = ui.dockSpace("main");
        for (u32 i = 0; i < 3; ++i) {
            contents[i] = ui.beginWindow(kNames[i], {.position = {100.0f + 40.0f * static_cast<f32>(i), 100.0f + 60.0f * static_cast<f32>(i)}, .size = {200, 150}, .open = &open[i]});
            rects[i] = {};
            if (contents[i]) {
                ui.label("Contents");
                rects[i] = ui.windowList().clip();
            }
            ui.endWindow();
        }
        ui.endFrame();
    }
    void frames(u32 count) {
        for (u32 i = 0; i < count; ++i) frame();
    }
    void mouse(EventType type, Vec2 p) {
        Event e{};
        e.type = type;
        if (type == EventType::MouseMove) e.mouseMove = {static_cast<i32>(p.x), static_cast<i32>(p.y)};
        else e.mouseButton = {platform::MouseButton::Left, 0, static_cast<i32>(p.x), static_cast<i32>(p.y)};
        ui.handleEvent(e);
        frame();
    }
    void drag(Vec2 from, Vec2 over, Vec2 to) {
        mouse(EventType::MouseMove, from);
        mouse(EventType::MouseButtonDown, from);
        mouse(EventType::MouseMove, over);
        mouse(EventType::MouseMove, to);
        mouse(EventType::MouseMove, to);
        mouse(EventType::MouseButtonUp, to);
        frame(1.0);
        frame();
    }
    void click(Vec2 p) { drag(p, p, p); }
};

} // namespace

NT_TEST(Docking, SidesAndTabs) {
    Editor e;
    e.ui.dock("Objects", "main", DockSide::Left, 0.25f);
    e.ui.dock("Details", "main", DockSide::Bottom, 0.5f);
    e.frames(3);
    NT_EXPECT(e.ui.docked("Objects") && e.ui.docked("Details") && !e.ui.docked("Log"));
    NT_EXPECT_NEAR(e.rects[1].width(), 800.0f, 1.0f); // docked last, at the whole space
    NT_EXPECT_NEAR(e.rects[1].max.y, 600.0f, 1.0f);
    NT_EXPECT_NEAR(e.rects[0].width(), 200.0f, 5.0f);
    NT_EXPECT_NEAR(e.middle.min.x, 200.0f, 5.0f);
    NT_EXPECT_NEAR(e.middle.max.y, 300.0f, 5.0f);
    NT_EXPECT_NEAR(e.middle.max.x, 800.0f, 1.0f);

    // The gap between them moves
    e.drag({e.middle.min.x - 2.0f, 150.0f}, {250.0f, 150.0f}, {300.0f, 150.0f});
    NT_EXPECT_NEAR(e.middle.min.x, 300.0f, 5.0f);
    NT_EXPECT_NEAR(e.rects[0].width(), 298.0f, 5.0f);

    // Two behind each other: the last one in is seen, the other one after a click on its tab
    e.ui.dockBeside("Log", "Objects", DockSide::Middle);
    e.frames(3);
    NT_EXPECT(!e.contents[0] && e.contents[2]);
    e.click({15.0f, 10.0f});
    NT_EXPECT(e.contents[0] && !e.contents[2]);
    e.ui.focusWindow("Log");
    e.frames(2);
    NT_EXPECT(!e.contents[0] && e.contents[2]);
    e.ui.focusWindow("Objects");
    e.frames(2);
    NT_EXPECT(e.contents[0] && !e.contents[2]);
    // Closed ones leave their room to the rest, and come back there
    e.open[0] = e.open[2] = false;
    e.frames(3);
    NT_EXPECT_NEAR(e.middle.min.x, 0.0f, 0.5f);
    e.open[2] = true;
    e.frames(3);
    NT_EXPECT_NEAR(e.middle.min.x, 300.0f, 5.0f);
    NT_EXPECT(e.contents[2]);
    e.ui.undock("Details");
    e.frames(2);
    NT_EXPECT_NEAR(e.middle.max.y, 600.0f, 0.5f);
    NT_EXPECT(e.contents[1]);
}

NT_TEST(Docking, ByMouse) {
    Editor e;
    e.frames(3);
    NT_EXPECT(e.middle == (Rect{{0, 0}, {800, 600}}));
    // By its title to the target left of the middle
    e.drag({200, 110}, {300, 200}, {362, 300});
    NT_EXPECT(e.ui.docked("Objects"));
    NT_EXPECT_NEAR(e.middle.min.x, 200.0f, 5.0f);
    // Let go where there is no target, it only moves
    e.drag({230, 170}, {500, 400}, {520, 450});
    NT_EXPECT(!e.ui.docked("Details"));
    // On the one that is docked: under it
    const Vec2 center = e.rects[0].center();
    const f32 top = e.rects[2].min.y - 10.0f;
    e.drag({e.rects[2].center().x, top}, {150, 350}, {center.x, 300.0f + 38.0f});
    NT_EXPECT(e.ui.docked("Log"));
    NT_EXPECT(e.contents[0] && e.contents[2]);
    NT_EXPECT_NEAR(e.rects[0].max.y, 300.0f, 6.0f);
    NT_EXPECT_NEAR(e.rects[2].max.y, 600.0f, 1.0f);
    // Off again by its tab, with the size it had
    e.drag({20, 310}, {300, 310}, {400, 200});
    NT_EXPECT(!e.ui.docked("Log"));
    NT_EXPECT_NEAR(e.rects[2].width(), 198.0f, 3.0f);
    NT_EXPECT_NEAR(e.rects[0].max.y, 600.0f, 1.0f);
    // The scene behind the middle gets the clicks, the docked window its own
    e.mouse(EventType::MouseMove, {780, 30});
    e.frame();
    NT_EXPECT(!e.ui.wantsMouse());
    e.mouse(EventType::MouseMove, {50, 300});
    e.frame();
    NT_EXPECT(e.ui.wantsMouse());
}

NT_TEST(Docking, Layouts) {
    Editor e;
    e.ui.dock("Objects", "main", DockSide::Left, 0.3f);
    e.ui.dockBeside("Log", "Objects", DockSide::Bottom, 0.4f);
    e.frames(3);
    e.drag({230, 170}, {400, 400}, {520, 450});
    String saved, again;
    e.ui.saveLayout(saved);

    Editor other;
    NT_REQUIRE(other.ui.loadLayout(saved));
    other.frames(3);
    other.ui.saveLayout(again);
    NT_EXPECT(saved == again);
    for (u32 i = 0; i < 3; ++i) NT_EXPECT(e.rects[i] == other.rects[i]);
    NT_EXPECT(e.middle == other.middle);

    NT_EXPECT(!other.ui.loadLayout("nonsense"));
    NT_EXPECT(!other.ui.loadLayout("Nothonics layout 1\nspace 5\nsplit x 0.5\nmiddle 0\n"));
    other.frame();
    NT_EXPECT(other.ui.docked("Objects"));
    const Span<const u8> bytes{reinterpret_cast<const u8*>(saved.cStr()), saved.size()};
    test::fuzz(bytes, [](Span<const u8> damaged) {
        Editor f;
        if (!f.ui.loadLayout({reinterpret_cast<const char*>(damaged.data()), damaged.size()})) return;
        f.frames(2);
        f.drag({230, 170}, {400, 400}, {362, 300});
    });
}
