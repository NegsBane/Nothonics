#include <Nothonics/Math/Scalar.h>

#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Packs/Basics/Sounds.h>
#include <Nothonics/Packs/Basics/Spells.h>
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

// Every kind of spell has every part; none of them runs away with the particles, and all of them end.
NT_TEST(Basics, SpellsOfEveryKindAreBoundedAndEnd) {
    using namespace render;
    const auto plays = [](const EffectDesc& desc, f32 seconds, bool stops, u32& most) { // true: it is over after that long
        ParticleEffects effects;
        const EffectId id = effects.play(desc, Vec3{0, 1, 0});
        for (f32 time = 0.0f; time < seconds; time += 1.0f / 60.0f) {
            if (stops && time > 1.5f) effects.stop(id);
            effects.move(id, Mat4::translation({time * 18.0f, 1, 0})); // as if it flew
            effects.update(1.0f / 60.0f);
            most = max(most, effects.particleCount());
        }
        return !effects.alive(id);
    };
    for (u32 k = 0; k < static_cast<u32>(SpellKind::Count); ++k) {
        const SpellKind kind = static_cast<SpellKind>(k);
        NT_EXPECT(spellKindNamed(nameOf(kind)) == kind);
        const SpellLook look{kind, colorFromHex(0x9ADCFF)};
        const EffectDesc loops[] = {makeSpellCharge(look), makeSpellFlight(look)};
        for (const EffectDesc& effect : loops) {
            u32 most = 0;
            NT_EXPECT(effect.loops && !effect.emitters.empty());
            NT_EXPECT(plays(effect, 12.0f, true, most)); // the ribbon of a flight is cut by the game; left alone it lasts 8 seconds
            NT_EXPECT(most > 0u && most <= 260u);
        }
        NT_EXPECT(makeSpellFlight(look).emitters[0].draw == EffectDraw::Trails);
        const EffectDesc once[] = {makeSpellImpact(look), makeSpellImpact(look, 6.0f), makeSpellAura(look), makeSpellWave(look, 9.0f), makeSpellBreath(look, 15.0f)};
        for (const EffectDesc& effect : once) {
            u32 most = 0;
            NT_EXPECT(!effect.loops && !effect.emitters.empty());
            NT_EXPECT(plays(effect, 9.0f, false, most));
            NT_EXPECT(most > 0u && most <= 520u);
            for (const EffectEmitter& emitter : effect.emitters) {
                for (const auto& sub : emitter.sub) NT_EXPECT(sub.emitter < effect.emitters.size());
            }
        }
    }
    NT_EXPECT(spellKindNamed("no such thing") == SpellKind::Plain);
    // The ribbons of a boon wind upwards around whoever gets it
    {
        ParticleEffects effects;
        const EffectId boon = effects.play(makeSpellAura({SpellKind::Boon}), Vec3{});
        for (u32 i = 0; i < 36; ++i) effects.update(1.0f / 60.0f);
        f32 highest = 0.0f;
        for (const EffectParticle& p : effects.particles(boon, 1)) highest = max(highest, p.position.y);
        NT_EXPECT(effects.particles(boon, 1).size() >= 9u);
        NT_EXPECT(highest > 0.5f && highest < 2.5f);
    }
    // A beam is as many pieces as it is given, and gone in half a second
    ParticleEffects effects;
    const EffectId beam = effects.play(makeSpellBeam({SpellKind::Lightning}), Vec3{});
    addSpellBeam(effects, beam, {0, 1, 0}, {0, 1, 40}, 3);
    NT_EXPECT(effects.particleCount() > 30u && effects.particleCount() <= 280u);
    for (u32 i = 0; i < 30; ++i) effects.update(1.0f / 60.0f);
    NT_EXPECT(!effects.alive(beam));
    // The pictures are white, with something in them
    const asset::Image pictures[] = {makeRingPicture(32), makeStarPicture(32), makeShardPicture(32), makePuffPicture(32), makeStreakPicture(32), makeBandPicture(32)};
    for (const asset::Image& image : pictures) {
        u32 seen = 0;
        for (u32 i = 0; i < 32 * 32; ++i) seen += image.pixels[i * 4 + 3] > 100;
        NT_EXPECT(image.width == 32u && seen > 20u && seen < 32u * 32u * 3u / 4u && image.pixels[3] < 30);
    }
}
