#pragma once

#include <Nothonics/Audio/HeadData.h>
#include <Nothonics/Audio/Sound.h>

// Sounds computed at the start, so that the demos need no files.
namespace sandbox {

nt::audio::Sound makeKnock(nt::f32 pitch, nt::u32 seed);  // wood on stone
nt::audio::Sound makePing(nt::f32 frequency);             // a small bell
nt::audio::Sound makeEngine();                            // hums on in a loop
nt::audio::Sound makeSpeech();                            // someone babbling behind a door
// One bar of 8 seconds that repeats, in layers: 0 pad, 1 bass, 2 melody, 3 drums. 120 beats a minute.
inline constexpr nt::u32 kMusicLayers = 4;
nt::audio::Sound makeMusic(nt::u32 layer);

nt::audio::HeadData measuredHead(); // see MeasuredHead.cpp

} // namespace sandbox
