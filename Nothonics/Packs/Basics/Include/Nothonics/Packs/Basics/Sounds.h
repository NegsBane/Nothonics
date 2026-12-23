#pragma once

#include <Nothonics/Audio/HeadData.h>
#include <Nothonics/Audio/Sound.h>

// Sounds computed at the start, so that they need no files.
namespace nt::packs::basics {

audio::Sound makeKnock(f32 pitch, u32 seed);  // wood on stone
audio::Sound makePing(f32 frequency);             // a small bell
audio::Sound makeSlide(f32 from, f32 to, f32 seconds); // a tone that goes up or down: jumps, hurts
audio::Sound makeClang(f32 pitch, u32 seed);  // metal on metal
audio::Sound makeWhoosh(f32 seconds, u32 seed); // something fast through the air
audio::Sound makeThud(u32 seed);                  // something soft that is hit
audio::Sound makeStep(u32 seed);                  // a boot on stone
audio::Sound makeTwang(f32 pitch, u32 seed);  // a bow that lets go
audio::Sound makeStuck(u32 seed);                 // an arrow that hits wood or straw, and trembles
audio::Sound makeCrack(f32 pitch, u32 seed);  // wood that breaks
audio::Sound makeShatter(f32 pitch, u32 seed); // pottery in pieces
audio::Sound makeCrumble(f32 seconds, u32 seed); // stones that come down
audio::Sound makeCoins(u32 seed);                 // many small ones
audio::Sound makeCannon(f32 pitch, u32 seed); // a gun that is fired, with the echo of open water
audio::Sound makeSplash(f32 seconds, u32 seed); // something that falls into water; the longer, the larger
audio::Sound makeCreak(f32 pitch, u32 seed);  // timber that works
audio::Sound makeSea();                               // waves and wind, in a loop
audio::Sound makeFire();                              // crackles on in a loop
audio::Sound makeEngine();                            // hums on in a loop
audio::Sound makeSpeech();                            // someone babbling behind a door
// One bar of 8 seconds that repeats, in layers: 0 pad, 1 bass, 2 melody, 3 drums. 120 beats a minute.
inline constexpr u32 kMusicLayers = 4;
audio::Sound makeMusic(u32 layer);

audio::HeadData measuredHead(); // see MeasuredHead.cpp

} // namespace nt::packs::basics
