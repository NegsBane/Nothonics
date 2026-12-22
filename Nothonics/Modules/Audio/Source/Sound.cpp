#include "Decoders.h"
#include "SoundData.h"

#include <Nothonics/Asset/AssetManager.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::audio {

namespace {

u32 read32(const u8* p) { return static_cast<u32>(p[0]) | static_cast<u32>(p[1]) << 8 | static_cast<u32>(p[2]) << 16 | static_cast<u32>(p[3]) << 24; }
u16 read16(const u8* p) { return static_cast<u16>(p[0] | p[1] << 8); }
constexpr u32 tag(const char (&name)[5]) {
    return static_cast<u32>(static_cast<u8>(name[0])) | static_cast<u32>(static_cast<u8>(name[1])) << 8 | static_cast<u32>(static_cast<u8>(name[2])) << 16 |
           static_cast<u32>(static_cast<u8>(name[3])) << 24;
}
bool fail(String* error, const char* message) {
    if (error) *error = String(message);
    return false;
}
i16 toI16(f32 v) { return static_cast<i16>(roundEven(clamp(v, -1.0f, 1.0f) * 32767.0f)); }

struct Wav {
    u32 sampleRate = 0, channels = 0;
    u16 bits = 0;
    bool isFloat = false;
    u64 dataOffset = 0, dataBytes = 0;
    u64 loopStart = 0, loopEnd = 0;

    u32 frameBytes() const { return channels * bits / 8; }
};

// read(offset, bytes, destination) gives false past the end, so that this works for files as well.
template <typename Read>
bool parseWav(u64 size, Read&& read, Wav& wav, String* error) {
    u8 head[12];
    if (!read(0, 12, head) || read32(head) != tag("RIFF") || read32(head + 8) != tag("WAVE")) return fail(error, "not a WAV file");
    u16 format = 0;
    for (u64 at = 12; at + 8 <= size;) {
        u8 chunk[8];
        if (!read(at, 8, chunk)) break;
        const u32 id = read32(chunk), length = read32(chunk + 4);
        const u64 body = at + 8;
        if (id == tag("fmt ") && length >= 16) {
            u8 fmt[40] = {};
            if (!read(body, min(length, 40u), fmt)) break;
            format = read16(fmt);
            wav.channels = read16(fmt + 2);
            wav.sampleRate = read32(fmt + 4);
            wav.bits = read16(fmt + 14);
            if (format == 0xFFFE && length >= 40) format = read16(fmt + 24); // extensible: the real one follows
        } else if (id == tag("data") && wav.dataOffset == 0) {
            wav.dataOffset = body;
            wav.dataBytes = min(static_cast<u64>(length), size - body); // cut-off files play as far as they go
        } else if (id == tag("smpl") && length >= 60) {
            u8 loop[60];
            if (read(body, 60, loop) && read32(loop + 28) > 0 && read32(loop + 40) == 0) {
                wav.loopStart = read32(loop + 44);
                wav.loopEnd = static_cast<u64>(read32(loop + 48)) + 1;
            }
        }
        at = body + length + (length & 1);
    }
    const bool integer = format == 1 && (wav.bits == 8 || wav.bits == 16 || wav.bits == 24 || wav.bits == 32);
    wav.isFloat = format == 3 && (wav.bits == 32 || wav.bits == 64);
    if (!integer && !wav.isFloat) return fail(error, format == 0 ? "the WAV file has no format" : "only WAV files with PCM or floating-point samples are supported");
    if (wav.channels < 1 || wav.channels > 8) return fail(error, "the WAV file has more than 8 channels or none");
    if (wav.sampleRate < 1000 || wav.sampleRate > 384000) return fail(error, "the WAV file has an unusual sample rate");
    if (wav.dataBytes < wav.frameBytes()) return fail(error, "the WAV file has no samples");
    return true;
}

void convertPcm(const u8* from, u16 bits, bool isFloat, u64 count, i16* out) {
    if (bits == 16) {
        copyMemory(out, from, static_cast<usize>(count * 2));
    } else if (bits == 8) {
        for (u64 i = 0; i < count; ++i) out[i] = static_cast<i16>((from[i] - 128) * 256);
    } else if (bits == 24) {
        for (u64 i = 0; i < count; ++i) out[i] = static_cast<i16>(read16(from + i * 3 + 1));
    } else if (!isFloat) {
        for (u64 i = 0; i < count; ++i) out[i] = static_cast<i16>(read16(from + i * 4 + 2));
    } else {
        for (u64 i = 0; i < count; ++i) {
            f32 v = 0.0f;
            if (bits == 32) {
                copyMemory(&v, from + i * 4, 4);
            } else {
                f64 wide = 0.0;
                copyMemory(&wide, from + i * 8, 8);
                v = static_cast<f32>(clamp(wide, -1.0, 1.0));
            }
            out[i] = isNan(v) ? i16{0} : toI16(v);
        }
    }
}

bool setInfo(SoundInfo& info, u32 rate, u32 channels, u64 frames, u64 loopStart, u64 loopEnd) {
    info.sampleRate = rate;
    info.channels = min(channels, 2u);
    info.frames = frames;
    const bool loop = loopEnd > loopStart && loopEnd <= frames;
    info.loopStart = loop ? loopStart : 0;
    info.loopEnd = loop ? loopEnd : frames;
    return frames > 0 && frames < (1ull << 40);
}

// The header and that all frames but the last are full, so that any block can be found.
template <typename Read>
bool parseQoa(u64 size, Read&& read, u32& channels, u32& rate, u64& frames, bool checkAll, String* error) {
    u8 head[16];
    if (size < 16 || !read(0, 16, head) || read32(head) != tag("qoaf")) return fail(error, "not a QOA file");
    frames = static_cast<u64>(head[4]) << 24 | static_cast<u64>(head[5]) << 16 | static_cast<u64>(head[6]) << 8 | head[7];
    channels = head[8];
    rate = static_cast<u32>(head[9]) << 16 | static_cast<u32>(head[10]) << 8 | head[11];
    if (frames == 0 || channels < 1 || channels > 8 || rate < 1000 || rate > 384000) return fail(error, "the QOA file has an invalid header");
    const u64 full = qoa::frameBytes(channels, kBlockFrames), blocks = (frames + kBlockFrames - 1) / kBlockFrames;
    const u32 last = static_cast<u32>(frames - (blocks - 1) * kBlockFrames);
    if (size < qoa::kFileHeader + (blocks - 1) * full + qoa::frameBytes(channels, last)) return fail(error, "the QOA file is incomplete");
    for (u64 b = 0; checkAll && b < blocks; ++b) {
        u8 raw[8];
        if (!read(qoa::kFileHeader + b * full, 8, raw)) return fail(error, "the QOA file is incomplete");
        qoa::FrameHeader h;
        const u32 expected = b + 1 < blocks ? kBlockFrames : last;
        if (!qoa::readFrameHeader(raw, static_cast<usize>(full), h) || h.channels != channels || h.frames != expected) return fail(error, "the QOA file is damaged");
    }
    return true;
}

} // namespace

void mixDown(i16* samples, u32 frames, u32 from, u32 to) {
    if (from <= to) return;
    // Left, right, center, bass, back or side pairs; 4 channels: two pairs. The bass channel is left out.
    const f32 side = 0.70710678f, scale = from == 3 ? 1.0f / (1.0f + side) : from == 4 ? 1.0f / (1.0f + side) : 1.0f / (1.0f + side * static_cast<f32>(from >= 7 ? 3 : 2));
    for (u32 i = 0; i < frames; ++i) {
        const i16* in = samples + i * from;
        f32 left = in[0], right = in[1];
        if (from == 4) {
            left += side * in[2];
            right += side * in[3];
        } else {
            left += side * in[2];
            right += side * in[2];
            const u32 pairs = from == 5 ? 3 : 4; // five channels come without bass
            for (u32 c = pairs; c < from; ++c) ((c - pairs) % 2 ? right : left) += side * in[c];
        }
        if (to == 1) {
            samples[i] = static_cast<i16>((left + right) * 0.5f * scale);
        } else {
            samples[i * 2] = static_cast<i16>(left * scale);
            samples[i * 2 + 1] = static_cast<i16>(right * scale);
        }
    }
}

u32 Sound::Data::scratchBytes() const {
    const u32 wide = fileChannels > info.channels ? kBlockFrames * fileChannels * 2 : 0;
    return wide + (encoding == Encoding::FileWav ? kBlockFrames * fileChannels * bits / 8 : encoding == Encoding::FileQoa ? qoa::frameBytes(fileChannels, kBlockFrames) : 0);
}

void Sound::Data::decodeBlock(u32 block, i16* out, platform::File* file, Array<u8>& scratch) const {
    const u32 frames = blockFrames(block), channels = info.channels;
    zeroMemory(out, sizeof(i16) * kBlockFrames * channels);
    if (frames == 0) return;
    if (scratch.size() < scratchBytes()) scratch.resize(scratchBytes());
    i16* to = fileChannels > channels ? reinterpret_cast<i16*>(scratch.data()) : out; // files with more channels
    u8* raw = scratch.data() + (fileChannels > channels ? kBlockFrames * fileChannels * sizeof(i16) : 0);
    if (encoding == Encoding::FileWav) {
        const u32 frameSize = fileChannels * bits / 8;
        const u64 got = file ? file->readAt(raw, static_cast<u64>(frames) * frameSize, dataOffset + static_cast<u64>(block) * kBlockFrames * frameSize) : 0;
        const u32 whole = static_cast<u32>(got / frameSize);
        convertPcm(raw, bits, isFloat, static_cast<u64>(whole) * fileChannels, to);
        if (to != out) {
            mixDown(to, whole, fileChannels, channels);
            copyMemory(out, to, sizeof(i16) * whole * channels);
        }
        return;
    }
    const u32 full = qoa::frameBytes(fileChannels, kBlockFrames), size = qoa::frameBytes(fileChannels, frames);
    const u64 offset = qoa::kFileHeader + static_cast<u64>(block) * full;
    const u8* source = nullptr;
    if (encoding == Encoding::Qoa) {
        source = bytes.data() + offset;
    } else {
        if (!file || file->readAt(raw, size, offset) != size) return;
        source = raw;
    }
    qoa::FrameHeader header;
    if (!qoa::readFrameHeader(source, size, header) || header.channels != fileChannels || header.frames != frames) return;
    qoa::decodeFrame(source, header, to);
    if (to != out) {
        mixDown(to, frames, fileChannels, channels);
        copyMemory(out, to, sizeof(i16) * frames * channels);
    }
}

// --- Sound -------------------------------------------------------------------------------------------------------

Sound::Sound(const Sound& other) : m_data(other.m_data) {
    if (m_data) m_data->references.fetchAdd(1, MemoryOrder::Relaxed);
}
Sound::~Sound() {
    if (m_data && m_data->references.fetchSub(1, MemoryOrder::AcquireRelease) == 1) deleteObject(heapAllocator(), m_data);
}
bool Sound::streams() const { return m_data && m_data->isFile(); }
const SoundInfo& Sound::info() const {
    NT_ASSERT(m_data);
    return m_data->info;
}
u64 Sound::memoryUse() const { return m_data ? sizeof(Data) + m_data->samples.size() * sizeof(i16) + m_data->bytes.size() : 0; }

bool isSoundFile(Span<const u8> file) {
    if (file.size() < 12) return false;
    return read32(file.data()) == tag("qoaf") || (read32(file.data()) == tag("RIFF") && read32(file.data() + 8) == tag("WAVE")) || isVorbis(file) || isMp3(file);
}

bool Sound::load(Span<const u8> file, Sound& out, String* error) {
    if (!isSoundFile(file)) return fail(error, "not a WAV, QOA, Ogg Vorbis or MP3 file");
    const auto read = [&](u64 at, u32 count, u8* to) {
        if (at > file.size() || count > file.size() - at) return false;
        copyMemory(to, file.data() + at, count);
        return true;
    };
    Sound sound;
    sound.m_data = newObject<Data>(heapAllocator());
    Data& d = *sound.m_data;
    if (read32(file.data()) == tag("qoaf")) {
        u32 rate = 0;
        u64 frames = 0;
        if (!parseQoa(file.size(), read, d.fileChannels, rate, frames, true, error)) return false;
        d.encoding = Data::Encoding::Qoa;
        setInfo(d.info, rate, d.fileChannels, frames, 0, 0);
        d.bytes.resize(static_cast<u32>(file.size()));
        copyMemory(d.bytes.data(), file.data(), file.size());
        // Loop points follow the samples: see compressSound
        const u64 blocks = d.blockCount(), end = qoa::kFileHeader + (blocks - 1) * qoa::frameBytes(d.fileChannels, kBlockFrames) + qoa::frameBytes(d.fileChannels, d.blockFrames(static_cast<u32>(blocks - 1)));
        u8 loop[12];
        if (read(end, 12, loop) && read32(loop) == tag("loop")) setInfo(d.info, rate, d.fileChannels, frames, read32(loop + 4), read32(loop + 8));
    } else if (read32(file.data()) != tag("RIFF")) {
        DecodedSound decoded;
        if (!(isVorbis(file) ? decodeVorbis(file, decoded, error) : decodeMp3(file, decoded, error))) return false;
        const u32 frames = decoded.samples.size() / decoded.channels;
        d.fileChannels = min(decoded.channels, 2u);
        setInfo(d.info, decoded.sampleRate, decoded.channels, frames, decoded.loopStart, decoded.loopEnd);
        if (decoded.channels > 2) {
            mixDown(decoded.samples.data(), frames, decoded.channels, 2);
            decoded.samples.resize(frames * 2);
        }
        d.samples = move(decoded.samples);
    } else {
        Wav wav;
        if (!parseWav(file.size(), read, wav, error)) return false;
        const u64 frames = wav.dataBytes / wav.frameBytes();
        if (frames * wav.channels > 0x7FFFFFFF) return fail(error, "the WAV file is too large to be loaded at once");
        d.fileChannels = min(wav.channels, 2u);
        setInfo(d.info, wav.sampleRate, wav.channels, frames, wav.loopStart, wav.loopEnd);
        d.samples.resize(static_cast<u32>(frames * wav.channels));
        convertPcm(file.data() + wav.dataOffset, wav.bits, wav.isFloat, frames * wav.channels, d.samples.data());
        if (wav.channels > 2) {
            mixDown(d.samples.data(), static_cast<u32>(frames), wav.channels, 2);
            d.samples.resize(static_cast<u32>(frames * 2));
        }
    }
    out = move(sound);
    return true;
}

bool Sound::openStream(const char* path, Sound& out, String* error) {
#if defined(__wasm__)
    Array<u8> bytes; // no reading in the background
    if (platform::readFile(path, bytes) != platform::FileError::None) return fail(error, "the file cannot be read");
    return load(bytes, out, error);
#else
    platform::File file;
    if (file.open(path, platform::FileAccess::Read) != platform::FileError::None) return fail(error, "the file cannot be opened");
    const u64 size = file.size();
    const auto read = [&](u64 at, u32 count, u8* to) { return at <= size && count <= size - at && file.readAt(to, count, at) == count; };
    Sound sound;
    sound.m_data = newObject<Data>(heapAllocator());
    Data& d = *sound.m_data;
    d.path = String(path);
    u8 head[4] = {};
    if (read(0, 4, head) && read32(head) == tag("qoaf")) {
        u32 rate = 0;
        u64 frames = 0;
        if (!parseQoa(size, read, d.fileChannels, rate, frames, false, error)) return false;
        d.encoding = Data::Encoding::FileQoa;
        setInfo(d.info, rate, d.fileChannels, frames, 0, 0);
    } else if (read32(head) != tag("RIFF")) { // these are unpacked at once
        file.close();
        Array<u8> bytes;
        if (platform::readFile(path, bytes) != platform::FileError::None) return fail(error, "the file cannot be read");
        return load(bytes, out, error);
    } else {
        Wav wav;
        if (!parseWav(size, read, wav, error)) return false;
        d.encoding = Data::Encoding::FileWav;
        d.fileChannels = wav.channels;
        d.dataOffset = wav.dataOffset;
        d.bits = wav.bits;
        d.isFloat = wav.isFloat;
        setInfo(d.info, wav.sampleRate, wav.channels, wav.dataBytes / wav.frameBytes(), wav.loopStart, wav.loopEnd);
    }
    out = move(sound);
    return true;
#endif
}

Sound Sound::fromSamples(Span<const i16> samples, u32 channels, u32 sampleRate) {
    NT_ASSERT(channels == 1 || channels == 2);
    Sound sound;
    const u64 frames = samples.size() / channels;
    if (frames == 0) return sound;
    sound.m_data = newObject<Data>(heapAllocator());
    Data& d = *sound.m_data;
    d.fileChannels = channels;
    setInfo(d.info, sampleRate, channels, frames, 0, 0);
    d.samples.resize(static_cast<u32>(frames * channels));
    copyMemory(d.samples.data(), samples.data(), d.samples.size() * sizeof(i16));
    return sound;
}

Sound Sound::fromSamples(Span<const f32> samples, u32 channels, u32 sampleRate) {
    Array<i16> converted;
    converted.resize(static_cast<u32>(samples.size()));
    for (u32 i = 0; i < converted.size(); ++i) converted[i] = toI16(samples[i]);
    return fromSamples(Span<const i16>(converted.data(), converted.size()), channels, sampleRate);
}

Sound Sound::makeLive(u32 channels, u32 sampleRate, u32 latencyFrames) {
    Sound sound;
    sound.m_data = newObject<Data>(heapAllocator());
    Data& d = *sound.m_data;
    d.encoding = Data::Encoding::Live;
    d.fileChannels = channels;
    d.liveLatency = latencyFrames;
    setInfo(d.info, sampleRate, channels, 1ull << 39, 0, 0);
    d.samples.resize((sampleRate * 2 + latencyFrames * 3) * channels);
    zeroMemory(d.samples.data(), sizeof(i16) * d.samples.size());
    return sound;
}

Sound Sound::withLoop(u64 start, u64 end) const {
    Sound sound;
    if (!m_data || m_data->encoding == Data::Encoding::Live) return *this;
    const Data& from = *m_data;
    sound.m_data = newObject<Data>(heapAllocator());
    Data& d = *sound.m_data;
    d.info = from.info;
    d.encoding = from.encoding;
    d.fileChannels = from.fileChannels;
    d.samples = from.samples;
    d.bytes = from.bytes;
    d.path = from.path;
    d.dataOffset = from.dataOffset;
    d.bits = from.bits;
    d.isFloat = from.isFloat;
    setInfo(d.info, from.info.sampleRate, from.info.channels, from.info.frames, start, end);
    return sound;
}

bool Sound::decode(Array<i16>& samples) const {
    samples.clear();
    if (!m_data || m_data->encoding == Data::Encoding::Live) return false;
    const Data& d = *m_data;
    if (d.encoding == Data::Encoding::Pcm16) {
        samples = d.samples;
        return true;
    }
    platform::File file;
    if (d.isFile() && file.open(d.path.cStr(), platform::FileAccess::Read) != platform::FileError::None) return false;
    const u64 total = d.info.frames * d.info.channels;
    if (total > 0x7FFFFFFF) return false;
    samples.resize(static_cast<u32>(total));
    Array<i16> block;
    Array<u8> scratch;
    block.resize(kBlockFrames * d.info.channels);
    for (u32 b = 0; b < d.blockCount(); ++b) {
        d.decodeBlock(b, block.data(), &file, scratch);
        copyMemory(samples.data() + static_cast<usize>(b) * block.size(), block.data(), sizeof(i16) * d.blockFrames(b) * d.info.channels);
    }
    return true;
}

void encodeWav(Span<const i16> samples, u32 channels, u32 sampleRate, Array<u8>& file) {
    file.clear();
    const u32 bytes = static_cast<u32>(samples.size() * 2);
    const auto put = [&](u32 value, u32 size) {
        for (u32 i = 0; i < size; ++i) file.push(static_cast<u8>(value >> (8 * i)));
    };
    file.reserve(44 + bytes);
    put(tag("RIFF"), 4), put(36 + bytes, 4), put(tag("WAVE"), 4), put(tag("fmt "), 4), put(16, 4), put(1, 2), put(channels, 2);
    put(sampleRate, 4), put(sampleRate * channels * 2, 4), put(channels * 2, 2), put(16, 2), put(tag("data"), 4), put(bytes, 4);
    file.resize(44 + bytes);
    if (bytes > 0) copyMemory(file.data() + 44, samples.data(), bytes);
}

bool compressSound(const Sound& sound, Array<u8>& file) {
    Array<i16> samples;
    if (!sound.decode(samples)) return false;
    const SoundInfo& info = sound.info();
    encodeQoa(samples, info.channels, info.sampleRate, file);
    if (info.loopStart > 0 || info.loopEnd < info.frames) {
        const u32 loop[] = {tag("loop"), static_cast<u32>(info.loopStart), static_cast<u32>(info.loopEnd)}; // other programs ignore it
        for (const u32 value : loop) {
            for (u32 i = 0; i < 4; ++i) file.push(static_cast<u8>(value >> (8 * i)));
        }
    }
    return true;
}

void registerLoaders(asset::AssetManager& assets) {
    assets.registerLoader<Sound>({.load =
                                      [](Sound& sound, asset::LoadContext& context) {
                                          String error;
                                          return Sound::load(context.data(), sound, &error) || context.fail("%s", error.cStr());
                                      },
                                  .finish = nullptr,
                                  .unload = nullptr,
                                  .memoryUse = [](const Sound& s) -> u64 { return s.memoryUse(); },
                                  .user = nullptr});
}

} // namespace nt::audio
