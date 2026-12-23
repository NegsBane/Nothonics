#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Gameplay/FixedTimestep.h>
#include <Nothonics/Gameplay/GameStates.h>
#include <Nothonics/Gameplay/Localization.h>
#include <Nothonics/Gameplay/Options.h>
#include <Nothonics/Gameplay/SaveGames.h>
#include <Nothonics/Gameplay/Timers.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::gameplay;

NT_TEST(FixedTimestep, AccumulatesPartialFrames) {
    FixedTimestep timestep(0.01);
    NT_EXPECT_EQ(timestep.advance(0.004), 0u);
    NT_EXPECT_NEAR(timestep.alpha(), 0.4, 1e-9);
    NT_EXPECT_EQ(timestep.advance(0.007), 1u);
    NT_EXPECT_NEAR(timestep.alpha(), 0.1, 1e-9);
}

NT_TEST(FixedTimestep, SimulatedTimeTracksRealTime) {
    FixedTimestep timestep(1.0 / 240.0);
    u32 steps = 0;
    for (int frame = 0; frame < 600; ++frame) {
        steps += timestep.advance(1.0 / 60.0); // 10 seconds at 60 fps
    }
    NT_EXPECT_NEAR(steps * timestep.stepSeconds() + timestep.alpha() * timestep.stepSeconds(), 10.0, 1e-9);
}

NT_TEST(FixedTimestep, DropsBacklogAfterStall) {
    FixedTimestep timestep(0.01, 5);
    NT_EXPECT_EQ(timestep.advance(1.0), 5u);
    NT_EXPECT_NEAR(timestep.alpha(), 0.0, 1e-12);
}

NT_TEST(Timers, RunInOrder) {
    Timers timers;
    String diary;
    timers.after(2.0, [&] { diary += "b"; });
    timers.after(1.0, [&] {
        diary += "a";
        // Begun at 1, though the frame goes on until 5.
        timers.after(1.5, [&] { diary += "c"; });
        timers.after(0.0, [&] { diary += "z"; }); // in the next update
    });
    const TimerId tick = timers.every(2.0, [&] { diary += "t"; }, 3);
    timers.update(5.0);
    NT_EXPECT(diary == "abtct" && timers.now() == 5.0 && timers.active(tick) && timers.remaining(tick) == 1.0);
    timers.update(0.0);
    NT_EXPECT(diary == "abtctz");
    timers.update(5.0);
    NT_EXPECT(diary == "abtctzt" && !timers.active(tick) && timers.count() == 0);
}

NT_TEST(Timers, ChangeEachOther) {
    Timers timers;
    u32 frames = 0, ticks = 0;
    const TimerId each = timers.every(0.0, [&] { ++frames; });
    TimerId self;
    self = timers.every(1.0, [&] {
        if (++ticks == 3) timers.cancel(self);
    });
    for (u32 i = 0; i < 10; ++i) timers.update(0.5);
    NT_EXPECT(frames == 10 && ticks == 3 && timers.count() == 1);
    timers.setPaused(each, true);
    timers.update(1.0);
    NT_EXPECT(frames == 10 && timers.paused(each));
    timers.setPaused(each, false);
    timers.update(1.0);
    NT_EXPECT(frames == 11);
    // What is left stays while it is paused.
    bool rang = false;
    const TimerId late = timers.after(3.0, [&] { rang = true; });
    timers.update(1.0);
    timers.setPaused(late, true);
    timers.update(10.0);
    NT_EXPECT(!rang && timers.remaining(late) == 2.0);
    timers.setPaused(late, false);
    timers.update(1.5);
    NT_EXPECT(!rang);
    timers.update(0.6);
    NT_EXPECT(rang);
    timers.clear();
    timers.update(1.0);
    NT_EXPECT(timers.count() == 0);
}

namespace {

struct Page : GameState {
    Page(String& diary, const char* name, bool below = false) : m_diary(diary), m_name(name), m_below(below) {}
    void onEnter() override { write("+"); }
    void onLeave() override { write("-"); }
    void onCover() override { write("v"); }
    void onUncover() override { write("^"); }
    void onUpdate(f64) override {
        write("");
        if (next) states().push(move(next));
        if (leaves) states().pop();
    }
    bool updatesBelow() const override { return m_below; }
    void write(const char* what) {
        if (!m_diary.empty()) m_diary += " ";
        m_diary += what;
        m_diary += m_name;
    }
    GameStatePtr next;
    bool leaves = false;

private:
    String& m_diary;
    const char* m_name;
    bool m_below;
};

} // namespace

NT_TEST(GameStates, LieOnTopOfEachOther) {
    String diary;
    const auto wrote = [&](const char* text) {
        const bool same = diary == text;
        if (!same) NT_LOG_ERROR("GameplayTests", "wrote: %s", diary.cStr());
        diary.clear();
        return same;
    };
    {
        GameStates states;
        states.push(makeUnique<Page>(diary, "title"));
        states.update(0.1);
        NT_EXPECT(wrote("+title title") && states.count() == 1 && states.top()->onTop());
        states.change(makeUnique<Page>(diary, "game"));
        states.update(0.1);
        NT_EXPECT(wrote("-title +game game"));
        static_cast<Page*>(states.top())->next = makeUnique<Page>(diary, "pause");
        states.update(0.1); // it covers itself after its update
        NT_EXPECT(wrote("game vgame +pause"));
        states.update(0.1);
        NT_EXPECT(wrote("pause"));
        states.push(makeUnique<Page>(diary, "hint", true));
        states.update(0.1);
        NT_EXPECT(wrote("vpause +hint pause hint"));
        states.pop();
        states.update(0.1);
        NT_EXPECT(wrote("-hint ^pause pause"));
        static_cast<Page*>(states.top())->leaves = true;
        states.update(0.1);
        NT_EXPECT(wrote("pause -pause ^game") && states.count() == 1);
        states.push(makeUnique<Page>(diary, "pause"));
        states.reset(makeUnique<Page>(diary, "title"));
        states.update(0.1);
        NT_EXPECT(wrote("vgame +pause -pause -game +title title"));
    }
    NT_EXPECT(wrote("-title"));
}

NT_TEST(Cameras, LookAndFollow) {
    CameraAngles angles;
    angles.lookAlong({-1, 1, 0});
    NT_EXPECT(abs(angles.yaw - kHalfPi) < 1e-5f && abs(angles.pitch - kPi * 0.25f) < 1e-5f);
    NT_EXPECT(length(angles.rotation().rotate({0, 0, -1}) - normalize(Vec3{-1, 1, 0})) < 1e-5f);

    // The same at any frame rate.
    SmoothVec3 slow, fast;
    for (u32 i = 0; i < 10; ++i) slow.update({1, 0, 0}, 0.5f, 0.05f);
    for (u32 i = 0; i < 100; ++i) fast.update({1, 0, 0}, 0.5f, 0.005f);
    NT_EXPECT(abs(slow.value.x - fast.value.x) < 1e-3f && slow.value.x > 0.8f && slow.value.x < 1.0f);

    FreeCamera free;
    free.place({0, 0, 5}, {0, 0, 0});
    for (u32 i = 0; i < 60; ++i) free.update(1.0f / 60.0f, {0, 0, -1});
    NT_EXPECT(free.position.z < 1.0f && free.position.z > 0.0f && abs(free.position.x) < 1e-4f);
    // Along the ground, and into a corner between the ground and a wall, without getting stuck or going through
    const auto touches = [](Vec3 from, Vec3 to, f32 radius) {
        CameraHit hit;
        const auto plane = [&](Vec3 normal, f32 at) {
            const f32 a = dot(from, normal) - at - radius, b = dot(to, normal) - at - radius;
            if (b < 0.0f && b < a && max(a, 0.0f) / (a - b) < hit.part) hit = {max(a, 0.0f) / (a - b), normal};
        };
        plane({0, 1, 0}, 0.0f);
        plane({-1, 0, 0}, -4.0f); // x below 4
        return hit;
    };
    free.place({0, 1, 0}, {1, 0.5f, 0});
    for (u32 i = 0; i < 60; ++i) free.update(1.0f / 60.0f, {0, 0, -1}, touches);
    NT_EXPECT(free.position.y > free.radius && free.position.y < free.radius + 0.02f && free.position.x > 3.0f);
    for (u32 i = 0; i < 60; ++i) free.update(1.0f / 60.0f, {0.5f, 0, -1}, touches);
    NT_EXPECT(free.position.x < 4.0f - free.radius && free.position.y > free.radius && free.position.z > 1.0f);

    OrbitCamera orbit;
    orbit.frame({{-1, -1, -1}, {1, 1, 1}}, 1.0f, 1.5f);
    orbit.jump();
    NT_EXPECT(abs(length(orbit.pose().position) - orbit.distance) < 1e-3f && length(orbit.pose().forward() + normalize(orbit.pose().position)) < 1e-4f && orbit.distance > 3.0f);
    const Vec3 before = orbit.target;
    orbit.pan({0.1f, 0}, 1.0f);
    NT_EXPECT(orbit.target.x < before.x && abs(orbit.target.y) < 1e-5f);
    orbit.jump();
    orbit.update(0.1f, [](Vec3, Vec3, f32) { return 0.5f; });
    NT_EXPECT_NEAR(length(orbit.pose().position - orbit.target), orbit.distance * 0.5f, 1e-3f);
}

NT_TEST(Cameras, BehindACharacter) {
    FollowCamera camera;
    camera.shoulder = {};
    camera.jump({0, 0, 0});
    NT_EXPECT(abs(length(camera.pose().position - Vec3(0, 1.6f, 0)) - 4.0f) < 1e-4f && camera.pose().position.z > 3.0f);
    // A wall 2 m behind the character: at once in front of it, and slowly back when it is gone.
    bool wall = true;
    const auto blocked = [&](Vec3 from, Vec3 to, f32 radius) {
        if (!wall || to.z <= 2.0f - radius || to.z == from.z) return 1.0f;
        return (2.0f - radius - from.z) / (to.z - from.z);
    };
    camera.update(0.02f, {0, 0, 0}, blocked);
    NT_EXPECT(camera.pose().position.z <= 1.8001f && camera.pose().position.z > 1.7f);
    wall = false;
    camera.update(0.02f, {0, 0, 0}, blocked);
    NT_EXPECT(camera.pose().position.z < 2.1f);
    for (u32 i = 0; i < 50; ++i) camera.update(0.02f, {0, 0, 0}, blocked);
    NT_EXPECT(camera.pose().position.z > 3.8f);
    // It turns behind one that walks to the side.
    camera.alignAfter = 0.5f;
    Vec3 walker{};
    for (u32 i = 0; i < 300; ++i) walker.x += 0.05f, camera.update(0.02f, walker, blocked);
    NT_EXPECT(camera.ahead().x > 0.95f && camera.pose().position.x < walker.x - 3.0f);

    FirstPersonCamera eyes;
    eyes.update(0.02f, {0, 0, 0});
    eyes.update(0.02f, {0, 0.3f, 0}); // a step
    NT_EXPECT(eyes.pose().position.y > 1.7f && eyes.pose().position.y < 1.95f);
    for (u32 i = 0; i < 20; ++i) eyes.update(0.02f, {0, 0.3f, 0});
    NT_EXPECT(abs(eyes.pose().position.y - 2.0f) < 0.01f);
    eyes.kick({0, 0.1f});
    eyes.update(0.001f, {0, 0.3f, 0});
    NT_EXPECT(eyes.pose().forward().y > 0.09f && eyes.angles.pitch == 0.0f);

    FollowCamera2D flat;
    flat.lowest = {0, 0};
    flat.highest = {100, 20};
    flat.jump({2, 10}, {16, 9});
    NT_EXPECT(flat.position() == Vec2(8, 10)); // at the edge of the level
    flat.jump({50, 10}, {16, 9});
    for (u32 i = 0; i < 100; ++i) flat.update(0.02f, {50.9f, 10}, {16, 9});
    NT_EXPECT(flat.position() == Vec2(50, 10));
    for (u32 i = 0; i < 100; ++i) flat.update(0.02f, {53, 10}, {16, 9});
    NT_EXPECT(abs(flat.position().x - 52.0f) < 0.01f);
    // It sees ahead of one that runs, and stays there when that one stops, starts again, or takes a step back.
    flat.lookAhead = {0.4f, 0};
    flat.jump({20, 10}, {16, 9});
    Vec2 runner{20, 10};
    const auto run = [&](f32 speed, u32 times) {
        f32 back = 0.0f;
        for (u32 i = 0; i < times; ++i) {
            const f32 before = flat.position().x;
            runner.x += speed * 0.02f;
            flat.update(0.02f, runner, {16, 9});
            back = max(back, before - flat.position().x);
        }
        return back;
    };
    run(8.0f, 150);
    NT_EXPECT(flat.position().x > runner.x + 0.8f);
    NT_EXPECT(run(3.0f, 5) < 1e-3f);
    NT_EXPECT(run(0.0f, 100) < 1e-3f);
    const f32 stood = flat.position().x;
    NT_EXPECT(run(-8.0f, 6) == 0.0f && run(8.0f, 6) < 1e-3f && abs(flat.position().x - stood) < 0.01f);
    run(-8.0f, 200);
    NT_EXPECT(flat.position().x < runner.x - 0.8f);

    CameraShake shake;
    shake.add(1.0f, {0, 0, 0}, {5, 0, 0}, 10.0f);
    NT_EXPECT(shake.strength() == 0.5f);
    f32 most = 0.0f;
    for (u32 i = 0; i < 60; ++i) shake.update(0.01f), most = max(most, length(shake.apply({}).position));
    NT_EXPECT(most > 0.005f && most < 0.1f && shake.strength() == 0.0f && shake.apply({}).position == Vec3{});
    CameraBlend blend;
    blend.start({{0, 0, 0}, {}}, 1.0f, Ease::Linear);
    NT_EXPECT(blend.update(0.5f, {{10, 0, 0}, {}}).position.x == 5.0f && blend.update(0.6f, {{10, 0, 0}, {}}).position.x == 10.0f && !blend.active());
}

namespace {

String testFolder(const char* name) {
    String folder;
    platform::knownFolderPath(platform::KnownFolder::Temp, folder);
    folder = platform::pathJoin(platform::pathJoin(folder, "NothonicsGameplayTests"), name);
    platform::deleteDirectory(folder.cStr(), true);
    platform::createDirectory(folder.cStr());
    return folder;
}
Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

CVar<f32> gMouse("test.mouse", 1.0f, "for the tests", CVarFlags::Archive);

} // namespace

NT_TEST(SaveGames, KeepTheLastGoodOne) {
    const String folder = testFolder("Saves");
    SaveGames saves(folder);
    SaveInfo info;
    info.title = "The harbor";
    info.playTime = 12.5;
    info.gameVersion = 3;
    info.picture.pushAll(u8{1}, u8{2});
    String error;
    NT_EXPECT(!saves.save("../evil", info, {}, &error) && !error.empty() && !SaveGames::isSlotName("") && SaveGames::isSlotName("Slot 1"));
    NT_REQUIRE(saves.save("Slot 1", info, bytesOf("first"), &error));
    info.title = "The tower";
    NT_REQUIRE(saves.save("Slot 1", info, bytesOf("second"), &error));
    SaveInfo loaded;
    Array<u8> content;
    NT_REQUIRE(saves.load("Slot 1", loaded, content, &error));
    NT_EXPECT(loaded.title == "The tower" && loaded.playTime == 12.5 && loaded.gameVersion == 3 && loaded.picture.size() == 2 && loaded.savedAt > 0 && !loaded.restored);
    NT_EXPECT(StringView(reinterpret_cast<const char*>(content.data()), content.size()) == "second");
    // Damaged: the one before. Saving again keeps that one, not the damaged one.
    const String path = platform::pathJoin(folder, "Slot 1.save");
    Array<u8> file;
    platform::readFile(path.cStr(), file);
    test::fuzz(file.span(), [&](Span<const u8> damaged) {
        platform::writeFile(path.cStr(), damaged.data(), damaged.size());
        SaveInfo i;
        Array<u8> c;
        if (!saves.load("Slot 1", i, c)) NT_EXPECT(!"nothing was left");
    });
    file[file.size() / 2] ^= 0x10;
    platform::writeFile(path.cStr(), file.data(), file.size());
    NT_EXPECT(saves.load("Slot 1", loaded, content) && loaded.restored && loaded.title == "The harbor");
    NT_EXPECT(saves.save("Slot 1", info, bytesOf("third")));
    platform::writeFile(path.cStr(), "x", 1);
    NT_EXPECT(saves.load("Slot 1", loaded, content) && loaded.title == "The harbor");

    NT_EXPECT(saves.nextOf("Auto", 2) == "Auto 1");
    saves.save("Auto 1", info, {});
    const Instant start = Instant::now();
    while (start.elapsed().seconds() < 0.003) {}
    saves.save("Auto 2", info, {});
    NT_EXPECT(saves.nextOf("Auto", 2) == "Auto 1");
    Array<SaveInfo> all;
    saves.list(all);
    NT_EXPECT(all.size() == 3 && all[0].slot == "Auto 2" && all[1].slot == "Auto 1");
    NT_EXPECT(saves.remove("Auto 1") && !saves.exists("Auto 1") && !saves.remove("Auto 1"));
    platform::deleteDirectory(folder.cStr(), true);
}

NT_TEST(Options, AreKept) {
    const String folder = testFolder("Options"), path = platform::pathJoin(folder, "Options.json");
    f32 volume = -1.0f;
    u32 quality = 99;
    bool subtitles = false;
    const char* const qualities[] = {"low", "medium", "high"};
    {
        Options options(path);
        options.slider("volume", "sound", 0.8f, 0.0f, 1.0f, 0.1f, [&](f32 v) { volume = v; });
        options.toggle("subtitles", "sound", true, [&](bool on) { subtitles = on; });
        options.choice("quality", "picture", 1, qualities, [&](u32 i) { quality = i; });
        NT_EXPECT(!options.load() && volume == 0.8f && quality == 1 && subtitles && !options.changed());
        options.set("volume", 0.32f);
        options.set("quality", 7.0f);
        options.set("nothing", 1.0f);
        gMouse.set(2.5f);
        NT_EXPECT(abs(volume - 0.3f) < 1e-6f && quality == 2 && options.changed() && options.chosen("quality") == 2);
        NT_EXPECT(options.save() && !options.changed());
        options.reset("sound");
        NT_EXPECT(volume == 0.8f && quality == 2);
    }
    gMouse.resetToDefault();
    const char* const fewer[] = {"high", "low"}; // a newer version of the game
    Options options(path);
    options.choice("quality", "picture", 1, fewer, [&](u32 i) { quality = i; });
    NT_EXPECT(options.load() && quality == 0 && gMouse.get() == 2.5f);
    NT_EXPECT(options.write().view().contains("\"volume\"")); // not known here, and kept
    gMouse.resetToDefault();
    NT_EXPECT(!options.read("[]") && !options.read("{\"options\": ") && options.read(R"({"options": {"quality": 3}})") && quality == 0);
    platform::deleteDirectory(folder.cStr(), true);
}

NT_TEST(Localization, TextsAndPlurals) {
    StringTable english, german, austrian, polish;
    String error;
    NT_REQUIRE(english.read(R"({"language": "en", "strings": {"start": "Start", "exit": "Exit", "coins": {"one": "{n} coin", "other": "{n} coins"}, "price": "{price:2} for {{all}}"}})", &error));
    NT_REQUIRE(german.read(R"({"language": "de", "strings": {"start": "Los", "coins": {"one": "{n} Münze", "other": "{n} Münzen"}, "price": "{price:2} für {{alle}}"}})", &error));
    NT_REQUIRE(austrian.read(R"({"language": "de-AT", "strings": {"start": "Auf geht's"}})", &error));
    NT_REQUIRE(polish.read(R"({"language": "pl", "strings": {"coins": {"one": "{n} moneta", "few": "{n} monety", "many": "{n} monet", "other": "{n} monety"},
        "who": {"by": "coins", "one": "{who} ma {coins} monetę", "other": "{who} ma {coins} monet"}}})", &error));
    Localization texts;
    texts.add(english);
    texts.add(german);
    texts.add(austrian);
    texts.add(polish);
    NT_EXPECT(texts.get("start") == "Start" && texts.get("nothing") == "nothing" && texts.format("coins", {"n", 1}) == "1 coin" && texts.format("coins", {"n", 1234567}) == "1,234,567 coins");
    const u32 revision = texts.revision();
    texts.setLanguage("de-AT");
    NT_EXPECT(texts.revision() != revision && texts.get("start") == "Auf geht's" && texts.get("exit") == "Exit" && texts.format("coins", {"n", 1}) == "1 Münze");
    NT_EXPECT(texts.format("price", {"price", 1234.5}) == "1.234,50 für {alle}" && texts.format("coins", {"m", 1}) == "{n} Münze");
    texts.setLanguage("pl");
    NT_EXPECT(texts.format("coins", {"n", 1}) == "1 moneta" && texts.format("coins", {"n", 3}) == "3 monety" && texts.format("coins", {"n", 12}) == "12 monet" && texts.format("coins", {"n", 22}) == "22 monety");
    NT_EXPECT(texts.format("who", {"who", "Ala"}, TextArgument("coins", 1)) == "Ala ma 1 monetę");
    Array<String> wanted;
    wanted.push("fr-FR");
    wanted.push("de-CH");
    NT_EXPECT(texts.bestFor(wanted.span()) == "de" && texts.bestFor({}) == "en");
    texts.remove(polish);
    NT_EXPECT(texts.format("coins", {"n", 3}) == "3 coins");

    struct Case {
        const char* language;
        const char* forms; // of 0 1 2 3 5 11 21 101 1.5
    };
    const Case cases[] = {{"en", "oOooooooo"}, {"fr", "OOooooooO"}, {"ja", "ooooooooo"}, {"ru", "mOffmmOOo"}, {"pl", "mOffmmmmo"}, {"cs", "oOffooooM"}, {"ar", "zOtffmmoo"}, {"lv", "zOooozOOo"}, {"sl", "oOtfoooOf"}, {"he", "oOtoooooo"}};
    const f64 numbers[] = {0, 1, 2, 3, 5, 11, 21, 101, 1.5};
    for (const Case& c : cases) {
        for (u32 i = 0; i < 9; ++i) {
            const PluralForm form = pluralForm(c.language, numbers[i], i == 8 ? 1 : 0);
            const char expected = c.forms[i], got = "zOtfmo"[static_cast<u32>(form)];
            if (!NT_EXPECT(got == (expected == 'M' ? 'm' : expected))) NT_LOG_ERROR("GameplayTests", "%s %g: %c", c.language, numbers[i], got);
        }
    }
    NT_EXPECT(formatNumber("en", -0.001, 2) == "0.00" && formatNumber("es", 1234) == "1234" && formatNumber("es", 12345.25) == "12.345,25" && formatNumber("en", 999) == "999" && formatNumber("en", -1234.5) == "-1,234.5");

    const char* const wrong[] = {"", "[]", R"({"strings": {}})", R"({"language": "en"})", R"({"language": "en", "strings": {"a": 5}})", R"({"language": "en", "strings": {"a": {"one": "x"}}})", R"({"language": "en", "strings": {"a": {"other": "x", "lots": "y"}}})"};
    for (const char* text : wrong) NT_EXPECT(!english.read(text, &error) && !error.empty() && english.count() == 0);
    test::fuzz(bytesOf(R"({"language": "pl", "strings": {"coins": {"by": "n", "one": "{n:1} moneta", "other": "{n} {{monety}}"}, "a": "{x}"}})"), [&](Span<const u8> damaged) {
        StringTable table;
        if (!table.read(StringView(reinterpret_cast<const char*>(damaged.data()), damaged.size()))) return;
        Localization l;
        l.add(table);
        l.setLanguage(table.language());
        for (const StringTable::Entry& e : table.entries()) l.format(e.key, {"n", 3}, TextArgument("x", "text"));
    });
}
