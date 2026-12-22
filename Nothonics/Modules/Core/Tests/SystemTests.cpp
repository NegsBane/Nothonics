#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

namespace {

CVar<f32> gTestScale("test.scale", 1.5f, "A test float");
CVar<bool> gTestEnabled("test.enabled", false);
CVar<i32> gTestCount("test.count", 3);
CVar<String> gTestName("test.name", String("default"));
CVar<i32> gTestLocked("test.locked", 7, "", CVarFlags::ReadOnly);

int g_changes = 0;

void busyWork(int iterations) {
    volatile u64 sink = 0;
    for (int i = 0; i < iterations; ++i) {
        sink = sink + static_cast<u64>(i) * 31;
    }
}

} // namespace

NT_TEST(Time, DurationAndClock) {
    const Duration d = Duration::fromMilliseconds(1.5);
    NT_EXPECT_EQ(d.nanoseconds, 1500000);
    NT_EXPECT_NEAR(d.seconds(), 0.0015, 1e-12);
    NT_EXPECT((Duration::fromSeconds(2) > Duration::fromMilliseconds(1999)));
    NT_EXPECT_EQ((Duration::fromMicroseconds(10) * 3.0).nanoseconds, 30000);

    const Instant a = Instant::now();
    busyWork(100000);
    const Instant b = Instant::now();
    NT_EXPECT(b >= a);
    Stopwatch stopwatch;
    NT_EXPECT(stopwatch.elapsed().nanoseconds >= 0);
    NT_EXPECT(currentThreadId() != 0);
}

NT_TEST(Random, KnownSequencesAndRanges) {
    // Reference output of the PCG32 demo program (seed 42, stream 54).
    Pcg32 pcg(42, 54);
    NT_EXPECT_EQ(pcg.nextU32(), 0xA15C02B7u);
    NT_EXPECT_EQ(pcg.nextU32(), 0x7B47F409u);
    NT_EXPECT_EQ(pcg.nextU32(), 0xBA1D3330u);

    SplitMix64 split(0);
    NT_EXPECT_EQ(split.nextU64(), 0xE220A8397B1DCDAFull);

    Random random(123);
    u32 histogram[10] = {};
    for (int i = 0; i < 100000; ++i) {
        const u32 value = random.nextBelow(10);
        NT_REQUIRE(value < 10);
        ++histogram[value];
        const f32 f = random.nextFloat();
        NT_REQUIRE(f >= 0.0f && f < 1.0f);
        const i32 n = random.nextInt(-3, 3);
        NT_REQUIRE(n >= -3 && n <= 3);
    }
    for (u32 count : histogram) {
        NT_EXPECT(count > 9500 && count < 10500); // roughly uniform
    }
    Random sameSeed(123);
    Random other(123);
    NT_EXPECT_EQ(sameSeed.nextU64(), other.nextU64()); // deterministic
}

NT_TEST(CVar, RegistryAndParsing) {
    NT_EXPECT_EQ(gTestScale.get(), 1.5f);
    NT_EXPECT(findCVar("test.scale") == &gTestScale);
    NT_EXPECT(findCVar("test.missing") == nullptr);

    NT_EXPECT(setCVar("test.scale", "2.25"));
    NT_EXPECT_EQ(gTestScale.get(), 2.25f);
    NT_EXPECT(gTestScale.toString() == "2.25");
    NT_EXPECT(!gTestScale.isDefault());
    gTestScale.resetToDefault();
    NT_EXPECT(gTestScale.isDefault());

    NT_EXPECT(gTestEnabled.setFromString("yes"));
    NT_EXPECT(gTestEnabled.get());
    NT_EXPECT(!gTestCount.setFromString("abc"));
    NT_EXPECT(gTestName.setFromString("player one"));
    NT_EXPECT(gTestName.get() == "player one");

    setConsoleLogEnabled(false);
    NT_EXPECT(!setCVar("test.locked", "9")); // read-only
    NT_EXPECT(!setCVar("nope", "1"));
    setConsoleLogEnabled(true);
    NT_EXPECT_EQ(gTestLocked.get(), 7);

    gTestCount.setOnChange([](CVarBase&) { ++g_changes; });
    gTestCount.set(10);
    NT_EXPECT_EQ(g_changes, 1);

    u32 count = 0;
    forEachCVar([&](CVarBase& variable) { count += variable.name().startsWith("test.") ? 1 : 0; });
    NT_EXPECT_EQ(count, 5u);
}

NT_TEST(CommandLine, Parsing) {
    const char* argv[] = {"game.exe", "--fullscreen", "--width=1920", "-v", "level1", "+test.count=42",
                          "--ratio=1.5", "--debug=off", "-5", "--", "--not-an-option"};
    CommandLine commandLine(static_cast<int>(NT_ARRAY_COUNT(argv)), argv);
    NT_EXPECT(commandLine.program() == "game.exe");
    NT_EXPECT(commandLine.has("fullscreen"));
    NT_EXPECT(commandLine.has("v"));
    NT_EXPECT(!commandLine.has("height"));
    u32 width = 0;
    NT_EXPECT(commandLine.getU32("width", width) && width == 1920);
    f64 ratio = 0;
    NT_EXPECT(commandLine.getF64("ratio", ratio) && ratio == 1.5);
    bool flag = false;
    NT_EXPECT(commandLine.getBool("fullscreen", flag) && flag);
    NT_EXPECT(commandLine.getBool("debug", flag) && !flag);
    NT_EXPECT(!commandLine.value("fullscreen").hasValue());
    NT_EXPECT(commandLine.valueOr("missing", "x") == "x");
    NT_EXPECT_EQ(commandLine.positional().size(), 3u);
    NT_EXPECT(commandLine.positional()[0] == "level1");
    NT_EXPECT(commandLine.positional()[1] == "-5");
    NT_EXPECT(commandLine.positional()[2] == "--not-an-option");
    NT_EXPECT_EQ(commandLine.applyCVars(), 1u);
    NT_EXPECT_EQ(gTestCount.get(), 42);
}

NT_TEST(Profiler, CaptureAnalyzeSerialize) {
#if NT_ENABLE_PROFILER
    profiler::setThreadName("test main");
    profiler::startCapture();
    for (int frame = 0; frame < 3; ++frame) {
        NT_PROFILE_ZONE("frame");
        {
            NT_PROFILE_ZONE("physics");
            busyWork(20000);
        }
        {
            NT_PROFILE_ZONE("render");
            busyWork(5000);
        }
        profiler::plot("bodies", 10.0 * frame);
        profiler::counterAdd("allocations", 2);
        profiler::frameMark();
    }
    const profiler::Capture capture = profiler::stopCapture();
    NT_EXPECT_EQ(capture.frameCount(), 3u);
    NT_EXPECT_EQ(capture.counterTotal("allocations"), 6.0);
    const Array<profiler::ZoneStatistics> zones = capture.zoneStatistics();
    NT_REQUIRE(zones.size() == 3u);
    NT_EXPECT(zones[0].name == "frame"); // largest total first
    for (const profiler::ZoneStatistics& zone : zones) {
        NT_EXPECT_EQ(zone.count, 3u);
        NT_EXPECT(zone.maximum >= zone.minimum);
    }

    const Array<u8> bytes = capture.serialize();
    Result<profiler::Capture> loaded = profiler::Capture::deserialize(bytes.span());
    NT_REQUIRE(loaded.ok());
    NT_EXPECT_EQ(loaded.value().frameCount(), 3u);
    NT_EXPECT_EQ(loaded.value().zoneStatistics().size(), 3u);
    NT_EXPECT(loaded.value().threads[0].name == "test main");
    NT_EXPECT_EQ(loaded.value().threads[0].events.size(), capture.threads[0].events.size());

    const u8 garbage[] = {1, 2, 3};
    NT_EXPECT(!profiler::Capture::deserialize(Span<const u8>(garbage)).ok());
    NT_EXPECT(!profiler::isCapturing());
#endif
}
