#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>
#include <Nothonics/UI/View.h>

using namespace nt;
using namespace nt::ui;
using platform::Event, platform::EventType, platform::Key;

namespace {

struct Stage {
    View view;
    GlyphAtlas atlas;
    DrawList list;
    f32 scale = 1.0f;

    void frame(f64 seconds = 1.0 / 60.0) {
        view.update({800, 600}, scale, seconds);
        list.begin(&atlas, {{0, 0}, {800, 600}});
        view.draw(list);
    }
    bool mouse(EventType type, Vec2 p) {
        Event e{};
        e.type = type;
        if (type == EventType::MouseMove) e.mouseMove = {static_cast<i32>(p.x), static_cast<i32>(p.y)};
        else e.mouseButton = {platform::MouseButton::Left, 0, static_cast<i32>(p.x), static_cast<i32>(p.y)};
        return view.handleEvent(e);
    }
    bool click(Vec2 p) {
        mouse(EventType::MouseMove, p);
        const bool ours = mouse(EventType::MouseButtonDown, p);
        mouse(EventType::MouseButtonUp, p);
        frame();
        return ours;
    }
    bool key(Key k) {
        Event e{};
        e.type = EventType::KeyDown;
        e.key = {k, false, 0};
        const bool ours = view.handleEvent(e);
        frame();
        return ours;
    }
    bool at(ElementId id, f32 x, f32 y, f32 width, f32 height) {
        const Rect r = view.rect(id);
        const bool right = abs(r.min.x - x) < 0.6f && abs(r.min.y - y) < 0.6f && abs(r.width() - width) < 0.6f && abs(r.height() - height) < 0.6f;
        if (!right) {
            NT_LOG_WARNING("ViewTests", "at %.1f %.1f, %.1f x %.1f", static_cast<f64>(r.min.x), static_cast<f64>(r.min.y), static_cast<f64>(r.width()), static_cast<f64>(r.height()));
        }
        return right;
    }
};

} // namespace

NT_TEST(View, Layout) {
    Stage s;
    View& v = s.view;
    const ElementId column = v.add(v.root(), {.width = 400.0f, .height = 300.0f, .padding = {10, 20, 30, 40}, .gap = 5.0f, .anchor = {1, 0}});
    const ElementId top = v.add(column, {.height = 50.0f});
    const ElementId row = v.add(column, {.flow = Flow::Row, .height = Length::grow(), .gap = 10.0f});
    const ElementId bottom = v.add(column, {.width = Length::part(0.5f), .height = Length::part(0.25f), .margin = {0, 5, 0, 0}});
    const ElementId a = v.add(row, {.width = 100.0f});
    const ElementId b = v.add(row, {.width = Length::grow()});
    const ElementId c = v.add(row, {.width = Length::grow(3.0f), .least = {30, 0}});
    s.frame();
    NT_EXPECT(s.at(column, 400, 0, 400, 300));
    NT_EXPECT(s.at(top, 410, 20, 360, 50));
    NT_EXPECT(s.at(bottom, 410, 201, 180, 59)); // a quarter of the 240 less its margin
    const Rect middle = v.rect(row);
    NT_EXPECT_NEAR(middle.min.y, 75.0f, 0.6f);
    NT_EXPECT(s.at(a, 410, 75, 100, middle.height()));
    NT_EXPECT(s.at(b, 520, 75, 60, middle.height()));
    NT_EXPECT(s.at(c, 590, 75, 180, middle.height()));

    // Nothing changes: nothing is laid out again
    const u32 layouts = v.layouts();
    for (u32 i = 0; i < 10; ++i) s.frame();
    v.setText(a, "");
    v.setSize(a, 100.0f, Length::fit());
    s.frame();
    NT_EXPECT_EQ(v.layouts(), layouts);

    v.setSize(a, Length::fit(), Length::fit());
    v.setVisible(b, false);
    s.frame();
    NT_EXPECT(s.at(a, 410, 75, 0, middle.height()));
    NT_EXPECT_NEAR(v.rect(c).min.x, 420.0f, 0.6f); // the gap stays, b is gone
    NT_EXPECT_NEAR(v.rect(c).max.x, 770.0f, 0.6f);

    // Twice the size, and mirrored
    s.scale = 2.0f;
    v.setSize(column, 200.0f, 100.0f);
    s.frame();
    NT_EXPECT(s.at(column, 400, 0, 400, 200));
    s.scale = 1.0f;
    v.setSize(column, 400.0f, 300.0f);
    v.mirrored = true;
    s.frame();
    NT_EXPECT(s.at(column, 0, 0, 400, 300)); // (margins and padding do not turn)
    NT_EXPECT_NEAR(v.rect(a).max.x, 370.0f, 0.6f);

    v.remove(row);
    NT_EXPECT(!v.exists(row) && !v.exists(c));
    NT_EXPECT_EQ(v.count(), 4u);
}

NT_TEST(View, AlignmentAndText) {
    Stage s;
    View& v = s.view;
    // Alignment along and across
    const Align aligns[] = {Align::Start, Align::Center, Align::End, Align::Spread};
    const f32 starts[] = {0, 90, 180, 0}, seconds[] = {60, 150, 240, 240};
    for (u32 i = 0; i < 4; ++i) {
        v.clear(v.root());
        const ElementId row = v.add(v.root(), {.flow = Flow::Row, .width = 300.0f, .height = 100.0f, .align = aligns[i], .across = i == 3 ? Align::End : Align::Center});
        const ElementId a = v.add(row, {.width = 60.0f, .height = 20.0f}), b = v.add(row, {.width = 60.0f, .height = 40.0f});
        s.frame();
        NT_EXPECT(s.at(a, starts[i], i == 3 ? 80.0f : 40.0f, 60, 20));
        NT_EXPECT(s.at(b, seconds[i], i == 3 ? 60.0f : 30.0f, 60, 40));
    }
    // Text: its box fits, and gets higher where it has to break lines
    v.clear(v.root());
    const StringView story = "A sentence that does not fit into the narrow panel in one line.";
    const ElementId panel = v.add(v.root(), {.width = 200.0f, .padding = Vec4{10.0f}});
    const ElementId text = v.add(panel, {.wrap = true, .text = story});
    const ElementId loose = v.add(v.root(), {.anchor = {0, 1}, .text = "Short"});
    s.frame();
    NT_EXPECT(v.rect(text).height() > 50.0f);
    NT_EXPECT_NEAR(v.rect(text).width(), 180.0f, 0.6f);
    NT_EXPECT_NEAR(v.rect(panel).height(), v.rect(text).height() + 20.0f, 0.6f);
    NT_EXPECT_NEAR(v.rect(loose).width(), 40.0f, 10.0f);
    NT_EXPECT_NEAR(v.rect(loose).max.y, 600.0f, 0.6f);
    const f32 narrow = v.rect(text).height();
    v.setSize(panel, 700.0f, Length::fit());
    s.frame();
    NT_EXPECT(v.rect(text).height() < narrow * 0.5f);
    // In a row beside something fixed the text gives way
    v.clear(v.root());
    const ElementId row = v.add(v.root(), {.flow = Flow::Row, .width = 200.0f});
    const ElementId icon = v.add(row, {.width = 50.0f, .height = 50.0f}), beside = v.add(row, {.wrap = true, .text = story});
    s.frame();
    NT_EXPECT_NEAR(v.rect(icon).width(), 50.0f, 0.6f);
    NT_EXPECT_NEAR(v.rect(beside).width(), 150.0f, 1.0f);
    NT_EXPECT(v.rect(row).height() > 60.0f);
    // A grid that continues below
    v.clear(v.root());
    const ElementId grid = v.add(v.root(), {.flow = Flow::Row, .width = 230.0f, .gap = 10.0f, .wrap = true});
    ElementId slots[7];
    for (ElementId& slot : slots) slot = v.add(grid, {.width = 50.0f, .height = 40.0f});
    s.frame();
    NT_EXPECT(s.at(slots[3], 180, 0, 50, 40));
    NT_EXPECT(s.at(slots[4], 0, 50, 50, 40));
    NT_EXPECT_NEAR(v.rect(grid).height(), 90.0f, 0.6f);
    v.moveChild(slots[6], 0);
    s.frame();
    NT_EXPECT(s.at(slots[6], 0, 0, 50, 40));
    NT_EXPECT(s.at(slots[0], 60, 0, 50, 40));
}

NT_TEST(View, MovesAndLooks) {
    Stage s;
    View& v = s.view;
    const ElementId box = v.add(v.root(), {.width = 100.0f, .height = 100.0f, .look = {.fill = Color::hex(0x000000)}, .appear = {.seconds = 0.5f, .ease = Ease::Linear, .offset = {0, 40}}, .button = true});
    v.setLook(box, ElementState::Hovered, {.fill = Color::hex(0xFFFFFF)});
    s.frame(0.25);
    NT_EXPECT(s.at(box, 0, 20, 100, 100)); // half the way
    NT_EXPECT_NEAR(static_cast<f32>(s.list.quads()[0].colors[0] >> 24), 127.5f, 2.0f);
    s.frame(0.25);
    s.frame(0.25);
    NT_EXPECT(s.at(box, 0, 0, 100, 100));
    // Hovering changes the color in a moment, not at once
    s.mouse(EventType::MouseMove, {50, 50});
    s.frame(0.03);
    s.frame(0.03);
    const u32 gray = s.list.quads()[0].colors[0] & 255;
    NT_EXPECT(gray > 20 && gray < 235);
    s.frame(0.2);
    NT_EXPECT_EQ(s.list.quads()[0].colors[0] & 255, 255u);
    s.mouse(EventType::MouseMove, {500, 500});

    v.animate(box, Property::Offset, {200, 100, 0, 0}, {.seconds = 0.2f, .ease = Ease::Linear});
    v.animate(box, Property::Offset, {0, 0, 0, 0}, {.seconds = 0.1f, .next = true});
    s.frame(0.1);
    NT_EXPECT(s.at(box, 100, 50, 100, 100));
    s.frame(0.1);
    NT_EXPECT(s.at(box, 200, 100, 100, 100));
    NT_EXPECT(v.animating(box));
    s.frame(0.2);
    NT_EXPECT(s.at(box, 0, 0, 100, 100));
    NT_EXPECT(!v.animating(box));
    // Forth and back, around the middle; what is inside follows
    const ElementId inner = v.add(box, {.width = 20.0f, .height = 20.0f});
    v.animate(box, Property::Scale, {2, 0, 0, 0}, {.seconds = 0.1f, .ease = Ease::Linear, .repeats = 2, .backAndForth = true});
    s.frame(0.1);
    NT_EXPECT(s.at(box, -50, -50, 200, 200));
    NT_EXPECT(s.at(inner, -50, -50, 40, 40));
    s.frame(0.1);
    NT_EXPECT(s.at(box, 0, 0, 100, 100));
    // Sizes move the neighbours; those that glide take their time
    v.clear(v.root());
    const ElementId column = v.add(v.root(), {.width = 100.0f});
    const ElementId first = v.add(column, {.height = 10.0f}), second = v.add(column, {.height = 10.0f, .glide = 0.5f});
    s.frame();
    v.setSize(first, Length::fit(), 110.0f);
    s.frame(0.001);
    NT_EXPECT_NEAR(v.rect(second).min.y, 10.0f, 1.0f);
    s.frame(0.1);
    NT_EXPECT(v.rect(second).min.y > 40.0f && v.rect(second).min.y < 100.0f);
    for (u32 i = 0; i < 10; ++i) s.frame(0.1);
    NT_EXPECT_NEAR(v.rect(second).min.y, 110.0f, 0.6f);
    // Removing something that appears slowly
    const ElementId note = v.add(column, {.height = 30.0f, .appear = {.seconds = 0.2f}});
    for (u32 i = 0; i < 5; ++i) s.frame(0.1);
    v.remove(note);
    s.frame(0.1);
    NT_EXPECT(v.exists(note));
    NT_EXPECT_EQ(v.find("nothing"), 0u);
    s.frame(0.11);
    NT_EXPECT(!v.exists(note));
}

NT_TEST(View, Input) {
    Stage s;
    View& v = s.view;
    const ElementId menu = v.add(v.root(), {.width = 200.0f, .blocks = true});
    const ElementId play = v.add(menu, {.height = 40.0f, .button = true}), sound = v.add(menu, {.height = 40.0f, .toggle = true}), volume = v.add(menu, {.height = 40.0f, .steps = 10}),
                    off = v.add(menu, {.height = 40.0f, .button = true, .disabled = true}), end = v.add(menu, {.height = 40.0f, .button = true});
    v.clear(volume);
    const ElementId slider = v.add(volume, {.height = 40.0f, .slider = true, .steps = 10});
    s.frame();
    NT_EXPECT(s.click({100, 20}));
    NT_EXPECT(v.clicked(play) && !v.clicked(sound));
    s.frame();
    NT_EXPECT(!v.clicked(play));
    NT_EXPECT(s.click({100, 60}));
    NT_EXPECT(v.checked(sound) && v.changed(sound));
    NT_EXPECT(s.click({100, 140})); // disabled: taken, but nothing happens
    NT_EXPECT(!v.clicked(off));
    NT_EXPECT(!s.click({500, 500})); // the game's
    // A press that ends elsewhere
    s.mouse(EventType::MouseButtonDown, {100, 20});
    s.mouse(EventType::MouseMove, {100, 60});
    NT_EXPECT(s.mouse(EventType::MouseButtonUp, {100, 60}));
    s.frame();
    NT_EXPECT(!v.clicked(play) && !v.clicked(sound));
    // The slider follows the pointer, in steps
    s.mouse(EventType::MouseButtonDown, {41, 100});
    s.mouse(EventType::MouseMove, {131, 300});
    s.frame();
    NT_EXPECT_NEAR(v.value(slider), 0.7f, 1e-4f);
    NT_EXPECT(v.changed(slider));
    s.mouse(EventType::MouseButtonUp, {131, 300});

    // Keys only when something has the focus
    NT_EXPECT(!s.key(Key::Down));
    v.setFocus(play);
    NT_EXPECT(s.key(Key::Down));
    NT_EXPECT_EQ(v.focused(), sound);
    s.key(Key::Enter);
    NT_EXPECT(!v.checked(sound));
    s.key(Key::Down);
    s.key(Key::Right);
    NT_EXPECT_NEAR(v.value(slider), 0.8f, 1e-4f);
    s.key(Key::Down); // over the disabled one
    NT_EXPECT_EQ(v.focused(), end);
    s.key(Key::Tab);
    NT_EXPECT_EQ(v.focused(), play);
    s.key(Key::Escape);
    NT_EXPECT(v.cancelled());

    // Something in front of everything
    const ElementId question = v.add(v.root(), {.width = 100.0f, .height = 100.0f, .anchor = {1, 1}, .modal = true});
    const ElementId yes = v.add(question, {.height = 50.0f, .button = true});
    s.frame();
    NT_EXPECT(s.click({100, 20}));
    NT_EXPECT(!v.clicked(play));
    s.click({750, 520});
    NT_EXPECT(v.clicked(yes));
    v.setFocus(play);
    s.key(Key::Down);
    NT_EXPECT_EQ(v.focused(), yes);
    v.setVisible(question, false);
    s.frame();
    s.click({100, 20});
    NT_EXPECT(v.clicked(play));

    // A long list: wheel, finger and focus
    v.clear(v.root());
    const ElementId list = v.add(v.root(), {.width = 100.0f, .height = 100.0f, .scroll = true});
    ElementId rows[20];
    for (ElementId& row : rows) row = v.add(list, {.height = 20.0f, .button = true});
    s.frame();
    s.mouse(EventType::MouseMove, {50, 50});
    Event wheel{};
    wheel.type = EventType::MouseWheel;
    wheel.mouseWheel = {-1.0f, 0.0f};
    NT_EXPECT(v.handleEvent(wheel));
    for (u32 i = 0; i < 60; ++i) s.frame();
    NT_EXPECT_NEAR(v.rect(rows[3]).min.y, 0.0f, 1.0f);
    s.click({50, 10});
    NT_EXPECT(v.clicked(rows[3]));
    const auto touch = [&](EventType type, f32 y) {
        Event e{};
        e.type = type;
        e.touch = {3, 50.0f, y, 1.0f};
        return v.handleEvent(e);
    };
    NT_EXPECT(touch(EventType::TouchBegin, 90));
    touch(EventType::TouchMove, 70);
    touch(EventType::TouchMove, 30);
    touch(EventType::TouchEnd, 30);
    s.frame();
    NT_EXPECT_NEAR(v.rect(rows[6]).min.y, 0.0f, 1.0f);
    NT_EXPECT(v.events().empty() || !v.clicked(rows[7]));
    v.setFocus(rows[19]);
    for (u32 i = 0; i < 60; ++i) s.frame();
    NT_EXPECT_NEAR(v.rect(rows[19]).max.y, 100.0f, 1.0f);
}

namespace {
constexpr StringView kMenu = R"({
  "styles": {
    "text": { "textSize": 20, "textColor": "#E0E4EC" },
    "button": { "style": "text", "button": true, "padding": [16, 6], "fill": "#323848", "radius": 6, "textAlign": "center",
                "hovered": { "fill": "#4F8CFF", "scale": 1.05 }, "appear": { "seconds": 0.2, "offset": [0, 10], "ease": "BackOut" } }
  },
  "templates": { "slot": { "width": 40, "height": 40, "border": "#8090A080", "borderWidth": 1 } },
  "root": { "flow": "stack", "children": [
    { "id": "menu", "anchor": [0.5, 0.5], "width": "25%", "gap": 8, "children": [
      { "style": "text", "text": "Pause", "bold": true },
      { "style": "button", "id": "resume", "text": "Resume" },
      { "style": "button", "id": "quit", "text": "Quit", "fill": "#703030" } ] },
    { "id": "bag", "flow": "row", "wrap": true, "width": 100, "gap": 4, "anchor": [0, 1] },
    { "id": "health", "anchor": [1, 1], "width": 200, "height": 16, "bar": "#40C060", "value": 0.5, "image": "frame", "slice": 4 } ] }
})";
}

NT_TEST(View, Files) {
    Stage s;
    View& v = s.view;
    String error;
    NT_EXPECT(!v.load(kMenu, &error)); // an unknown image
    NT_EXPECT(error.view().contains("frame"));
    v.nameImage("frame", 3, {16, 16});
    NT_REQUIRE(v.load(kMenu, &error));
    for (u32 i = 0; i < 30; ++i) s.frame();
    const ElementId menu = v.find("menu"), resume = v.find("resume"), quit = v.find("quit");
    NT_REQUIRE(menu && resume && quit);
    NT_EXPECT_NEAR(v.rect(menu).width(), 200.0f, 0.6f);
    NT_EXPECT_NEAR(v.rect(menu).center().x, 400.0f, 1.0f);
    NT_EXPECT(v.look(quit).fill == Color::hex(0x703030));
    NT_EXPECT(v.look(resume).fill == Color::hex(0x323848));
    NT_EXPECT(v.text(resume) == "Resume");
    NT_EXPECT_EQ(v.childCount(menu), 3u);
    const ElementId bag = v.find("bag");
    for (u32 i = 0; i < 3; ++i) NT_EXPECT(v.create("slot", bag) != 0);
    NT_EXPECT_EQ(v.create("none", bag), 0u);
    s.frame();
    NT_EXPECT_NEAR(v.rect(bag).height(), 84.0f, 0.6f);

    // Mistakes are named, and leave what is there
    const char* const wrong[] = {"{", "{}", R"({"root": {"widht": 3}})", R"({"root": {"width": "wide"}})", R"({"root": {"style": "a"}, "styles": {"a": {"style": "a"}}})",
                                 R"({"root": {}, "templates": {"x": {"fill": "red"}}})"};
    for (const char* const w : wrong) {
        error.clear();
        NT_EXPECT(!v.load(w, &error));
        NT_EXPECT(!error.empty());
        NT_EXPECT(v.exists(menu));
    }
    const u32 count = v.count();
    NT_REQUIRE(v.load(kMenu));
    NT_EXPECT_EQ(v.count(), count - 3);

    test::fuzz({reinterpret_cast<const u8*>(kMenu.data()), kMenu.size()}, [](Span<const u8> damaged) {
        Stage f;
        f.view.nameImage("frame", 3, {16, 16});
        if (!f.view.load({reinterpret_cast<const char*>(damaged.data()), damaged.size()})) return;
        f.frame();
        f.click({400, 300});
    });
}
