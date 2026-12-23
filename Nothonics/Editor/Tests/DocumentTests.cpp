#include <Nothonics/Core/Random.h>
#include <Nothonics/Editor/Document.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::editor;

namespace {

struct Follow {
    ecs::Entity target;
    f32 distance = 2.0f;
    u32 mode = 0;
};
void describeFollow(runtime::Fields& f, Follow& c) {
    f("target", c.target);
    f("distance", c.distance);
    f.renamed("kind", "mode");
    f("mode", c.mode);
    if (f.reading() && f.version() < 2) c.distance *= 0.01f; // centimeters
}
runtime::ComponentTypes types() {
    runtime::ComponentTypes t;
    runtime::addEngineComponents(t);
    t.add<Follow>("Follow", &describeFollow, 2);
    return t;
}

constexpr const char* kScene = R"({
  "versions": {"Follow": 1},
  "entities": [
    {"id": 1, "name": "Ground", "scale": [50, 1, 50], "components": {"Primitive": {"shape": "Plane"}}},
    {"id": "hero", "name": "Hero", "position": [1, 2, 3], "children": [
      {"name": "Hat", "position": [0, 2, 0], "components": {"Follow": {"target": 1, "distance": 300, "kind": 4}, "Mystery": {"a": [1, 2, {"b": null}]}}}
    ]},
    {"name": "Lamp", "prefab": "@Prefabs/Lamp.prefab", "components": {"Light": {"intensity": 50}}, "remove": ["Sound"], "changes": {"Bulb": {"scale": 2}}}
  ]
})";

} // namespace

NT_TEST(Document, FilesAndVersions) {
    const runtime::ComponentTypes known = types();
    Document scene;
    String error;
    NT_REQUIRE(scene.read(kScene, known, &error));
    NT_EXPECT_EQ(scene.count(), 4u);
    NT_EXPECT(!scene.modified() && !scene.canUndo());
    const NodeId hero = scene.byReference("hero"), hat = scene.children(hero)[0], lamp = scene.children()[2];
    NT_EXPECT(scene.find(hat)->name == "Hat");
    NT_EXPECT_NEAR(scene.worldPlace(hat).translation.y, 4.0f, 1e-6f);
    // Older versions are taken over, and what nobody knows stays
    NT_EXPECT(scene.find(hat)->component("Follow")->json == R"({"target":1,"distance":3,"mode":4})");
    NT_EXPECT(scene.find(hat)->component("Mystery")->json == R"({"a":[1,2,{"b":null}]})");
    NT_EXPECT(scene.find(lamp)->prefab == "Prefabs/Lamp.prefab" && !scene.find(lamp)->placed);

    const String written = scene.write(known);
    Document again;
    NT_REQUIRE(again.read(written, known, &error));
    NT_EXPECT(again.write(known) == written);
    NT_EXPECT(written.view().find("\"Follow\": 2") != StringView::kNotFound && written.view().find("\"remove\": [") != StringView::kNotFound && written.view().find("\"Bulb\"") != StringView::kNotFound);

    NT_EXPECT(!scene.read("{\"entities\": 3}", known, &error) && !scene.read("nonsense", known, &error));
    NT_EXPECT_EQ(scene.count(), 4u); // still there
}

NT_TEST(Document, ChangesAndUndo) {
    const runtime::ComponentTypes known = types();
    Document scene;
    const NodeId a = scene.create("A"), b = scene.create("B"), c = scene.create("C", a, Transform::fromTranslation({1, 0, 0}));
    NT_EXPECT(scene.commit("Create"));
    NT_EXPECT(!scene.commit("Nothing"));
    const String first = scene.write(known);

    scene.edit(a).place.translation = {5, 0, 0};
    NT_EXPECT(scene.commit("Move", 7));
    scene.edit(a).place.translation = {6, 0, 0};
    NT_EXPECT(scene.commit("Move", 7)); // the same movement
    NT_EXPECT_EQ(scene.stepCount(), 2u);
    scene.seal();
    scene.edit(a).place.translation = {7, 0, 0};
    scene.commit("Move", 7);
    NT_EXPECT_EQ(scene.stepCount(), 3u);

    // Moving in the hierarchy keeps the place in the world
    NT_EXPECT(!scene.move(a, c, 0));
    NT_EXPECT(scene.move(c, kNoNode, 0));
    NT_EXPECT_NEAR(scene.find(c)->place.translation.x, 8.0f, 1e-6f);
    NT_EXPECT(scene.children()[0] == c && scene.children()[1] == a && scene.children()[2] == b);
    scene.commit("Hierarchy");
    const String moved = scene.write(known);
    scene.move(c, kNoNode, 3); // to the end
    NT_EXPECT(scene.children()[2] == c);
    scene.cancel();
    NT_EXPECT(scene.write(known) == moved);

    scene.remove(a);
    scene.commit("Delete");
    NT_EXPECT_EQ(scene.count(), 2u);
    scene.undo();
    NT_EXPECT(scene.write(known) == moved);
    while (scene.stepsDone() > 1) scene.undo();
    NT_EXPECT(scene.write(known) == first && scene.redoLabel() == "Move");
    while (scene.canRedo()) scene.redo();
    NT_EXPECT_EQ(scene.count(), 2u);
    NT_EXPECT(scene.uniqueName("B", kNoNode) == "B 2" && scene.uniqueName("New", kNoNode) == "New");

    scene.markSaved();
    NT_EXPECT(!scene.modified());
    scene.undo();
    NT_EXPECT(scene.modified());
    scene.redo();
    NT_EXPECT(!scene.modified());
}

// Any changes in any order: undo leads back through every state, redo forward again.
NT_TEST(Document, UndoIsExact) {
    const runtime::ComponentTypes known = types();
    Pcg32 random(11);
    for (u32 round = 0; round < 20; ++round) {
        Document scene;
        Array<String> states;
        states.push(scene.write(known));
        for (u32 step = 0; step < 40; ++step) {
            for (i32 n = random.nextInt(1, 4); n-- > 0;) {
                Array<NodeId> all;
                scene.all(all);
                const NodeId some = all.empty() ? kNoNode : all[random.nextBelow(all.size())], other = all.empty() || random.nextInt(0, 3) == 0 ? kNoNode : all[random.nextBelow(all.size())];
                switch (random.nextInt(0, 5)) {
                    case 0:
                    case 1: scene.create("N", other); break;
                    case 2: scene.remove(some); break;
                    case 3: if (some) scene.edit(some).name = String::format("%u", random.nextU32()); break;
                    case 4: if (some) scene.edit(some).setComponent("Light", String::format("{\"intensity\":%u}", random.nextBelow(99) + 1)); break;
                    default: if (some) scene.move(some, other, random.nextBelow(6), false); break;
                }
            }
            if (scene.commit("Step")) states.push(scene.write(known));
        }
        NT_REQUIRE(states.size() == scene.stepCount() + 1);
        for (u32 i = states.size() - 1; i-- > 0;) {
            scene.undo();
            NT_EXPECT(scene.write(known) == states[i]);
        }
        for (u32 i = 1; i < states.size(); ++i) {
            scene.redo();
            NT_EXPECT(scene.write(known) == states[i]);
        }
    }
}

NT_TEST(Document, CopiesReferToEachOther) {
    const runtime::ComponentTypes known = types();
    Document scene;
    NT_REQUIRE(scene.read(kScene, known));
    const NodeId hero = scene.byReference("hero"), hat = scene.children(hero)[0];
    scene.edit(hat).setComponent("Follow", R"({"target":"hero"})");
    scene.commit("Follow");
    const NodeId both[] = {hero, hat};
    Array<NodeId> top, added;
    scene.topmost(both, top);
    NT_REQUIRE(top.size() == 1 && top[0] == hero);
    NT_REQUIRE(scene.paste(scene.write(known, top.span()), known, kNoNode, added));
    scene.commit("Paste");
    NT_REQUIRE(added.size() == 1);
    NT_EXPECT(scene.find(added[0])->name == "Hero 2");
    const NodeId hat2 = scene.children(added[0])[0];
    const String reference = scene.find(added[0])->reference;
    NT_EXPECT(!reference.empty() && reference != "hero");
    NT_EXPECT(scene.find(hat2)->component("Follow")->json == String::format("{\"target\":%s}", reference.cStr()));
    scene.undo();
    NT_EXPECT_EQ(scene.count(), 4u);
}

NT_TEST(Document, ComponentValues) {
    const runtime::ComponentTypes known = types();
    Document scene;
    const NodeId a = scene.create("A"), b = scene.create("B");
    scene.commit("Create");
    const auto* follow = known.find("Follow");
    ComponentValue value(*follow, "{\"distance\":3}", scene, nullptr);
    value.as<Follow>().target = ComponentValue::entityOf(a);
    scene.edit(b).setComponent("Follow", value.text());
    scene.commit("Follow");
    NT_EXPECT(scene.find(b)->component("Follow")->json == "{\"target\":1,\"distance\":3}" && scene.find(a)->reference == "1");
    ComponentValue back(*follow, scene.find(b)->component("Follow")->json, scene, nullptr);
    NT_EXPECT(ComponentValue::nodeOf(back.as<Follow>().target) == a);

    // Against a prefab: only what differs from it, also where that is the usual value of the component
    ComponentValue changed(*follow, {}, scene, nullptr, "{\"distance\":9,\"mode\":1}");
    NT_EXPECT_NEAR(changed.as<Follow>().distance, 9.0f, 0.0f);
    NT_EXPECT(changed.text() == "{}");
    changed.as<Follow>().distance = 2.0f;
    NT_EXPECT(changed.text() == "{\"distance\":2}");
}
