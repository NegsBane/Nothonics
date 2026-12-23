#include "Stage.h"

#include <Nothonics/Editor/PlaySession.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::editor;

// Without a GPU: what is played is there, moves, stands still, and leaves nothing behind.
NT_TEST(PlaySession, WithoutPicture) {
    TestFolder folder("NothonicsPlaySessionTests");
    folder.write("Scripts/End.script", "fn update(dt) { if self.position.y < 2 { quit() } }\n");
    PlaySession play;
    PlaySession::Desc desc;
    desc.folder = folder.path;
    desc.engine.audio.device = false;
    desc.view.position = {1, 2, 3};
    desc.scene = R"({"entities": [{"name": "Ball", "position": [0, 5, 0], "components": {"Collider": {"shape": "Sphere"}, "RigidBody": {}}}]})";
    String error;
    NT_REQUIRE(play.start(desc, &error));
    const auto height = [&] {
        f32 y = -1.0f;
        play.engine().world().query(ecs::QueryDesc().read<runtime::EntityName>().read<ecs::LocalTransform>()).each<const runtime::EntityName, const ecs::LocalTransform>([&](Entity, const runtime::EntityName& name, const ecs::LocalTransform& at) {
            if (name.name.view() == "Ball") y = at.value.translation.y;
        });
        return y;
    };
    for (u32 i = 0; i < 300 && height() < 0.0f; ++i) play.update(1.0 / 60.0, 1.0f), platform::sleepSeconds(0.001);
    for (u32 i = 0; i < 25; ++i) play.update(1.0 / 60.0, 1.0f);
    const f32 fallen = height();
    NT_EXPECT(fallen > 0.0f && fallen < 5.0f);

    // The scene has no camera: there is one where the editor looked from
    u32 cameras = 0;
    play.engine().world().query(ecs::QueryDesc().read<runtime::CameraView>().read<ecs::LocalTransform>()).each<const runtime::CameraView, const ecs::LocalTransform>([&](Entity, const runtime::CameraView&, const ecs::LocalTransform& at) {
        ++cameras;
        NT_EXPECT(at.value.translation == (Vec3{1, 2, 3}));
    });
    NT_EXPECT_EQ(cameras, 1u);

    play.setPaused(true);
    for (u32 i = 0; i < 5; ++i) play.update(1.0 / 60.0, 1.0f);
    NT_EXPECT_NEAR(height(), fallen, 0.0f);
    play.step();
    for (u32 i = 0; i < 5; ++i) play.update(1.0 / 60.0, 1.0f);
    NT_EXPECT(height() < fallen && height() > fallen - 0.5f);

    // A game that ends itself, and one's own camera
    desc.scene = R"({"entities": [{"name": "Eye", "components": {"Camera": {}}}, {"name": "Ball", "position": [0, 3, 0], "components": {"Collider": {"shape": "Sphere"}, "RigidBody": {}, "Script": {"script": "@Scripts/End.script"}}}]})";
    NT_REQUIRE(play.start(desc, &error));
    u32 most = 0;
    for (u32 i = 0; i < 2000 && play.running(); ++i) {
        u32 now = 0;
        play.engine().world().query(ecs::QueryDesc().read<runtime::CameraView>()).each<const runtime::CameraView>([&](Entity, const runtime::CameraView&) { ++now; });
        most = max(most, now);
        play.update(1.0 / 60.0, 1.0f);
        platform::sleepSeconds(0.001);
    }
    NT_EXPECT(!play.running());
    NT_EXPECT_EQ(most, 1u);
}
