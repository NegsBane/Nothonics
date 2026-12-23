#include <Nothonics/Math/Scalar.h>

#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Packs/Basics/Sounds.h>
#include <Nothonics/Packs/Basics/Surfaces.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::basics;

NT_TEST(Basics, SoundsCanBeHeardAndDoNotClip) {
    const audio::Sound sounds[] = {makeKnock(0.8f, 4), makePing(880.0f), makeSlide(260.0f, 560.0f, 0.16f), makeClang(1.0f, 31), makeTwang(1.0f, 3), makeStuck(20), makeWhoosh(0.24f, 8), makeThud(6), makeStep(1), makeCrack(1.0f, 40), makeShatter(1.0f, 50), makeCrumble(0.9f, 60), makeCoins(72), makeFire(), makeEngine()};
    for (const audio::Sound& sound : sounds) {
        Array<i16> samples;
        NT_REQUIRE(sound.valid() && sound.decode(samples) && samples.size() > 1000u);
        i32 loudest = 0;
        u32 clipped = 0;
        for (const i16 sample : samples) loudest = max(loudest, abs(static_cast<i32>(sample))), clipped += abs(static_cast<i32>(sample)) >= 32767;
        NT_EXPECT(loudest > 1600);
        NT_EXPECT(clipped < samples.size() / 200);
    }
}

NT_TEST(Basics, SurfacesHaveAllTheirPictures) {
    const LinearColor light{0.5f, 0.4f, 0.3f, 1}, dark{0.2f, 0.15f, 0.1f, 1};
    const SurfaceTextures all[] = {makeBricks(64, 4, 4, light, dark), makeTiles(64, 2, light, dark), makeStones(64, 2, 2, light, dark), makeWood(64, light, dark), makeGlaze(64, light, dark),
                                   makeTooledLeather(64, 3, light, dark), makeQuilt(64, 2, light, dark), makeBark(64, light, dark), makeHammered(64, 5, light, dark), makeSkin(64, light), makeHair(64, dark), makeCoal(64)};
    for (const SurfaceTextures& textures : all) {
        const asset::Image* const images[] = {&textures.color, &textures.normal, &textures.metalRough};
        for (const asset::Image* const image : images) NT_EXPECT(image->width == 64u && image->height == 64u && image->pixels.size() == 64u * 64u * 4u);
    }
}

// Mostly dark, with cracks that glow from red to yellow.
NT_TEST(Basics, CoalsGlowInTheirCracks) {
    const asset::Image glow = makeCoalGlow(64);
    NT_REQUIRE(glow.width == 64u && glow.height == 64u);
    u32 dark = 0, hot = 0;
    for (u32 i = 0; i < 64 * 64; ++i) {
        const u8* const p = glow.pixels.data() + i * 4;
        NT_EXPECT(p[0] >= p[1] && p[1] >= p[2]);
        dark += p[0] < 110, hot += p[0] > 200;
    }
    NT_EXPECT(dark > 64 * 64 / 3 && hot > 64 * 64 / 50 && hot < 64 * 64 / 2);
}

NT_TEST(Basics, EffectsThatLoopSaySo) {
    const render::EffectDesc loops[] = {makeFlames(), makeCandle(), makeCampfire(), makeBrazierFire(), makeSwirl(), makeMagicRing()};
    for (const render::EffectDesc& effect : loops) NT_EXPECT(effect.loops && !effect.emitters.empty());
    const render::EffectDesc once[] = {makeSparks(), makeClash(), makeHit(), makeSparkBurst(), makeSplinters({1, 1, 1, 1}, 20, 0.02f, 4.0f), makeFootDust(), makeExplosion({}, {}), makeGlitter(), makeSparkle(), makeRedBurst(), makeFireworks()};
    for (const render::EffectDesc& effect : once) {
        NT_EXPECT(!effect.loops && !effect.emitters.empty());
        for (const render::EffectEmitter& emitter : effect.emitters) {
            for (const auto& sub : emitter.sub) NT_EXPECT(sub.emitter < effect.emitters.size());
        }
    }
}
