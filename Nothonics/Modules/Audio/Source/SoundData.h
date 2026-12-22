#pragma once

#include <Nothonics/Audio/Sound.h>
#include <Nothonics/Platform/FileSystem.h>

namespace nt::audio {

// Samples are read in blocks of this many frames, as QOA stores them.
inline constexpr u32 kBlockFrames = 5120;

struct Sound::Data {
    enum class Encoding : u8 { Pcm16, Qoa, FileWav, FileQoa, Live };

    mutable Atomic<u32> references{1};
    SoundInfo info;
    Encoding encoding = Encoding::Pcm16;
    u32 fileChannels = 0; // may be more than info.channels
    Array<i16> samples;   // Pcm16: interleaved. Live: a ring
    Array<u8> bytes;      // Qoa: the file
    // Streams
    String path;
    u64 dataOffset = 0; // of the samples in the file
    u16 bits = 0;       // Wav
    bool isFloat = false;
    // Live: frames since the start
    u32 liveLatency = 0;
    mutable Atomic<u64> liveRead{0}, liveWritten{0};
    mutable Atomic<u32> liveGaps{0};
    mutable bool liveDry = false; // the mixer's

    u32 blockCount() const { return static_cast<u32>((info.frames + kBlockFrames - 1) / kBlockFrames); }
    u32 blockFrames(u32 block) const {
        const u64 begin = static_cast<u64>(block) * kBlockFrames;
        return begin >= info.frames ? 0 : static_cast<u32>(info.frames - begin < kBlockFrames ? info.frames - begin : kBlockFrames);
    }
    bool isFile() const { return encoding == Encoding::FileWav || encoding == Encoding::FileQoa; }
    // Unpacks a block to kBlockFrames * info.channels samples; what is missing becomes silent. Not for Pcm16.
    // `file`: open for streams. `scratch`: grows to scratchBytes().
    void decodeBlock(u32 block, i16* out, platform::File* file, Array<u8>& scratch) const;
    u32 scratchBytes() const;
};

namespace qoa {
inline constexpr u32 kSliceFrames = 20;
inline constexpr u32 kSlices = 256; // per channel and block
inline constexpr u32 kFileHeader = 8;

struct FrameHeader {
    u32 channels = 0, sampleRate = 0, frames = 0, bytes = 0;
};
constexpr u32 frameBytes(u32 channels, u32 frames) { return 8 + 16 * channels + 8 * ((frames + kSliceFrames - 1) / kSliceFrames) * channels; }
bool readFrameHeader(const u8* data, usize size, FrameHeader& header);
// Interleaved, all channels of the file. `size` covers the frame.
void decodeFrame(const u8* data, const FrameHeader& header, i16* out);
} // namespace qoa

// Blocks of `frames` x `from` samples to one or two channels, in place.
void mixDown(i16* samples, u32 frames, u32 from, u32 to);

} // namespace nt::audio
