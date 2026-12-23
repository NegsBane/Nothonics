#include <Nothonics/Render/EffectFile.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::render;

namespace {

Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

constexpr const char* kFireworks = R"({"loops": true, "emitters": [
    {"name": "Rockets", "rate": 2, "duration": 3, "speed": [12, 15], "size": 0.1, "draw": "Streaks", "sub": [{"when": "Death", "emitter": "Stars", "count": 60, "inherit": 0.1}, {"when": "Birth", "emitter": 1}]},
    {"name": "Stars", "shape": "Sphere", "extent": [0.2, 0, 0], "lifetime": [1, 2], "size": [[0, 0.2], [0.5, 0.1], [1, 0]], "color": [[0, [1, 0.8, 0.4, 1]], [1, [1, 0, 0, 0]]],
     "drag": [[0, 0], [1, 4]], "bursts": [[0.5, 20], [0.25, 5]], "texture": "@Textures/Star.png", "columns": 0, "gravity": [0, -2, 0], "collision": "World", "additive": false},
    {"color": [1, 0.5, 0.25]}]})";

} // namespace

NT_TEST(EffectFile, ReadsAndWrites) {
    EffectFile first, second;
    String error, written, again;
    NT_REQUIRE(readEffectFile(bytesOf(kFireworks), first, &error));
    writeEffectFile(first, written);
    NT_REQUIRE(readEffectFile(bytesOf(written), second, &error));
    writeEffectFile(second, again);
    NT_EXPECT(written == again);
    NT_REQUIRE(second.loops && second.emitters.size() == 3);
    const EffectEmitter &rockets = second.emitters[0].values, &stars = second.emitters[1].values, &last = second.emitters[2].values;
    NT_EXPECT(rockets.rate == 2.0f && rockets.speed.low == 12.0f && rockets.speed.high == 15.0f && rockets.draw == EffectDraw::Streaks && rockets.size.at(0.7f) == 0.1f);
    NT_REQUIRE(rockets.sub.size() == 2);
    NT_EXPECT(rockets.sub[0].emitter == 1 && rockets.sub[0].count == 60 && rockets.sub[0].inherit == 0.1f && rockets.sub[1].when == SubEmitter::When::Birth && rockets.sub[1].count == 1);
    NT_EXPECT(stars.shape == EffectShape::Sphere && stars.size.at(0.75f) == 0.05f && stars.color.at(1.0f).a == 0.0f && stars.drag.at(0.5f) == 2.0f && !stars.additive);
    NT_EXPECT(stars.bursts.size() == 2 && stars.bursts[0].time == 0.25f && stars.bursts[1].count == 20 && stars.columns == 1 && stars.collision == EffectCollision::World);
    NT_EXPECT(second.emitters[1].texture == "@Textures/Star.png" && last.color.at(0.5f).g == 0.5f && last.color.at(0.0f).a == 1.0f);
}

NT_TEST(EffectFile, KeepsFlames) {
    EffectFile file, again;
    EffectEmitter& flame = file.emitters.emplace().values;
    flame.draw = EffectDraw::Flames, flame.flameWidth = 0.4f, flame.flameWildness = 0.25f;
    String text;
    writeEffectFile(file, text);
    NT_REQUIRE(readEffectFile(bytesOf(text), again) && again.emitters.size() == 1);
    const EffectEmitter& read = again.emitters[0].values;
    NT_EXPECT(read.draw == EffectDraw::Flames && read.flameWidth == 0.4f && read.flameWildness == 0.25f);
}

NT_TEST(EffectFile, SaysWhatIsWrong) {
    const StringView wrong[] = {"{", "{}", R"({"emitters": [{"size": "big"}]})", R"({"emitters": [{"size": [[0, 1], [2, 1]]}]})", R"({"emitters": [{"size": [[0.5, 1], [0.2, 1]]}]})",
                                R"({"emitters": [{"color": [[0, 1]]}]})", R"({"emitters": [{"draw": "Balls"}]})", R"({"emitters": [{"bursts": [3]}]})", R"({"emitters": [{"sub": [{"emitter": "Nobody"}]}]})",
                                R"({"emitters": [{"name": "A", "sub": [{"emitter": "A", "when": "Sometimes"}]}]})"};
    for (const StringView& text : wrong) {
        EffectFile file;
        String error;
        NT_EXPECT(!readEffectFile(bytesOf(text), file, &error) && !error.empty());
    }
    test::fuzz(bytesOf(kFireworks), [](Span<const u8> damaged) {
        EffectFile file;
        if (!readEffectFile(damaged, file)) return;
        String text;
        writeEffectFile(file, text);
    });
}
