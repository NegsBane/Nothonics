#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>

// Compressed files from elsewhere: unpacked as a whole when they are loaded or cooked.
namespace nt::audio {

struct DecodedSound {
    Array<i16> samples; // interleaved
    u32 channels = 0, sampleRate = 0;
    u64 loopStart = 0, loopEnd = 0; // frames; equal: none
};

inline constexpr u64 kMaxDecodedSamples = 0x3FFFFFFF;

// Layer III of MPEG 1, 2 and 2.5. The silence that encoders add at both ends goes away if the file says how much.
bool isMp3(Span<const u8> file);
bool decodeMp3(Span<const u8> file, DecodedSound& out, String* error);

// Ogg Vorbis. LOOPSTART with LOOPLENGTH or LOOPEND among the comments make a loop.
bool isVorbis(Span<const u8> file);
bool decodeVorbis(Span<const u8> file, DecodedSound& out, String* error);

namespace vorbis {
// 2 * size outputs from `size` coefficients (a power of two from 32 to 4096), as the format defines it.
class Imdct {
public:
    void initialize(u32 size);
    void run(const f32* in, f32* out); // not in place

private:
    u32 m_size = 0;
    Array<f32> m_twist, m_roots, m_work;
    Array<u16> m_reversed;
};
} // namespace vorbis

} // namespace nt::audio
