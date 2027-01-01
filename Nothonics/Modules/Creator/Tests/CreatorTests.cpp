#include <Nothonics/Creator/CreatorPanel.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::custom;

namespace {
constexpr const char* kCatalog = R"({"species": {"human": {"name": "Human", "sexes": ["female", "male"]}, "drake": {"name": "Drake", "sexes": ["male"]}},
  "categories": [
    {"category": {"id": "body", "name": "Body"}, "groups": [{"id": "all", "name": "All"}, {"id": "beast", "name": "Beast", "focus": "back"}], "features": [
      {"id": "body.fat", "name": "Fat", "group": "all", "kind": "slider", "min": -1, "max": 1, "default": 0, "low": "Lean", "high": "100% full"},
      {"id": "body.legs", "name": "Legs", "group": "all", "kind": "choice", "default": "usual", "choices": [{"id": "usual"}, {"id": "animal"}]},
      {"id": "body.tail", "name": "Tail", "group": "beast", "kind": "toggle", "default": false, "only": ["drake"]}]},
    {"category": {"id": "skin", "name": "Skin and all", "focus": "face"}, "groups": [{"id": "all", "name": "All"}], "features": [
      {"id": "skin.tone", "name": "Tone", "group": "all", "kind": "color", "default": "#f1c7a5", "swatches": ["#f1c7a5", "#3a2218"]},
      {"id": "skin.marks", "name": "Marks", "group": "all", "kind": "layers", "max": 3, "fields": [
        {"id": "design", "name": "Design", "kind": "choice", "default": "dot", "choices": [{"id": "dot"}, {"id": "own"}]},
        {"id": "size", "name": "Size", "kind": "slider", "min": 0, "max": 2, "default": 1}, {"id": "picture", "name": "Picture", "kind": "picture", "when": [{"id": "design", "is": "own"}]}]}]}]})";

struct Stage {
    Catalog catalog;
    ui::Context ui;
    CreatorPanel panel;
    UniquePtr<Editor> editor;
    bool ready = false;

    Stage() {
        if (!catalog.add(kCatalog) || !catalog.finish()) return;
        Config config;
        config.species = Name("human"), config.sex = Name("female");
        editor = makeUnique<Editor>(catalog, config), ready = true;
        frames(3);
    }
    void frames(u32 count) {
        for (; count > 0; --count) {
            ui.beginFrame({900.0f, 800.0f}, 1.0 / 60.0);
            panel.draw(ui, *editor);
            ui.endFrame();
        }
    }
    void mouse(platform::EventType type, Vec2 at) {
        platform::Event event;
        event.type = type;
        if (type == platform::EventType::MouseMove) event.mouseMove = {static_cast<i32>(at.x), static_cast<i32>(at.y)};
        else event.mouseButton = {platform::MouseButton::Left, 0, static_cast<i32>(at.x), static_cast<i32>(at.y)};
        ui.handleEvent(event);
        frames(1);
    }
};
} // namespace

NT_TEST(Creator, DrawsEveryTabOfEverySpecies) {
    Stage stage;
    NT_REQUIRE(stage.ready);
    NT_EXPECT(!stage.panel.rectOf(Name("body.fat")).empty() && stage.panel.rectOf(Name("skin.tone")).empty());
    NT_EXPECT(stage.panel.focus() == Name("body"));
    stage.panel.show(*stage.editor, Name("body.tail")); // people have none, so the first group of the tab stays open
    stage.frames(2);
    NT_EXPECT(!stage.panel.rectOf(Name("body.fat")).empty());
    NT_EXPECT(stage.editor->become(Name("drake"), Name("male")));
    stage.panel.show(*stage.editor, Name("body/beast"));
    stage.frames(2);
    NT_EXPECT(!stage.panel.rectOf(Name("body.tail")).empty() && stage.panel.focus() == Name("back"));
    stage.panel.show(*stage.editor, Name("skin.marks"));
    stage.editor->addLayer(Name("skin.marks"));
    stage.frames(2);
    NT_EXPECT(!stage.panel.rectOf(Name("skin.marks")).empty() && stage.panel.focus() == Name("face"));
}

NT_TEST(Creator, OneDragIsOneStep) {
    Stage stage;
    NT_REQUIRE(stage.ready);
    const ui::Rect slider = stage.panel.rectOf(Name("body.fat"));
    NT_REQUIRE(!slider.empty());
    using platform::EventType;
    const Vec2 from = slider.center();
    stage.mouse(EventType::MouseMove, from), stage.mouse(EventType::MouseButtonDown, from);
    for (u32 i = 1; i <= 5; ++i) stage.mouse(EventType::MouseMove, from + Vec2{8.0f * static_cast<f32>(i), 0.0f});
    NT_EXPECT(stage.editor->dragging() && stage.editor->traits().number("body.fat") > 0.1f);
    stage.mouse(EventType::MouseButtonUp, from + Vec2{40.0f, 0.0f});
    stage.frames(1);
    NT_EXPECT(!stage.editor->dragging() && stage.editor->undoName() == "Fat");
    NT_EXPECT(stage.editor->undo() && !stage.editor->canUndo() && stage.editor->traits().number("body.fat") == 0.0f);
}
