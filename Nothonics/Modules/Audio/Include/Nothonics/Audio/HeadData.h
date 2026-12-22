#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>

// How a head and its ears change sound from each direction, as measured with microphones in the ears (a "head-related
// transfer function"). With it, headphones tell above from below and front from behind.
//
//   HeadData head;
//   if (HeadData::load(file, head)) audio.setHeadData(head);
//   audio.setHeadphones(true);
//
// NtCook makes such files from a folder of measurements: see cook::cookHeadData.
namespace nt::audio {

struct HeadData {
    static constexpr u32 kAzimuths = 48;   // steps of 7.5 degrees, from the front to the right
    static constexpr u32 kElevations = 19; // steps of 10 degrees, from below to above
    static constexpr u32 kDirections = kAzimuths * kElevations;
    static constexpr u32 kTaps = 64;

    u32 sampleRate = 0;
    Array<f32> delays; // [direction][ear]: samples; left is 0
    Array<f32> taps;   // [direction][ear][tap]

    bool valid() const { return sampleRate > 0; }
    static bool load(Span<const u8> file, HeadData& out, String* error = nullptr);
    void save(Array<u8>& file) const;
    HeadData resampled(u32 rate) const;
};

// Makes HeadData from responses to a click, as many as there are and from any directions.
class HeadMeasurements {
public:
    // Degrees: azimuth from the front to the right, elevation upward. Both ears have as many samples.
    void add(f32 azimuth, f32 elevation, Span<const f32> left, Span<const f32> right);
    // The same from the other side, for data of one half.
    void mirror();
    u32 size() const { return m_items.size(); }
    // Needs four directions or more.
    bool build(u32 sampleRate, HeadData& out) const;

private:
    struct Item {
        f32 azimuth, elevation;
        Array<f32> ears[2];
    };
    Array<Item> m_items;
};

} // namespace nt::audio
