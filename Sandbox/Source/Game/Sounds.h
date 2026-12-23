#pragma once

#include <Nothonics/Audio/HeadData.h>
#include <Nothonics/Audio/Sound.h>

// Sounds computed at the start, so that the demos need no files.
namespace sandbox {

nt::audio::Sound makeKnock(nt::f32 pitch, nt::u32 seed);  // wood on stone
nt::audio::Sound makePing(nt::f32 frequency);             // a small bell
nt::audio::Sound makeSlide(nt::f32 from, nt::f32 to, nt::f32 seconds); // a tone that goes up or down: jumps, hurts
nt::audio::Sound makeClang(nt::f32 pitch, nt::u32 seed);  // metal on metal
nt::audio::Sound makeWhoosh(nt::f32 seconds, nt::u32 seed); // something fast through the air
nt::audio::Sound makeThud(nt::u32 seed);                  // something soft that is hit
nt::audio::Sound makeStep(nt::u32 seed);                  // a boot on stone
nt::audio::Sound makeCrack(nt::f32 pitch, nt::u32 seed);  // wood that breaks
nt::audio::Sound makeShatter(nt::f32 pitch, nt::u32 seed); // pottery in pieces
nt::audio::Sound makeCrumble(nt::f32 seconds, nt::u32 seed); // stones that come down
nt::audio::Sound makeCoins(nt::u32 seed);                 // many small ones
nt::audio::Sound makeFire();                              // crackles on in a loop
nt::audio::Sound makeEngine();                            // hums on in a loop
nt::audio::Sound makeSpeech();                            // someone babbling behind a door
// One bar of 8 seconds that repeats, in layers: 0 pad, 1 bass, 2 melody, 3 drums. 120 beats a minute.
inline constexpr nt::u32 kMusicLayers = 4;
nt::audio::Sound makeMusic(nt::u32 layer);

nt::audio::HeadData measuredHead(); // see MeasuredHead.cpp

} // namespace sandbox
