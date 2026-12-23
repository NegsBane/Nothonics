#include <Nothonics/Core/CVar.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>
#include <Nothonics/UI/Panels.h>

using namespace nt;
using namespace nt::ui;
using platform::Event, platform::EventType, platform::Key;

namespace {

// A UI on a screen of 800x600 with a hand on the mouse and the keyboard.
template <typename Draw>
struct Hand {
    Context ui;
    String clipboard;
    Draw draw; // the program

    explicit Hand(Draw d) : draw(d) {
        ui.setClipboard([](StringView text, void* user) { static_cast<Hand*>(user)->clipboard = text; },
                        [](String& text, void* user) {
                            text = static_cast<Hand*>(user)->clipboard;
                            return !text.empty();
                        }, this);
    }
    void frame(f64 seconds = 1.0 / 60.0) {
        ui.beginFrame({800, 600}, seconds);
        draw();
        ui.endFrame();
    }
    void frames(u32 count) {
        for (u32 i = 0; i < count; ++i) frame();
    }
    bool move(Vec2 p) {
        Event e{};
        e.type = EventType::MouseMove;
        e.mouseMove = {static_cast<i32>(p.x), static_cast<i32>(p.y)};
        return ui.handleEvent(e);
    }
    bool button(Vec2 p, bool down, platform::MouseButton which = platform::MouseButton::Left, u8 modifiers = 0) {
        Event e{};
        e.type = down ? EventType::MouseButtonDown : EventType::MouseButtonUp;
        e.mouseButton = {which, modifiers, static_cast<i32>(p.x), static_cast<i32>(p.y)};
        return ui.handleEvent(e);
    }
    void click(Vec2 p, platform::MouseButton which = platform::MouseButton::Left) {
        move(p);
        frame();
        button(p, true, which);
        frame();
        button(p, false, which);
        frame();
        frame(1.0); // not the first half of a double click
    }
    void drag(Vec2 from, Vec2 to) {
        move(from);
        frame();
        button(from, true);
        frame();
        move((from + to) * 0.5f);
        frame();
        move(to);
        frame();
        button(to, false);
        frame(1.0);
    }
    bool key(Key k, u8 modifiers = 0) {
        Event e{};
        e.type = EventType::KeyDown;
        e.key = {k, false, modifiers};
        const bool taken = ui.handleEvent(e);
        frame();
        return taken;
    }
    void type(const char* ascii) {
        for (const char* c = ascii; *c; ++c) {
            Event e{};
            e.type = EventType::TextInput;
            e.text.codepoint = static_cast<u8>(*c);
            e.text.utf8[0] = *c;
            ui.handleEvent(e);
        }
        frame();
    }
    bool wheel(f32 notches) {
        Event e{};
        e.type = EventType::MouseWheel;
        e.mouseWheel = {notches, 0.0f};
        return ui.handleEvent(e);
    }
    void touch(EventType type, Vec2 p) {
        Event e{};
        e.type = type;
        e.touch = {7, p.x, p.y, 1.0f};
        ui.handleEvent(e);
        frame();
    }
};

CVar<i32> gTestNumber("test.uiNumber", 1, "For the console test");

constexpr WindowDesc kFixed{.position = {100, 100}, .size = {300, 300}};

} // namespace

NT_TEST(Ui, Buttons) {
    u32 clicks[3] = {};
    Rect at[3];
    bool disabled = false;
    const auto draw = [&](Context& ui) {
        ui.beginWindow("Window", kFixed);
        for (u32 i = 0; i < 2; ++i) {
            ui.pushId(i);
            if (ui.button("Same")) ++clicks[i];
            at[i] = ui.lastRect();
            ui.popId();
        }
        ui.beginDisabled(disabled);
        if (ui.button("Same##third")) ++clicks[2];
        at[2] = ui.lastRect();
        ui.endDisabled();
        ui.endWindow();
    };
    Context* context = nullptr;
    Hand hand([&] { draw(*context); });
    context = &hand.ui;
    hand.frames(2);
    NT_EXPECT(at[1].min.y > at[0].max.y);
    hand.click(at[1].center());
    NT_EXPECT(clicks[0] == 0 && clicks[1] == 1 && clicks[2] == 0);
    // Down and up within one frame count too
    hand.move(at[0].center());
    hand.frame();
    NT_EXPECT(hand.button(at[0].center(), true));
    NT_EXPECT(hand.button(at[0].center(), false));
    hand.frame();
    NT_EXPECT_EQ(clicks[0], 1u);
    // Let go elsewhere: no click
    hand.drag(at[0].center(), at[1].center());
    NT_EXPECT(clicks[0] == 1 && clicks[1] == 1);
    disabled = true;
    hand.click(at[2].center());
    NT_EXPECT_EQ(clicks[2], 0u);
    disabled = false;
    hand.click(at[2].center());
    NT_EXPECT_EQ(clicks[2], 1u);
    // Beside the window the game gets the click
    NT_EXPECT(!hand.button({700, 500}, true));
    NT_EXPECT(!hand.button({700, 500}, false));
    hand.move({700, 500});
    hand.frame();
    NT_EXPECT(!hand.ui.wantsMouse());
}

NT_TEST(Ui, Windows) {
    Context* ui = nullptr;
    bool open = true, second = true;
    Rect inFirst, inSecond;
    u32 hits[2] = {};
    f32 width = 0.0f;
    Hand hand([&] {
        if (ui->beginWindow("First", {.position = {100, 100}, .size = {300, 300}, .open = &open})) {
            if (ui->button("A")) ++hits[0];
            inFirst = ui->lastRect();
            width = ui->availableWidth();
        }
        ui->endWindow();
        if (second) {
            ui->beginWindow("Second", {.position = {100, 100}, .size = {200, 200}});
            if (ui->button("B")) ++hits[1];
            inSecond = ui->lastRect();
            ui->endWindow();
        }
    });
    ui = &hand.ui;
    hand.frames(2);
    // The second lies on top until the first is clicked
    hand.click(inFirst.center());
    NT_EXPECT(hits[0] == 0 && hits[1] == 1);
    hand.click({350, 350});
    hand.click(inFirst.center());
    NT_EXPECT(hits[0] == 1 && hits[1] == 1);
    // Moves by the title
    const Rect before = inFirst;
    hand.drag({250, 110}, {290, 150});
    NT_EXPECT_NEAR(inFirst.min.x - before.min.x, 40.0f, 1.0f);
    NT_EXPECT_NEAR(inFirst.min.y - before.min.y, 40.0f, 1.0f);
    // Grows at the corner
    const f32 narrow = width;
    hand.drag({438, 438}, {488, 468});
    NT_EXPECT_NEAR(width - narrow, 50.0f, 1.0f);
    // Rolls up with the arrow, and closes
    hand.click({155, 152});
    inFirst = {};
    hand.frames(2);
    NT_EXPECT(inFirst.empty());
    hand.click({155, 152});
    NT_EXPECT(!inFirst.empty());
    hand.click({478, 152});
    NT_EXPECT(!open);
    second = false;
    hand.frames(2);
    NT_EXPECT(hand.ui.drawList().quads().empty());
}

NT_TEST(Ui, Numbers) {
    Context* ui = nullptr;
    f32 volume = 0.0f, exact = 1.0f;
    i32 count = 5;
    Vec3 vector{1, 2, 3};
    Rect slider, whole, drag, vectorRect;
    Hand hand([&] {
        ui->beginWindow("Window", {.position = {10, 10}, .size = {500, 400}});
        ui->slider("Volume", volume, 0.0f, 2.0f);
        slider = ui->lastRect();
        ui->slider("Count", count, 0, 10);
        whole = ui->lastRect();
        ui->drag("Exact", exact, 0.5f, -10.0f, 100.0f);
        drag = ui->lastRect();
        ui->drag("Vector", vector, 1.0f);
        vectorRect = ui->lastRect();
        ui->endWindow();
    });
    ui = &hand.ui;
    hand.frames(2);
    hand.click(slider.center());
    NT_EXPECT_NEAR(volume, 1.0f, 0.02f);
    hand.drag(slider.center(), {slider.max.x + 100.0f, slider.center().y});
    NT_EXPECT_EQ(volume, 2.0f);
    hand.drag(whole.center(), {whole.min.x + whole.width() * 0.71f, whole.center().y});
    NT_EXPECT_EQ(count, 7);
    hand.drag(drag.center(), drag.center() + Vec2{20, 0});
    NT_EXPECT_NEAR(exact, 11.0f, 0.01f);
    hand.drag(vectorRect.center(), vectorRect.center() + Vec2{4, 0}); // the last field
    NT_EXPECT_NEAR(vector.z, 7.0f, 0.01f);
    // A double click types a number, which stays in the limits
    hand.button(drag.center(), true);
    hand.frame();
    hand.button(drag.center(), false);
    hand.frame();
    hand.button(drag.center(), true);
    hand.frame();
    hand.button(drag.center(), false);
    hand.frame();
    NT_EXPECT(hand.ui.editingText());
    hand.type("42.5");
    NT_EXPECT_NEAR(exact, 11.0f, 0.01f);
    hand.key(Key::Enter);
    NT_EXPECT_NEAR(exact, 42.5f, 1e-4f);
    NT_EXPECT(!hand.ui.editingText());
    hand.button(whole.center(), true, platform::MouseButton::Left, platform::kModifierControl);
    hand.frame();
    hand.button(whole.center(), false);
    hand.type("999");
    hand.click({700, 500}); // leaving the field is enough
    NT_EXPECT_EQ(count, 10);
}

NT_TEST(Ui, TextField) {
    Context* ui = nullptr;
    String text("hello world"), notes, secret;
    Rect field, area, password;
    u32 submitted = 0;
    Hand hand([&] {
        ui->beginWindow("Window", {.position = {10, 10}, .size = {500, 400}});
        ui->textField("Name", text);
        if (ui->submitted()) ++submitted;
        field = ui->lastRect();
        ui->textArea("Notes", notes);
        area = ui->lastRect();
        ui->textField("Password", secret, "none", true);
        password = ui->lastRect();
        ui->endWindow();
    });
    ui = &hand.ui;
    constexpr u8 kShift = platform::kModifierShift, kControl = platform::kModifierControl;
    hand.frames(2);
    hand.type("ignored");
    NT_EXPECT(text == "hello world");
    hand.click({field.max.x - 4.0f, field.center().y});
    NT_EXPECT(hand.ui.editingText() && hand.ui.wantsKeyboard());
    hand.type("!");
    NT_EXPECT(text == "hello world!");
    hand.key(Key::Backspace);
    hand.key(Key::Left, kControl);
    hand.key(Key::Right, kShift | kControl);
    hand.key(Key::X, kControl);
    NT_EXPECT(text == "hello ");
    NT_EXPECT(hand.clipboard == "world");
    hand.key(Key::Home);
    hand.key(Key::V, kControl);
    NT_EXPECT(text == "worldhello ");
    hand.key(Key::A, kControl);
    hand.type("x\xC3");
    NT_EXPECT(text.size() == 2);
    hand.key(Key::A, kControl);
    hand.type("abc");
    hand.key(Key::Left, kShift);
    hand.key(Key::Delete);
    NT_EXPECT(text == "ab");
    hand.key(Key::Enter);
    NT_EXPECT_EQ(submitted, 1u);
    NT_EXPECT(!hand.ui.editingText());
    // Several keys within one slow frame, in their order
    hand.click(field.center());
    {
        Event keys[4]{};
        keys[0].type = keys[2].type = EventType::KeyDown;
        keys[1].type = keys[3].type = EventType::TextInput;
        keys[0].key = {Key::A, false, kControl};
        keys[2].key = {Key::Enter, false, 0};
        keys[1].text.utf8[0] = 'q', keys[1].text.codepoint = 'q';
        keys[3].text.utf8[0] = 'r', keys[3].text.codepoint = 'r';
        for (const Event& e : keys) hand.ui.handleEvent(e);
        hand.frame();
    }
    NT_EXPECT(text == "q" && submitted == 2);
    text = "ab";
    // Escape takes the old text back
    hand.click(field.center());
    hand.type("zzz");
    hand.key(Key::Escape);
    NT_EXPECT(text == "ab");

    // Tab goes on to the next field and starts editing there
    hand.click(field.center());
    hand.key(Key::Tab);
    hand.frame();
    hand.type("one");
    hand.key(Key::Enter);
    hand.type("three");
    hand.key(Key::Up);
    hand.key(Key::End);
    hand.type(" two");
    NT_EXPECT(notes == "one two\nthree");
    hand.key(Key::Down);
    hand.key(Key::Home);
    hand.type("> ");
    NT_EXPECT(notes == "one two\n> three");
    hand.key(Key::Tab);
    hand.frame();
    hand.type("pw");
    hand.key(Key::A, kControl);
    hand.key(Key::C, kControl);
    NT_EXPECT(secret == "pw");
    NT_EXPECT(!(hand.clipboard == "pw")); // passwords are not copied
    // Double click: a word
    text = "alpha beta";
    const f32 inBeta = field.min.x + 5.0f + measureText({nullptr, 15.0f}, "").x + 60.0f;
    hand.click({700, 500});
    hand.move({inBeta, field.center().y});
    for (u32 i = 0; i < 2; ++i) {
        hand.button({inBeta, field.center().y}, true);
        hand.frame();
        hand.button({inBeta, field.center().y}, false);
        hand.frame();
    }
    hand.type("B");
    NT_EXPECT(text == "alpha B");
}

NT_TEST(Ui, Popups) {
    Context* ui = nullptr;
    constexpr StringView kOptions[] = {"Low", "Medium", "High"};
    u32 quality = 0, behind = 0, modalClicks = 0, saved = 0;
    Rect combo, options[3], button, menu, item, yes, submenu, target, contextItem;
    bool askNow = false;
    Hand hand([&] {
        ui->beginWindow("Window", {.position = {10, 10}, .size = {500, 400}});
        ui->beginMenuBar();
        if (ui->beginMenu("File")) {
            if (ui->beginMenu("Recent")) {
                if (ui->menuItem("Old")) ++saved;
                item = ui->lastRect();
                ui->endMenu();
            }
            submenu = ui->lastRect();
            ui->endMenu();
        } else {
            menu = ui->lastRect();
        }
        ui->endMenuBar();
        combo = {};
        if (ui->beginCombo("Quality", kOptions[quality])) {
            for (u32 i = 0; i < 3; ++i) {
                if (ui->selectable(kOptions[i], i == quality)) quality = i;
                options[i] = ui->lastRect();
            }
            ui->endCombo();
        } else {
            combo = ui->lastRect();
        }
        for (u32 i = 0; i < 6; ++i) {
            ui->pushId(i);
            if (ui->button("Behind")) ++behind;
            if (i == 1) button = ui->lastRect();
            if (i == 5) {
                target = ui->lastRect();
                if (ui->beginContextMenu("context")) {
                    if (ui->menuItem("Delete")) saved += 100;
                    contextItem = ui->lastRect();
                    ui->endPopup();
                }
            }
            ui->popId();
        }
        if (askNow) ui->openPopup("Sure?");
        askNow = false;
        if (ui->beginModal("Sure?")) {
            if (ui->primaryButton("Yes")) {
                ++modalClicks;
                ui->closePopup();
            }
            yes = ui->lastRect();
            ui->endPopup();
        }
        ui->endWindow();
    });
    ui = &hand.ui;
    hand.frames(2);
    hand.click(combo.center());
    hand.click(options[2].center());
    NT_EXPECT_EQ(quality, 2u);
    // A click beside the list closes it and does nothing else
    hand.click(combo.center());
    NT_EXPECT(hand.ui.wantsMouse());
    hand.click(target.center());
    NT_EXPECT_EQ(behind, 0u);
    hand.click(target.center());
    NT_EXPECT_EQ(behind, 1u);
    // Menus
    const Rect menuButton = menu;
    hand.click(menuButton.center());
    hand.move(submenu.center());
    for (u32 i = 0; i < 20; ++i) hand.frame();
    hand.click(item.center());
    NT_EXPECT_EQ(saved, 1u);
    hand.frame();
    NT_EXPECT(!hand.ui.wantsKeyboard()); // all of it is closed
    hand.click(target.center(), platform::MouseButton::Right);
    hand.click(contextItem.center());
    NT_EXPECT_EQ(saved, 101u);
    // While a modal window is open, nothing else reacts
    askNow = true;
    hand.frames(3);
    hand.click({30, 380});
    hand.click(target.center());
    NT_EXPECT_EQ(behind, 1u);
    hand.click(yes.center());
    NT_EXPECT_EQ(modalClicks, 1u);
    hand.click(target.center());
    NT_EXPECT_EQ(behind, 2u);
    askNow = true;
    hand.frames(3);
    hand.key(Key::Escape);
    hand.click(target.center());
    NT_EXPECT_EQ(behind, 3u);
}

NT_TEST(Ui, Keyboard) {
    Context* ui = nullptr;
    u32 clicked = 0;
    f32 value = 0.5f;
    bool check = false;
    u32 choice = 0;
    constexpr StringView kOptions[] = {"One", "Two", "Three"};
    Hand hand([&] {
        ui->beginWindow("Window", kFixed);
        if (ui->button("A")) clicked |= 1;
        ui->sameLine();
        if (ui->button("B")) clicked |= 2;
        if (ui->button("C")) clicked |= 4;
        ui->sameLine();
        if (ui->button("D")) clicked |= 8;
        ui->slider("Value", value, 0.0f, 1.0f);
        ui->checkbox("Check", check);
        ui->combo("Choice", choice, kOptions);
        ui->endWindow();
    });
    ui = &hand.ui;
    hand.frames(2);
    NT_EXPECT(!hand.key(Key::Down)); // the game's, as long as the UI is not in use
    NT_EXPECT(hand.key(Key::Tab));   // A
    hand.key(Key::Right);            // B
    hand.key(Key::Down);             // D
    NT_EXPECT(hand.key(Key::Enter));
    NT_EXPECT_EQ(clicked, 8u);
    hand.key(Key::Left); // C
    hand.key(Key::Enter);
    NT_EXPECT_EQ(clicked, 12u);
    hand.key(Key::Down); // the slider
    hand.key(Key::Right);
    hand.key(Key::Right);
    NT_EXPECT_NEAR(value, 0.54f, 1e-4f);
    hand.key(Key::Down);
    hand.key(Key::Space);
    NT_EXPECT(check);
    hand.key(Key::Down); // the list
    hand.key(Key::Enter);
    hand.frames(2);
    hand.key(Key::Down);
    hand.key(Key::Enter);
    NT_EXPECT_EQ(choice, 1u);
    hand.key(Key::Tab); // back to the first
    hand.key(Key::Enter);
    NT_EXPECT_EQ(clicked, 13u);
    hand.key(Key::Escape);
    NT_EXPECT(!hand.key(Key::Enter));
}

NT_TEST(Ui, DragAndDrop) {
    Rect source, box, behind{{600, 400}, {780, 580}};
    String inBox, inScene;
    u32 clicks = 0, drops = 0;
    Context* context = nullptr;
    Hand hand([&] {
        Context& ui = *context;
        if (ui.beginWindow("Things", {.position = {20, 20}, .size = {300, 300}})) {
            clicks += ui.selectable("Lamp") ? 1 : 0;
            source = ui.lastRect();
            ui.dragSource("thing", "lamp.prefab", "Lamp");
            ui.button("Here");
            box = ui.lastRect();
            drops += ui.dropTarget("thing", inBox) ? 1 : 0;
            drops += ui.dropTarget("other", inBox) ? 1 : 0;
        }
        ui.endWindow();
        drops += ui.dropTarget("thing", behind, inScene) ? 1 : 0;
    });
    context = &hand.ui;
    hand.frames(2);
    hand.click(source.center());
    NT_EXPECT(clicks == 1 && drops == 0);
    hand.drag(source.center(), box.center());
    NT_EXPECT(clicks == 1 && drops == 1 && inBox == "lamp.prefab" && inScene.empty());
    hand.drag(source.center(), behind.center());
    NT_EXPECT(drops == 2 && inScene == "lamp.prefab");
    hand.drag(source.center(), {500, 100}); // nobody there
    hand.drag(source.center(), source.center() + Vec2{0, 1}); // held still: a click
    NT_EXPECT(drops == 2 && clicks == 2 && hand.ui.dragged().empty());
    // Escape calls it off
    hand.move(source.center());
    hand.frame();
    hand.button(source.center(), true);
    hand.frame();
    hand.move(box.center());
    hand.frame();
    NT_EXPECT(hand.ui.dragged() == "thing" && hand.ui.busy());
    NT_EXPECT(hand.key(Key::Escape));
    hand.frame();
    NT_EXPECT(hand.ui.dragged().empty());
    hand.button(box.center(), false);
    hand.frames(2);
    NT_EXPECT(drops == 2 && clicks == 2 && !hand.ui.busy());
}

NT_TEST(Ui, Reveal) {
    u32 wanted = kMaxU32;
    RowRange seen;
    Context* context = nullptr;
    Hand hand([&] {
        Context& ui = *context;
        if (ui.beginWindow("List", {.position = {20, 20}, .size = {300, 300}})) {
            ui.beginScroll("rows");
            const f32 top = ui.allocate({1, 0}).min.y;
            seen = ui.beginRows(1000, 20);
            for (u32 i = seen.begin; i < seen.end; ++i) ui.allocate({0, 20});
            ui.endRows();
            const f32 step = 20.0f + ui.style().spacing;
            if (wanted != kMaxU32) ui.reveal(top + static_cast<f32>(wanted) * step, top + static_cast<f32>(wanted + 1) * step);
            ui.endScroll();
        }
        ui.endWindow();
    });
    context = &hand.ui;
    hand.frames(3);
    NT_EXPECT(seen.begin == 0 && seen.end < 30);
    wanted = 500;
    hand.frame();
    wanted = kMaxU32;
    hand.frames(60);
    NT_EXPECT(seen.begin <= 500 && seen.end > 500);
}

NT_TEST(Ui, Scrolling) {
    Context* ui = nullptr;
    u32 drawn = 0, chosen = kMaxU32, first = 0;
    bool end = false, atEnd = false;
    Rect rowRect;
    Hand hand([&] {
        ui->beginWindow("Window", kFixed);
        ui->beginScroll("list", 150.0f);
        const RowRange rows = ui->beginRows(100000);
        drawn = rows.end - rows.begin;
        first = rows.begin;
        for (u32 i = rows.begin; i < rows.end; ++i) {
            ui->pushId(i);
            if (ui->selectable("Row", chosen == i)) chosen = i;
            if (i == rows.begin + 2) rowRect = ui->lastRect();
            ui->popId();
        }
        ui->endRows();
        atEnd = ui->scrolledToEnd();
        if (end) ui->scrollToEnd();
        end = false;
        ui->endScroll();
        ui->endWindow();
    });
    ui = &hand.ui;
    hand.frames(3);
    NT_EXPECT(drawn > 3 && drawn < 12);
    NT_EXPECT(!hand.wheel(-1.0f)); // the pointer is not there yet
    hand.move({200, 200});
    hand.frames(2);
    NT_EXPECT(hand.wheel(-2.0f));
    hand.frames(60);
    NT_EXPECT(first >= 3 && first <= 6);
    hand.click(rowRect.center());
    NT_EXPECT_EQ(chosen, first + 2);
    NT_EXPECT(!atEnd);
    end = true;
    hand.frames(60);
    NT_EXPECT(atEnd);
    NT_EXPECT_EQ(first + drawn, 100000u);
    // A finger: up and down scrolls, and does not choose
    const u32 before = first;
    hand.touch(EventType::TouchBegin, {200, 180});
    hand.touch(EventType::TouchMove, {200, 200});
    hand.touch(EventType::TouchMove, {200, 240});
    hand.touch(EventType::TouchMove, {200, 270});
    hand.touch(EventType::TouchEnd, {200, 270});
    NT_EXPECT(first < before);
    const u32 released = first;
    hand.frames(30);
    NT_EXPECT(first <= released); // goes on for a while
    hand.frames(200);
    const u32 rest = chosen;
    hand.touch(EventType::TouchBegin, rowRect.center());
    hand.touch(EventType::TouchEnd, rowRect.center());
    NT_EXPECT(chosen != rest && chosen == first + 2);
}

NT_TEST(Ui, TabsTreesTables) {
    Context* ui = nullptr;
    u32 shown = 0;
    bool hasSecond = true, childVisible = false;
    TableSort sort;
    Rect secondTab, node, cells[2];
    const TableColumn columns[] = {{"Name"}, {"Size", 80.0f}};
    Hand hand([&] {
        ui->beginWindow("Window", {.position = {10, 10}, .size = {500, 500}});
        if (ui->beginTabs("tabs")) {
            shown = 0;
            if (ui->tab("One")) shown = 1;
            if (hasSecond) {
                if (ui->tab("Two")) shown = 2;
                secondTab = ui->lastRect();
            }
            ui->endTabs();
        }
        childVisible = false;
        if (ui->beginTree("Node")) {
            ui->beginTree("Leaf", false, true);
            childVisible = true;
            ui->endTree();
        } else {
            node = ui->lastRect();
        }
        if (ui->beginTable("table", columns, {.height = 100.0f, .sort = &sort})) {
            for (u32 i = 0; i < 50; ++i) {
                ui->tableRow();
                ui->tableCell();
                ui->labelFormat("file%u", i);
                if (i == 0) cells[0] = ui->lastRect();
                ui->tableCell();
                ui->label("12 KB");
                if (i == 0) cells[1] = ui->lastRect();
            }
            ui->endTable();
        }
        ui->endWindow();
    });
    ui = &hand.ui;
    hand.frames(2);
    NT_EXPECT_EQ(shown, 1u);
    hand.click(secondTab.center());
    NT_EXPECT_EQ(shown, 2u);
    hasSecond = false;
    hand.frames(2);
    NT_EXPECT_EQ(shown, 1u);
    NT_EXPECT(!childVisible);
    hand.click({node.min.x + 8.0f, node.center().y});
    NT_EXPECT(childVisible);
    hand.click({node.min.x + 8.0f, node.center().y});
    NT_EXPECT(!childVisible);
    NT_EXPECT_NEAR(cells[0].min.y, cells[1].min.y, 0.5f);
    NT_EXPECT(cells[1].min.x > 380.0f && cells[1].max.x < 510.0f);
    // The header above the second column
    const Vec2 header{cells[1].center().x, cells[0].min.y - 20.0f};
    hand.click(header);
    NT_EXPECT(sort.column == 1 && !sort.descending);
    hand.click(header);
    NT_EXPECT(sort.column == 1 && sort.descending);
    // Its edge moves
    const f32 before = cells[1].min.x, edge = before - 5.0f;
    hand.drag({edge, header.y}, {edge - 60.0f, header.y});
    NT_EXPECT_NEAR(cells[1].min.x, before - 60.0f, 2.0f);
}

NT_TEST(Ui, Console) {
    Context* ui = nullptr;
    Console console;
    i32 calls = 0;
    console.addCommand("spawn", "Makes something", [](Console&, StringView arguments, void* user) { *static_cast<i32*>(user) += arguments == "crate 3" ? 1 : 100; }, &calls);
    Hand hand([&] { console.draw(*ui); });
    ui = &hand.ui;
    console.setOpen(true);
    hand.frames(3);
    NT_EXPECT(hand.ui.editingText()); // ready for typing
    NT_LOG_INFO("UiTest", "a line\nand another");
    NT_REQUIRE(console.lineCount() >= 2);
    NT_EXPECT(console.line(console.lineCount() - 2) == "[UiTest] a line");
    hand.type("test.uiN");
    hand.key(Key::Tab);
    hand.type("7");
    hand.key(Key::Enter);
    hand.frames(2);
    NT_EXPECT_EQ(gTestNumber.get(), 7);
    NT_EXPECT(hand.ui.editingText());
    hand.type("spawn crate 3");
    hand.key(Key::Enter);
    hand.frames(2);
    NT_EXPECT_EQ(calls, 1);
    hand.key(Key::Up); // the last line again
    hand.key(Key::Enter);
    hand.frames(2);
    NT_EXPECT_EQ(calls, 2);
    hand.key(Key::Up);
    hand.key(Key::Up);
    hand.key(Key::Backspace);
    hand.type("9");
    hand.key(Key::Enter);
    NT_EXPECT_EQ(gTestNumber.get(), 9);
    const u32 before = console.lineCount();
    console.run("nonsense 1");
    console.run("test.uiNumber x");
    NT_EXPECT(console.lineCount() >= before + 4);
    NT_EXPECT_EQ(gTestNumber.get(), 9);
    for (u32 i = 0; i < 5000; ++i) console.print("filler");
    NT_EXPECT_EQ(console.lineCount(), 2000u);
    hand.frames(3);
    console.run("clear");
    NT_EXPECT_EQ(console.lineCount(), 0u);
    console.setOpen(false);
    hand.frames(2);
    NT_EXPECT(!hand.ui.editingText());
}

NT_TEST(Ui, Layout) {
    Context* ui = nullptr;
    Rect cells[3], beside[2], fitted;
    StringView link;
    Hand hand([&] {
        ui->beginWindow("Window", {.position = {0, 0}, .size = {400, 300}});
        const f32 widths[] = {100.0f, 1.0f, 0.5f};
        ui->row(widths);
        for (Rect& cell : cells) {
            ui->button("x");
            cell = ui->lastRect();
        }
        ui->button("left");
        beside[0] = ui->lastRect();
        ui->sameLine();
        ui->button("right");
        beside[1] = ui->lastRect();
        link = ui->richText("Some [b]bold[/b] and [color=#FF0000]red[/color] words with [link=go]a[/link] link, [[not a tag], over some lines of text.");
        ui->endWindow();
        ui->beginWindow("Fits", {.position = {410, 0}});
        ui->button("A rather long button that makes it wide");
        fitted = ui->lastRect();
        ui->endWindow();
    });
    ui = &hand.ui;
    hand.ui.setScale(1.5f);
    hand.frames(3);
    NT_EXPECT_NEAR(cells[0].width(), 150.0f, 1.0f);
    NT_EXPECT_NEAR(cells[1].width(), cells[2].width() * 2.0f, 2.0f);
    NT_EXPECT_NEAR(cells[2].max.x, 600.0f - 15.0f - 2.0f, 2.0f);
    NT_EXPECT(cells[0].min.y == cells[2].min.y && beside[0].min.y > cells[0].max.y);
    NT_EXPECT(beside[1].min.x > beside[0].max.x && beside[1].min.y == beside[0].min.y);
    NT_EXPECT(fitted.width() > 300.0f && fitted.min.x >= 600.0f);
    // Nothing is drawn outside of the screen's clip, and everything has a place in the picture
    for (const DrawList::Command& c : hand.ui.drawList().commands()) NT_EXPECT(c.first + c.count <= hand.ui.drawList().quads().size());
}
