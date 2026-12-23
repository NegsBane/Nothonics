// Scenes, prefabs and the components with assets, without a GPU.

#include <Nothonics/Animation/AnimationFile.h>
#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Runtime/SceneFile.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;

namespace {

Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

struct Door {
    f32 angle = 0.0f;
    i32 locks = 1;
    String key = "none";
    Entity frame;
    Array<Vec2> marks;
    bool open = false;
};
void describe(Fields& f, Door& d) {
    f.renamed("degrees", "angle");
    f("angle", d.angle);
    if (f.reading() && f.version() < 2) d.angle *= kDegreesToRadians;
    f("locks", d.locks);
    f("key", d.key);
    f("frame", d.frame);
    f("marks", d.marks);
    f.group("state", [&](Fields& in) { in("open", d.open); });
}
struct Hitpoints {
    f32 points = 100.0f;
    Vec3 weakSpot{};
    Entity healer;
};
struct Marked {};
} // namespace

NT_REFLECT_STRUCT_BEGIN(Hitpoints)
    NT_REFLECT_FIELD(points)
    NT_REFLECT_FIELD(weakSpot)
    NT_REFLECT_FIELD(healer)
NT_REFLECT_STRUCT_END()

namespace {
void describeMarked(Fields&, Marked&) {}

ComponentTypes gameTypes() {
    ComponentTypes types;
    addEngineComponents(types);
    types.add<Door>("Door", &describe, 2);
    types.rename("Gate", "Door");
    types.add<Hitpoints>("Hitpoints");
    types.add<Marked>("Marked", &describeMarked);
    return types;
}

bool noFiles(StringView, Array<u8>&) { return false; }

const Door* doorOf(const ecs::World& world, Entity root, StringView name) {
    const Entity e = findByName(world, root, name);
    return e.isNull() ? nullptr : world.get<Door>(e);
}

} // namespace

NT_TEST(Scenes, EntitiesAndComponents) {
    const ComponentTypes types = gameTypes();
    SceneData scene;
    String error;
    Array<String> warnings;
    const char* const text = R"({"entities": [
        {"name": "House", "position": [1, 2, 3], "rotation": [0, 90, 0], "scale": 2, "children": [
            {"name": "Front", "id": "front", "position": [1, 0, 0],
             "components": {"Door": {"angle": 0.5, "key": "gold", "frame": 7, "marks": [[1, 2], [3, 4]], "state": {"open": true}}, "Marked": {}}}]},
        {"id": 7, "name": "Frame", "components": {"Hitpoints": {"points": 5, "weakSpot": [0, 1, 0], "healer": "front"},
             "RigidBody": {"type": "Kinematic", "mass": 3}, "Collider": {"shape": "Box", "halfExtents": [1, 2, 3], "filter": {"layers": 4}}}}
    ]})";
    if (!NT_EXPECT(scene.read(bytesOf(text), types, &noFiles, nullptr, &error, &warnings))) NT_LOG_ERROR("RuntimeTests", "%s", error.cStr());
    for (const String& w : warnings) NT_LOG_ERROR("RuntimeTests", "%s", w.cStr());
    NT_EXPECT(warnings.empty() && scene.entityCount() == 3);

    ecs::World world;
    Array<Entity> made;
    const Entity first = scene.spawn(world, Transform::fromTranslation({10, 0, 0}), &made), second = scene.spawn(world);
    NT_EXPECT(made.size() == 4 && made[0] == first && world.entityCount() == 8); // two at the top: one above them
    const Entity frame = findByName(world, first, "Frame"), front = findByName(world, first, "Front");
    const Door* door = world.get<Door>(front);
    NT_REQUIRE(door && world.get<Hitpoints>(frame));
    NT_EXPECT(door->angle == 0.5f && door->locks == 1 && door->key == "gold" && door->open && door->marks.size() == 2 && door->marks[1].y == 4.0f && world.has<Marked>(front));
    NT_EXPECT(door->frame == frame && world.get<Hitpoints>(frame)->healer == front && doorOf(world, second, "Front")->frame == findByName(world, second, "Frame"));
    NT_EXPECT(world.get<RigidBody>(frame)->type == physics::BodyType::Kinematic && world.get<RigidBody>(frame)->mass == 3.0f && world.get<Collider>(frame)->filter.layers == 4 &&
              world.get<Collider>(frame)->shape.box.halfExtents.z == 3.0f);
    ecs::propagateTransforms(world);
    const Vec3 at = world.get<WorldTransform>(front)->matrix.translation(); // 90 degrees about y: x becomes -z
    NT_EXPECT(length(at - Vec3{11, 2, 1}) < 1e-4f);

    // Written and read again it is the same.
    const Entity roots[] = {findByName(world, first, "House"), frame};
    const String written = writeScene(world, roots, types, &warnings);
    NT_EXPECT(warnings.empty() && !written.view().contains("locks") && written.view().contains("\"Door\": 2"));
    SceneData again;
    NT_REQUIRE(again.read(bytesOf(written.view()), types, &noFiles, nullptr, &error, &warnings));
    NT_EXPECT(warnings.empty() && again.entityCount() == 3);
    ecs::World other;
    const Entity copy = again.spawn(other);
    const Entity copies[] = {findByName(other, copy, "House"), findByName(other, copy, "Frame")};
    NT_EXPECT(writeScene(other, copies, types) == written);
    NT_EXPECT(doorOf(other, copy, "Front")->frame == copies[1] && other.get<Collider>(copies[1])->shape.box.halfExtents.y == 2.0f);

    test::fuzz(bytesOf(text), [&](Span<const u8> damaged) {
        SceneData s;
        ecs::World w;
        if (s.read(damaged, types, &noFiles, nullptr)) s.spawn(w);
    });
}

NT_TEST(Scenes, OlderFiles) {
    const ComponentTypes types = gameTypes();
    ecs::World world;
    String error;
    Array<String> warnings;
    SceneData scene;
    // The component had another name, the member too, and its values were degrees.
    NT_REQUIRE(scene.read(bytesOf(R"({"versions": {"Gate": 1}, "entities": [{"name": "Old", "components": {"Gate": {"degrees": 180}}}]})"), types, &noFiles, nullptr, &error, &warnings));
    NT_EXPECT(warnings.empty() && abs(doorOf(world, scene.spawn(world), "Old")->angle - kPi) < 1e-5f);
    NT_REQUIRE(scene.read(bytesOf(R"({"entities": [{"name": "New", "components": {"Gate": {"angle": 2}}}]})"), types, &noFiles, nullptr, &error, &warnings));
    NT_EXPECT(doorOf(world, scene.spawn(world), "New")->angle == 2.0f);

    // What is not known is left out and said.
    const char* const odd = R"({"entities": [{"name": "Odd", "colour": 1, "components": {"Wings": {}, "Door": {"angel": 1, "key": 5, "frame": 9, "_note": "x"}}}]})";
    NT_REQUIRE(scene.read(bytesOf(odd), types, &noFiles, nullptr, &error, &warnings));
    NT_EXPECT(warnings.size() == 5 && doorOf(world, scene.spawn(world), "Odd")->key == "none");
    NT_REQUIRE(scene.read(bytesOf(R"({"versions": {"Door": 3}, "entities": [{"components": {"Door": {}}}]})"), types, &noFiles, nullptr, &error, &warnings));
    NT_EXPECT(warnings.size() == 6);

    const char* const wrong[] = {R"({"entities": 5})", R"({"entities": [5]})", R"({"entities": [{"id": 1}, {"id": 1}]})", R"({"entities": [{"prefab": "Lamp"}]})", R"({"entities": [{"prefab": "@Lamp.prefab"}]})"};
    for (const char* bad : wrong) {
        error.clear();
        NT_EXPECT(!scene.read(bytesOf(bad), types, &noFiles, nullptr, &error) && !error.empty() && scene.entityCount() == 0);
    }
}

NT_TEST(Scenes, Prefabs) {
    const ComponentTypes types = gameTypes();
    const auto load = [](StringView path, Array<u8>& out) {
        StringView text;
        if (path == "@Hinge.prefab") text = R"({"entities": [{"name": "Hinge", "components": {"Door": {"key": "iron", "locks": 3}}}]})";
        if (path == "@Wing.prefab") {
            text = R"({"entities": [{"id": 1, "name": "Wing", "position": [0, 1, 0], "components": {"Door": {"frame": "h"}}, "children": [
                {"id": "h", "name": "Upper", "prefab": "@Hinge.prefab", "components": {"Door": {"locks": 4}}}, {"name": "Lower", "prefab": "@Hinge.prefab"}]}]})";
        }
        if (path == "@Pair.prefab") text = R"({"entities": [{"name": "Left"}, {"name": "Right"}]})";
        if (path == "@Loop.prefab") text = R"({"entities": [{"children": [{"prefab": "@Loop.prefab"}]}]})";
        out.resize(static_cast<u32>(text.size()));
        if (!text.empty()) __builtin_memcpy(out.data(), text.data(), text.size());
        return !text.empty();
    };
    SceneData scene;
    String error;
    Array<String> warnings;
    const char* const text = R"({"entities": [
        {"id": 1, "name": "Main", "prefab": "@Wing.prefab", "rotation": [0, 180, 0], "remove": ["Marked"], "components": {"Marked": {}},
         "changes": {"Lower": {"position": [0, -1, 0], "components": {"Door": {"key": "silver"}, "Hitpoints": {}}}, "Upper": {"remove": ["Door"]}, "Middle": {}}},
        {"name": "Second", "prefab": "@Wing.prefab"},
        {"name": "Both", "prefab": "@Pair.prefab", "components": {"Door": {"frame": "1/Lower"}}}]})";
    if (!NT_EXPECT(scene.read(bytesOf(text), types, load, nullptr, &error, &warnings))) NT_LOG_ERROR("RuntimeTests", "%s", error.cStr());
    NT_EXPECT(scene.entityCount() == 9 && warnings.size() == 1); // "Middle"
    ecs::World world;
    const Entity root = scene.spawn(world), main = findByName(world, root, "Main"), second = findByName(world, root, "Second"), both = findByName(world, root, "Both");
    NT_REQUIRE(!main.isNull() && !second.isNull() && !both.isNull());
    const Entity lower = findByName(world, main, "Lower"), upper = findByName(world, main, "Upper");
    NT_EXPECT(world.get<LocalTransform>(main)->value.translation.y == 1.0f && abs(abs(world.get<LocalTransform>(main)->value.rotation.y) - 1.0f) < 1e-5f && world.has<Marked>(main));
    NT_EXPECT(world.get<Door>(lower)->key == "silver" && world.get<Door>(lower)->locks == 3 && world.has<Hitpoints>(lower) && !world.has<Door>(upper) && world.get<Door>(main)->frame == upper);
    NT_EXPECT(doorOf(world, second, "Upper")->locks == 4 && doorOf(world, second, "Upper")->key == "iron" && world.get<Door>(second)->frame == findByName(world, second, "Upper"));
    NT_EXPECT(ecs::childrenOf(world, both).size() == 2 && world.get<Door>(both)->frame == lower);

    NT_EXPECT(!scene.read(bytesOf(R"({"entities": [{"prefab": "@Loop.prefab"}]})"), types, load, nullptr, &error) && error.view().contains("contains itself"));
}

#if !defined(__wasm__)
namespace {

struct Folder {
    String path;
    Folder() {
        String base;
        platform::knownFolderPath(platform::KnownFolder::Temp, base);
        path = platform::pathJoin(base, "NothonicsSceneTests");
        platform::createDirectory(path.cStr(), false);
    }
    void write(StringView name, Span<const u8> data) {
        const String file = platform::pathJoin(path, name);
        platform::createDirectory(String(platform::pathParent(file)).cStr(), true);
        platform::writeFile(file.cStr(), data.data(), data.size());
    }
    void write(StringView name, StringView text) { write(name, bytesOf(text)); }
};

} // namespace

// Everything from files, as in a game, and changed while it runs.
NT_TEST(Scenes, AssetsInTheWorld) {
    Folder folder;
    geometry::ModelData crate;
    crate.meshes.push(geometry::makeCube(Vec3{2.0f}).toMesh());
    geometry::NodeInfo& node = crate.nodes.emplace();
    node.name = "Lid";
    node.mesh = 0;
    crate.roots.push(0);
    geometry::AnimationInfo& animation = crate.animations.emplace();
    animation.name = "Open";
    geometry::AnimationChannel& channel = animation.channels.emplace();
    channel.node = 0;
    channel.path = geometry::AnimationChannel::Path::Translation;
    channel.times.pushAll(0.0f, 1.0f);
    channel.values.pushAll(0.0f, 0.0f, 0.0f, 0.0f, 3.0f, 0.0f);
    Array<u8> model;
    geometry::encodeModel(crate, model);
    folder.write("Crate.glb", model.span());
    folder.write("Crate.collider", R"({"shape": "hull", "model": "@Crate.glb"})");
    folder.write("Crate.skeleton", R"({"model": "@Crate.glb"})");
    folder.write("Open.clip", R"({"model": "@Crate.glb", "animation": "Open", "loops": false})");
    folder.write("Red.material", R"({"baseColor": [1, 0, 0], "roughness": 0.25})");
    folder.write("Flat.navmesh", R"({"model": "@Crate.glb"})");
    asset::Image dot;
    dot.width = dot.height = 2;
    dot.channels = 4;
    dot.pixels.resize(16);
    for (u8& b : dot.pixels) b = 255;
    Array<u8> picture;
    asset::encodePng(dot, picture);
    Array<u8> heights;
    heights.resize(17 * 17 * 4);
    for (u8& b : heights) b = 0;
    folder.write("Flat.r32", heights.span());
    folder.write("Flat.terrain", R"({"heights": "@Flat.r32", "spacing": 4})");
    folder.write("Crate.prefab", R"({"entities": [{"name": "Crate", "components": {"Model": {"model": "@Crate.glb", "materials": ["@Red.material"]},
        "ColliderAsset": {"collider": "@Crate.collider"}, "RigidBody": {"mass": 2}}}]})");
    folder.write("Dot.png", picture.span());
    folder.write("Puff.effect", R"({"loops": true, "emitters": [{"rate": 5, "texture": "@Dot.png"}]})");
    folder.write("Display.ui", R"({"images": {"dot": "@Dot.png", "hard": {"image": "@Dot.png", "pixelArt": true}},
        "root": {"children": [{"id": "text", "text": "Hello"}, {"id": "dot", "image": "dot"}, {"image": "hard"}]}})");
    folder.write("Level.scene", R"({"entities": [
        {"name": "Land", "components": {"Terrain": {"terrain": "@Flat.terrain"}}},
        {"name": "Falling", "prefab": "@Crate.prefab", "position": [0, 3, 0]},
        {"name": "Mover", "position": [20, 0, 0], "components": {"Animation": {"skeleton": "@Crate.skeleton", "clip": "@Open.clip"}}},
        {"name": "Hook", "position": [10, 8, 0], "components": {"Collider": {"shape": "Sphere", "radius": 0.25}}, "id": "hook"},
        {"name": "Weight", "position": [10, 6, 0], "components": {"Collider": {"shape": "Sphere", "radius": 0.25}, "RigidBody": {}}, "id": "weight"},
        {"name": "Way", "position": [30, -1, 0], "components": {"NavMesh": {"mesh": "@Flat.navmesh"}}},
        {"name": "Cat", "position": [29.5, 0, 0], "components": {"NavAgent": {"speed": 1, "radius": 0.2, "follow": "bowl"}}},
        {"name": "Bowl", "position": [30.5, 0, 0], "id": "bowl"},
        {"name": "Smoke", "components": {"Effect": {"effect": "@Puff.effect"}}},
        {"name": "Display", "components": {"Layout": {"layout": "@Display.ui", "order": 3}}},
        {"name": "Sign", "components": {"Panel": {"size": [1, 1]}, "Layout": {"layout": "@Display.ui"}}},
        {"name": "Rope", "position": [10, 8, 0], "components": {"Joint": {"type": "Distance", "a": "hook", "b": "weight", "maxDistance": 3}}}]})");

    EngineDesc desc;
    desc.assets.hotReload = true;
    desc.audio.device = false;
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr, desc)));
    engine.assets().mountDirectory(folder.path);
    ecs::World& world = engine.world();
    const auto handle = engine.assets().load<SceneData>("Level.scene");
    const auto paths = engine.assets().load<navigation::NavMesh>("Flat.navmesh");
    const auto red = engine.assets().load<RenderMaterial>("Red.material");
    const Entity level = world.create(LocalTransform{}, SceneAsset{handle});
    NT_REQUIRE(engine.assets().finishLoading());
    NT_REQUIRE(handle.ready() && paths.ready() && red.ready());
    NT_EXPECT(red.get()->desc.roughness == 0.25f && red.get()->desc.baseColor.g == 0.0f && paths.get()->polygons().size() == 2);
    for (u32 i = 0; i < 180; ++i) engine.update(1.0 / 60.0);
    const auto find = [&](const char* name) { return findByName(world, engine.sceneRootOf(level), name); };
    NT_REQUIRE(!find("Falling").isNull() && !engine.modelRootOf(find("Falling")).isNull());
    NT_EXPECT(abs(world.get<LocalTransform>(find("Falling"))->value.translation.y - 1.0f) < 0.05f); // it lies on the terrain
    NT_EXPECT(abs(world.get<LocalTransform>(find("Weight"))->value.translation.y - 5.0f) < 0.1f);   // hangs on the rope
    NT_REQUIRE(engine.poseOf(find("Mover")));
    NT_EXPECT(abs(engine.poseOf(find("Mover"))->joints[0].translation.y - 3.0f) < 0.01f);
    const Entity kept = find("Weight");
    NT_EXPECT(world.get<NavAgent>(find("Cat"))->state == navigation::AgentState::Arrived && abs(world.get<LocalTransform>(find("Cat"))->value.translation.x - 30.5f) < 0.2f);
    ui::View* const display = engine.layoutOf(find("Display"));
    NT_REQUIRE(display && world.has<UiScreen>(find("Display")) && !world.has<UiScreen>(find("Sign")));
    NT_EXPECT(display->text(display->find("text")) == "Hello" && world.get<UiScreen>(find("Display"))->order == 3 && world.get<UiPanel>(find("Sign"))->view == engine.layoutOf(find("Sign")));
    // The game's changes stay when the component changes, and not when the file does.
    display->setText(display->find("text"), "Bye");
    world.getMut<UiLayoutAsset>(find("Display"))->order = 4;
    engine.update(1.0 / 60.0);
    NT_EXPECT(display->text(display->find("text")) == "Bye" && world.get<UiScreen>(find("Display"))->order == 4);
    folder.write("Display.ui", R"({"root": {"children": [{"id": "text", "text": "Again"}]}})");
    engine.assets().reload("Display.ui");
    NT_REQUIRE(engine.assets().finishLoading());
    engine.update(1.0 / 60.0);
    NT_EXPECT(engine.layoutOf(find("Display")) == display && display->text(display->find("text")) == "Again");
    folder.write("Display.ui", R"({"root": {"children": [{"fill": 5}]}})");
    engine.assets().reload("Display.ui");
    engine.assets().finishLoading();
    engine.update(1.0 / 60.0);
    NT_EXPECT(display->text(display->find("text")) == "Again");

    // Effects play, and follow when their file changes.
    const EffectPlayer* smoke = world.get<EffectPlayer>(find("Smoke"));
    NT_REQUIRE(smoke && smoke->effect && smoke->playing);
    NT_EXPECT(smoke->effect->loops && smoke->effect->emitters.size() == 1 && smoke->effect->emitters[0].rate == 5.0f);
    folder.write("Puff.effect", R"({"emitters": [{"rate": 9}, {}]})");
    engine.assets().reload("Puff.effect");
    NT_REQUIRE(engine.assets().finishLoading());
    engine.update(1.0 / 60.0);
    smoke = world.get<EffectPlayer>(find("Smoke"));
    NT_EXPECT(smoke && !smoke->effect->loops && smoke->effect->emitters.size() == 2 && smoke->effect->emitters[0].rate == 9.0f);
    world.getMut<EffectAsset>(find("Smoke"))->playing = false;
    engine.update(1.0 / 60.0);
    NT_EXPECT(!world.get<EffectPlayer>(find("Smoke"))->playing);

    // Saving leaves out what assets have made.
    const Entity roots[] = {level};
    NT_EXPECT(!writeScene(world, roots, engine.components()).view().contains("Falling"));
    const Entity inside[] = {find("Falling")};
    const String saved = writeScene(world, inside, engine.components());
    NT_EXPECT(!saved.view().contains("Lid") && saved.view().contains("@Red.material") && saved.view().contains("@Crate.collider"));

    // A smaller collider: the crate sinks. The scene is not made anew for it.
    folder.write("Crate.collider", R"({"shape": "hull", "model": "@Crate.glb", "scale": 0.5})");
    engine.assets().reload("Crate.collider");
    NT_REQUIRE(engine.assets().finishLoading());
    for (u32 i = 0; i < 120; ++i) engine.update(1.0 / 60.0);
    NT_EXPECT(find("Weight") == kept && abs(world.get<LocalTransform>(find("Falling"))->value.translation.y - 0.5f) < 0.05f);
    // A changed prefab: the scene is.
    folder.write("Crate.prefab", R"({"entities": [{"name": "Crate", "components": {"Hitpoints": {}}}]})");
    engine.assets().reload("Crate.prefab");
    engine.assets().reload("Level.scene");
    NT_REQUIRE(engine.assets().finishLoading());
    engine.update(1.0 / 60.0);
    NT_EXPECT(!world.alive(kept) && !find("Falling").isNull() && !world.has<ModelAsset>(find("Falling")));
    world.remove<SceneAsset>(level);
    engine.update(1.0 / 60.0);
    NT_EXPECT_EQ(world.entityCount(), 1u);
    engine.shutdown();
    platform::deleteDirectory(folder.path.cStr(), true);
}
#endif
