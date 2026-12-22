#include <Nothonics/Audio/HeadData.h>
#include <Nothonics/Audio/Sound.h>
#include <Nothonics/Cook/Cook.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

namespace nt::cook {

namespace {

// "H-10e045a": elevation, azimuth
bool readDirection(StringView name, i32& elevation, i32& azimuth) {
    usize at = 0;
    const auto number = [&](i32& value) {
        while (at < name.size() && name[at] != '-' && (name[at] < '0' || name[at] > '9')) ++at;
        const bool negative = at < name.size() && name[at] == '-';
        at += negative;
        const usize first = at;
        value = 0;
        for (; at < name.size() && at < first + 3 && name[at] >= '0' && name[at] <= '9'; ++at) value = value * 10 + (name[at] - '0');
        if (negative) value = -value;
        return at > first;
    };
    return number(elevation) && number(azimuth) && elevation >= -90 && elevation <= 90;
}

} // namespace

bool cookHeadData(const char* folder, Array<u8>& file, String& problem) {
    struct State {
        const char* folder;
        String& problem;
        audio::HeadMeasurements all;
        u32 rate = 0;
        bool leftSide = false;
    } state{folder, problem, {}, 0, false};
    problem.clear();
    const platform::FileError error = platform::walkDirectory(
        folder, true,
        [](const char* path, const platform::DirectoryEntry& entry, void* user) {
            State& s = *static_cast<State*>(user);
            const StringView extension = platform::pathExtension(path);
            if (entry.isDirectory || (extension != ".wav" && extension != ".WAV")) return true;
            const auto fail = [&](const char* what) {
                s.problem = String(path);
                s.problem.append(what);
                return false;
            };
            Array<u8> bytes;
            audio::Sound sound;
            Array<i16> samples;
            i32 elevation = 0, azimuth = 0;
            if (platform::readFile(platform::pathJoin(s.folder, path).cStr(), bytes) != platform::FileError::None) return fail(": cannot be read");
            if (!audio::Sound::load(bytes, sound) || sound.info().channels != 2 || !sound.decode(samples)) return fail(": not a sound with two channels");
            if (!readDirection(platform::pathFileName(path), elevation, azimuth)) return fail(": the name does not say the direction");
            if (s.rate != 0 && s.rate != sound.info().sampleRate) return fail(": has another sample rate than the others");
            s.rate = sound.info().sampleRate;
            s.leftSide |= azimuth < 0 || azimuth > 180;
            Array<f32> ears[2];
            for (u32 i = 0; i < samples.size(); ++i) ears[i % 2].push(static_cast<f32>(samples[i]) / 32768.0f);
            s.all.add(static_cast<f32>(azimuth), static_cast<f32>(elevation), Span<const f32>(ears[0].data(), ears[0].size()), Span<const f32>(ears[1].data(), ears[1].size()));
            return true;
        },
        &state);
    if (!problem.empty()) return false;
    if (error != platform::FileError::None) {
        problem = String("the folder cannot be read");
        return false;
    }
    if (!state.leftSide) state.all.mirror();
    audio::HeadData head;
    if (!state.all.build(state.rate, head)) {
        problem = String("too few measurements, or silent ones");
        return false;
    }
    head.save(file);
    return true;
}

} // namespace nt::cook
