#include <Game/DemoSelector.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace sandbox;
using platform::Event, platform::EventType, platform::Key;
using Type = DemoSelector::Action::Type;

namespace {

// The start screen in a window, with a hand on the mouse and the keyboard.
struct Screen {
    ui::Context ui;
    DemoSelector selector;
    Vec2 extent;

    explicit Screen(Vec2 size, f32 scale = 1.0f) : extent(size) {
        ui.setScale(scale);
        frames();
    }
    void frames(u32 count = 60) { // long enough for all scrolling
        for (u32 i = 0; i < count; ++i) {
            ui.beginFrame(extent, 1.0 / 60.0);
            selector.draw(ui, extent, 1.0f / 60.0f);
            ui.endFrame();
        }
    }
    DemoSelector::Action key(Key key) {
        Event e{};
        e.type = EventType::KeyDown;
        e.key.key = key;
        return selector.onEvent(e);
    }
    void move(Vec2 to) {
        Event e{};
        e.type = EventType::MouseMove;
        e.mouseMove = {static_cast<i32>(to.x), static_cast<i32>(to.y)};
        (void)selector.onEvent(e);
    }
    DemoSelector::Action press(Vec2 at) {
        Event e{};
        e.type = EventType::MouseButtonDown;
        e.mouseButton = {platform::MouseButton::Left, 0, static_cast<i32>(at.x), static_cast<i32>(at.y)};
        return selector.onEvent(e);
    }
    void release() {
        Event e{};
        e.type = EventType::MouseButtonUp;
        e.mouseButton.button = platform::MouseButton::Left;
        (void)selector.onEvent(e);
    }
    void wheel(f32 delta) {
        Event e{};
        e.type = EventType::MouseWheel;
        e.mouseWheel.delta = delta;
        (void)selector.onEvent(e);
    }
    DemoSelector::Action touch(EventType type, Vec2 at) {
        Event e{};
        e.type = type;
        e.touch.id = 3;
        e.touch.x = at.x;
        e.touch.y = at.y;
        return selector.onEvent(e);
    }
    bool inView(u32 index) const {
        const ui::Rect card = selector.cardRect(index);
        return card.min.y >= selector.view().min.y - 1.0f && card.max.y <= selector.view().max.y + 1.0f && card.min.x >= 0.0f && card.max.x <= extent.x;
    }
};

constexpr Vec2 kSizes[] = {{1600, 1075}, {1600, 900}, {1920, 1080}, {3840, 2160}, {1280, 720}, {1024, 768}, {800, 600}, {640, 480}, {400, 800}, {320, 240}, {60, 40}};

u32 count() { return static_cast<u32>(demos().size()); }

} // namespace

NT_TEST(DemoSelector, ShowsAllDemosInUsualWindows) {
    const Vec2 usual[] = {{1600, 1075}, {1600, 900}, {1920, 1080}, {3840, 2160}, {1280, 720}};
    for (const Vec2 size : usual) {
        Screen screen(size);
        NT_EXPECT(!screen.selector.scrolls());
        for (u32 i = 0; i < count(); ++i) NT_EXPECT(screen.inView(i));
    }
    Screen dense({3840, 2160}, 2.0f);
    NT_EXPECT(!dense.selector.scrolls());
}

NT_TEST(DemoSelector, CardsDoNotOverlap) {
    for (const Vec2 size : kSizes) {
        Screen screen(size);
        for (u32 i = 0; i < count(); ++i) {
            for (u32 j = 0; j < i; ++j) NT_EXPECT(!screen.selector.cardRect(i).overlaps(screen.selector.cardRect(j)));
        }
    }
}

NT_TEST(DemoSelector, KeysKeepTheChoiceInView) {
    const Key keys[] = {Key::Down, Key::Up, Key::Right, Key::Left, Key::PageDown, Key::PageUp, Key::End, Key::Home};
    for (const Vec2 size : kSizes) {
        if (size.y < 400.0f) continue; // smaller than a card
        Screen screen(size);
        for (const Key key : keys) {
            for (u32 i = 0; i < count() + 3; ++i) {
                screen.key(key);
                screen.frames(40);
                NT_EXPECT(screen.inView(screen.selector.selected()));
            }
        }
    }
}

NT_TEST(DemoSelector, ArrowsReachEveryDemo) {
    Screen screen({1600, 900});
    for (u32 i = 0; i < count(); ++i) {
        NT_EXPECT_EQ(screen.selector.selected(), i);
        screen.key(Key::Right);
    }
    NT_EXPECT_EQ(screen.selector.selected(), 0u); // around
    screen.key(Key::Left);
    NT_EXPECT_EQ(screen.selector.selected(), count() - 1);
    // Down goes through all rows in the same column, and back to the first
    screen.key(Key::Home);
    u32 rows = 0;
    f32 y = -1.0f;
    do {
        const ui::Rect card = screen.selector.cardRect(screen.selector.selected());
        NT_EXPECT(card.min.y > y);
        NT_EXPECT_EQ(card.min.x, screen.selector.cardRect(0).min.x);
        y = card.min.y;
        screen.key(Key::Down);
    } while (screen.selector.selected() != 0 && ++rows < 50);
    NT_EXPECT(rows > 3 && rows < 50);
    screen.key(Key::Up);
    NT_EXPECT_EQ(screen.selector.cardRect(screen.selector.selected()).min.y, y);
}

NT_TEST(DemoSelector, ARestingMouseLeavesTheKeysAlone) {
    Screen screen({1600, 900});
    const Vec2 onFourth = screen.selector.cardRect(3).center();
    screen.move({5, 5});
    screen.move(onFourth);
    NT_EXPECT_EQ(screen.selector.selected(), 3u);
    screen.key(Key::Right);
    screen.move(onFourth); // Windows reports a mouse that has not moved, and hands tremble
    screen.move(onFourth + Vec2{2, 1});
    screen.frames();
    NT_EXPECT_EQ(screen.selector.selected(), 4u);
    screen.move(onFourth + Vec2{20, 0});
    NT_EXPECT_EQ(screen.selector.selected(), 3u);
}

NT_TEST(DemoSelector, ReopensOnTheLastDemo) {
    Screen screen({1024, 500});
    screen.selector.select(count() - 1);
    screen.move(screen.selector.cardRect(0).center()); // where the mouse happens to be
    screen.frames();
    NT_EXPECT_EQ(screen.selector.selected(), count() - 1);
    NT_EXPECT(screen.inView(count() - 1));
}

NT_TEST(DemoSelector, Starts) {
    Screen screen({1600, 900});
    screen.key(Key::Right);
    DemoSelector::Action action = screen.key(Key::Enter);
    NT_EXPECT(action.type == Type::Launch);
    NT_EXPECT_EQ(action.demo, 1u);
    action = screen.press(screen.selector.cardRect(5).center());
    NT_EXPECT(action.type == Type::Launch);
    NT_EXPECT_EQ(action.demo, 5u);
    NT_EXPECT(screen.press({2, 2}).type == Type::None);
    NT_EXPECT(screen.key(Key::Escape).type == Type::Quit);
}

NT_TEST(DemoSelector, FindsNames) {
    Screen screen({1600, 900});
    const auto name = [&] { return StringView(demos()[screen.selector.selected()].name); };
    screen.key(Key::T);
    NT_EXPECT(name() == "Town");
    screen.frames(120); // a pause: a new name
    const Key pla[] = {Key::P, Key::L, Key::A};
    for (const Key key : pla) screen.key(key);
    NT_EXPECT(name() == "Platform");
    screen.frames(120);
    // The same letter again goes through all names that start with it
    screen.key(Key::P);
    NT_EXPECT(name() == "Party");
    screen.key(Key::P);
    NT_EXPECT(name() == "Physics");
    screen.key(Key::P);
    NT_EXPECT(name() == "Particles");
    screen.key(Key::P);
    NT_EXPECT(name() == "Platform");
    screen.frames(120);
    screen.key(Key::X); // none
    NT_EXPECT(name() == "Platform");
}

NT_TEST(DemoSelector, WheelAndScrollBar) {
    Screen screen({800, 600});
    NT_REQUIRE(screen.selector.scrolls());
    NT_EXPECT(!screen.inView(count() - 1));
    for (u32 i = 0; i < 30; ++i) screen.wheel(-1.0f);
    screen.frames();
    NT_EXPECT(screen.inView(count() - 1));
    NT_EXPECT(screen.inView(screen.selector.selected())); // it came along
    // A key wins over a wheel that still turns
    screen.move({200, 300});
    screen.wheel(1.0f);
    screen.frames(2);
    screen.key(Key::End);
    screen.frames();
    NT_EXPECT_EQ(screen.selector.selected(), count() - 1);
    NT_EXPECT(screen.inView(count() - 1));
    for (u32 i = 0; i < 30; ++i) screen.wheel(1.0f);
    screen.frames();
    NT_EXPECT(screen.inView(0));
    // The bar at the right edge
    const Vec2 bar{792, screen.selector.view().min.y + 10.0f};
    NT_EXPECT(screen.press(bar).type == Type::None);
    screen.move(bar + Vec2{0, 600});
    screen.frames();
    screen.release();
    NT_EXPECT(screen.inView(count() - 1));
    NT_EXPECT(screen.inView(screen.selector.selected()));
}

NT_TEST(DemoSelector, TouchTapsAndDrags) {
    Screen screen({400, 800});
    NT_REQUIRE(screen.selector.scrolls());
    const Vec2 from = screen.selector.cardRect(2).center();
    screen.touch(EventType::TouchBegin, from);
    for (u32 i = 1; i <= 20; ++i) screen.touch(EventType::TouchMove, from - Vec2{0, 10.0f * static_cast<f32>(i)}), screen.frames(1);
    NT_EXPECT(screen.touch(EventType::TouchEnd, from - Vec2{0, 200}).type == Type::None);
    screen.frames();
    NT_EXPECT_NEAR(screen.selector.cardRect(2).center().y, from.y - 200.0f, 1.5f);
    const u32 target = screen.selector.selected();
    const Vec2 at = screen.selector.cardRect(target).center();
    screen.touch(EventType::TouchBegin, at);
    const DemoSelector::Action action = screen.touch(EventType::TouchEnd, at + Vec2{1, 2});
    NT_EXPECT(action.type == Type::Launch);
    NT_EXPECT_EQ(action.demo, target);
}
