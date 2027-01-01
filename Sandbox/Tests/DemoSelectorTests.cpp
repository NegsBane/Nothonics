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
        const ui::Rect item = selector.itemRect(index);
        return item.min.y >= selector.view().min.y - 1.0f && item.max.y <= selector.view().max.y + 1.0f && item.min.x >= 0.0f && item.max.x <= extent.x;
    }
    bool inWindow(const ui::Rect& rect) const { return rect.min.x >= 0.0f && rect.min.y >= 0.0f && rect.max.x <= extent.x && rect.max.y <= extent.y; }
};

constexpr Vec2 kSizes[] = {{1600, 1075}, {1600, 900}, {1920, 1080}, {3840, 2160}, {1280, 720}, {1024, 768}, {800, 600}, {640, 480}, {400, 800}, {320, 240}, {60, 40}};

u32 count() { return static_cast<u32>(demos().size()); }

} // namespace

NT_TEST(DemoSelector, TheListIsLeftAndTheInformationRight) {
    const Vec2 usual[] = {{1600, 1075}, {1600, 900}, {1920, 1080}, {3840, 2160}, {1280, 720}, {1024, 768}, {800, 600}};
    for (const Vec2 size : usual) {
        Screen screen(size);
        const DemoSelector& s = screen.selector;
        NT_EXPECT(!s.stacked());
        NT_EXPECT(s.listPanel().max.x <= s.infoPanel().min.x && s.infoPanel().width() > 1.5f * s.listPanel().width());
        NT_EXPECT_EQ(s.listPanel().min.y, s.infoPanel().min.y);
        NT_EXPECT(screen.inWindow(s.listPanel()) && screen.inWindow(s.infoPanel()));
        // The button is in the panel of the information, and the names are in that of the list
        NT_EXPECT(s.startButton().min.x >= s.infoPanel().min.x && s.startButton().max.x <= s.infoPanel().max.x && s.startButton().max.y <= s.infoPanel().max.y);
        NT_EXPECT(s.startButton().width() > 60.0f && s.startButton().height() > 24.0f);
        NT_EXPECT(s.view().min.x >= s.listPanel().min.x && s.view().max.x <= s.listPanel().max.x);
        NT_EXPECT(screen.inView(0));
    }
    Screen dense({3840, 2160}, 2.0f);
    NT_EXPECT(!dense.selector.stacked() && dense.inWindow(dense.selector.startButton()));
}

NT_TEST(DemoSelector, EveryDemoSaysWhatItIs) {
    for (const DemoInfo& demo : demos()) {
        NT_EXPECT(StringView(demo.name).size() > 2 && StringView(demo.group).size() > 2 && StringView(demo.description).size() > 20);
        NT_EXPECT(demo.details && StringView(demo.details).size() > 40); // for the panel beside the list
    }
}

NT_TEST(DemoSelector, NarrowWindowsHaveTheInformationBelow) {
    const Vec2 narrow[] = {{400, 800}, {320, 480}, {480, 640}};
    for (const Vec2 size : narrow) {
        Screen screen(size);
        const DemoSelector& s = screen.selector;
        NT_EXPECT(s.stacked());
        NT_EXPECT(s.listPanel().max.y <= s.infoPanel().min.y);
        NT_EXPECT(screen.inWindow(s.listPanel()) && screen.inWindow(s.infoPanel()) && screen.inWindow(s.startButton()));
        NT_EXPECT(s.view().height() > 3.0f * s.itemRect(0).height()); // some names at least
    }
}

NT_TEST(DemoSelector, NamesAreOneBelowTheOther) {
    for (const Vec2 size : kSizes) {
        Screen screen(size);
        for (u32 i = 1; i < count(); ++i) {
            NT_EXPECT(screen.selector.itemRect(i).min.y >= screen.selector.itemRect(i - 1).max.y);
            NT_EXPECT_EQ(screen.selector.itemRect(i).min.x, screen.selector.itemRect(0).min.x);
        }
    }
}

NT_TEST(DemoSelector, KeysKeepTheChoiceInView) {
    const Key keys[] = {Key::Down, Key::Up, Key::PageDown, Key::PageUp, Key::End, Key::Home};
    for (const Vec2 size : kSizes) {
        if (size.y < 400.0f) continue; // hardly room for a name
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
        screen.key(Key::Down);
    }
    NT_EXPECT_EQ(screen.selector.selected(), 0u); // around
    screen.key(Key::Up);
    NT_EXPECT_EQ(screen.selector.selected(), count() - 1);
    // A page at a time, and no farther than the ends
    screen.key(Key::Home);
    u32 pages = 0;
    while (screen.selector.selected() != count() - 1 && ++pages < 50) {
        const u32 was = screen.selector.selected();
        screen.key(Key::PageDown);
        NT_EXPECT(screen.selector.selected() > was);
    }
    NT_EXPECT(pages > 1 && pages < 50);
    screen.key(Key::PageDown);
    NT_EXPECT_EQ(screen.selector.selected(), count() - 1);
    screen.key(Key::End), screen.key(Key::PageUp);
    NT_EXPECT(screen.selector.selected() < count() - 1);
}

NT_TEST(DemoSelector, AClickChoosesAndTheButtonStarts) {
    Screen screen({1600, 900});
    // A click on a name shows it and does not start it
    DemoSelector::Action action = screen.press(screen.selector.itemRect(5).center());
    screen.release();
    NT_EXPECT(action.type == Type::None);
    NT_EXPECT_EQ(screen.selector.selected(), 5u);
    screen.frames(60); // no double click
    action = screen.press(screen.selector.startButton().center());
    NT_EXPECT(action.type == Type::Launch);
    NT_EXPECT_EQ(action.demo, 5u);
    // Moving over names changes nothing
    screen.move(screen.selector.itemRect(2).center());
    screen.frames(5);
    NT_EXPECT_EQ(screen.selector.selected(), 5u);
    // Two quick clicks on a name start it; two slow ones do not, and neither do clicks on two names
    NT_EXPECT(screen.press(screen.selector.itemRect(7).center()).type == Type::None);
    screen.frames(6);
    action = screen.press(screen.selector.itemRect(7).center());
    NT_EXPECT(action.type == Type::Launch);
    NT_EXPECT_EQ(action.demo, 7u);
    NT_EXPECT(screen.press(screen.selector.itemRect(3).center()).type == Type::None);
    screen.frames(60);
    NT_EXPECT(screen.press(screen.selector.itemRect(3).center()).type == Type::None);
    screen.frames(60);
    NT_EXPECT(screen.press(screen.selector.itemRect(4).center()).type == Type::None);
    screen.frames(3);
    NT_EXPECT(screen.press(screen.selector.itemRect(3).center()).type == Type::None);
    NT_EXPECT_EQ(screen.selector.selected(), 3u);
    // Keys
    screen.key(Key::Down);
    action = screen.key(Key::Enter);
    NT_EXPECT(action.type == Type::Launch);
    NT_EXPECT_EQ(action.demo, 4u);
    NT_EXPECT(screen.press({2, 2}).type == Type::None);
    NT_EXPECT(screen.press(screen.selector.infoPanel().min + Vec2{40, 40}).type == Type::None); // the information itself is not a button
    NT_EXPECT(screen.key(Key::Escape).type == Type::Quit);
}

NT_TEST(DemoSelector, ReopensOnTheLastDemo) {
    Screen screen({1024, 500});
    screen.selector.select(count() - 1);
    screen.move(screen.selector.itemRect(0).center()); // where the mouse happens to be
    screen.frames();
    NT_EXPECT_EQ(screen.selector.selected(), count() - 1);
    NT_EXPECT(screen.inView(count() - 1));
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
    NT_EXPECT(screen.inView(screen.selector.selected()) || (screen.frames(), screen.inView(screen.selector.selected())));
    screen.frames(120);
    // The same letter again goes through all names that start with it
    screen.key(Key::P);
    NT_EXPECT(name() == "Party");
    screen.key(Key::P);
    NT_EXPECT(name() == "Physics");
    screen.key(Key::P);
    NT_EXPECT(name() == "People");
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
    NT_EXPECT_EQ(screen.selector.selected(), 0u); // the choice stays what it was
    // A key brings the choice back into view
    screen.key(Key::Down);
    screen.frames();
    NT_EXPECT(screen.inView(1));
    for (u32 i = 0; i < 30; ++i) screen.wheel(-1.0f);
    screen.frames();
    for (u32 i = 0; i < 30; ++i) screen.wheel(1.0f);
    screen.frames();
    NT_EXPECT(screen.inView(0));
    // The bar at the right edge of the list
    const Vec2 bar{screen.selector.view().max.x - 2.0f, screen.selector.view().min.y + 10.0f};
    NT_EXPECT(screen.press(bar).type == Type::None);
    screen.move(bar + Vec2{0, 600});
    screen.frames();
    screen.release();
    NT_EXPECT(screen.inView(count() - 1));
    NT_EXPECT_EQ(screen.selector.selected(), 1u);
}

NT_TEST(DemoSelector, TouchTapsAndDrags) {
    Screen screen({400, 800});
    NT_REQUIRE(screen.selector.scrolls());
    const Vec2 from = screen.selector.itemRect(6).center();
    screen.touch(EventType::TouchBegin, from);
    for (u32 i = 1; i <= 20; ++i) screen.touch(EventType::TouchMove, from - Vec2{0, 10.0f * static_cast<f32>(i)}), screen.frames(1);
    NT_EXPECT(screen.touch(EventType::TouchEnd, from - Vec2{0, 200}).type == Type::None);
    screen.frames();
    NT_EXPECT_NEAR(screen.selector.itemRect(6).center().y, from.y - 200.0f, 1.5f);
    NT_EXPECT_EQ(screen.selector.selected(), 0u); // dragging chooses nothing
    // A tap on a name chooses it, a tap on the button starts it
    u32 target = 0;
    for (u32 i = 0; i < count(); ++i) target = screen.inView(i) ? i : target;
    const Vec2 at = screen.selector.itemRect(target).center();
    screen.touch(EventType::TouchBegin, at);
    NT_EXPECT(screen.touch(EventType::TouchEnd, at + Vec2{1, 2}).type == Type::None);
    NT_EXPECT_EQ(screen.selector.selected(), target);
    screen.frames(60);
    const Vec2 button = screen.selector.startButton().center();
    screen.touch(EventType::TouchBegin, button);
    const DemoSelector::Action action = screen.touch(EventType::TouchEnd, button);
    NT_EXPECT(action.type == Type::Launch);
    NT_EXPECT_EQ(action.demo, target);
}
