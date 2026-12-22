#pragma once

#include <Nothonics/Animation/Skeleton.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/String.h>

namespace nt::animation {

enum class Interpolation : u8 { Step, Linear, Cubic };

// Values over time. Cubic tracks hold three values per key: in-tangent (per second), value, out-tangent.
template <typename T>
struct Track {
    Array<f32> times; // increasing
    Array<T> values;
    Interpolation interpolation = Interpolation::Linear;

    bool empty() const { return times.empty(); }
    void key(f32 time, const T& value) { times.push(time), values.push(value); }
    T sample(f32 time) const; // the ends hold; undefined when empty
};
extern template struct Track<f32>;
extern template struct Track<Vec3>;
extern template struct Track<Quat>;

// A marker on the timeline: a footstep sound, the moment a sword hits.
struct ClipEvent {
    f32 time = 0.0f;
    Name name;
    f32 value = 0.0f;
};

// Anything that gives a pose over time: KeyframeClip and CompressedClip.
class Clip {
public:
    virtual ~Clip() = default;

    String name;
    f32 duration = 0.0f;
    bool loops = true;
    Array<ClipEvent> events; // by time

    // Writes the pose at `time` (0..duration; use wrap() for longer times). Joints and morph targets that
    // the clip does not animate get the skeleton's rest pose and 0.
    virtual void sample(f32 time, const Skeleton& skeleton, Pose& out) const = 0;
    virtual Transform sampleJoint(u32 joint, f32 time, const Skeleton& skeleton) const = 0;

    // A running time to a time in the clip: repeats when it loops, else holds the ends.
    f32 wrap(f32 time) const;
    // Calls visit for the events in (from, to], running times, in order; also backwards (from > to). At
    // most one pass through the clip is reported.
    void eventsBetween(f32 from, f32 to, FunctionRef<void(const ClipEvent&)> visit) const;
};

struct JointTracks {
    Track<Vec3> translation;
    Track<Quat> rotation;
    Track<Vec3> scale;
};

class KeyframeClip : public Clip {
public:
    Array<JointTracks> joints; // may be fewer than the skeleton has
    Array<Track<f32>> morphs;

    void updateDuration(); // to the last key
    void sample(f32 time, const Skeleton& skeleton, Pose& out) const override;
    Transform sampleJoint(u32 joint, f32 time, const Skeleton& skeleton) const override;
    u64 sizeInBytes() const; // of the keys
};

struct CompressionSettings {
    // Largest error allowed anywhere on the character, in model units (meters).
    f32 tolerance = 0.0005f;
    // How far skin is from its joint: rotation errors count at this distance.
    f32 skinDistance = 0.1f;
    f32 sampleRate = 30.0f; // frames per second
};

// A clip resampled at a fixed rate and packed: constant tracks are stored once, the others with as few
// bits as the tolerance allows, checked on the whole character. Any time is found directly, and all of
// a frame lies together in memory.
class CompressedClip : public Clip {
public:
    void compress(const Clip& source, const Skeleton& skeleton, const CompressionSettings& settings = {}, u32 morphCount = 0);

    void sample(f32 time, const Skeleton& skeleton, Pose& out) const override;
    Transform sampleJoint(u32 joint, f32 time, const Skeleton& skeleton) const override;

    u64 sizeInBytes() const { return m_tracks.size() * sizeof(PackedTrack) + m_data.size(); }
    f32 measuredError() const { return m_error; } // against the source, also between the frames
    u32 frameCount() const { return m_frames; }

private:
    friend struct ClipFile;
    enum class Kind : u8 { Rest, Constant, Animated };
    struct PackedTrack {
        Kind kind = Kind::Rest;
        u8 bits = 0;      // per component; 32: plain floats
        u8 components = 3;
        u32 offset = 0;   // bits into the frame
        Vec3 low{}, range{};
    };
    static constexpr u8 kRaw = 32;

    void pack(PackedTrack& track, Span<const Vec3> samples, u8 bits, u32 offset);
    void writeBits(u64 bit, u32 count, u64 value);
    u64 readBits(u64 bit, u32 count) const;
    Vec3 read(const PackedTrack& track, u32 frame) const;
    Vec3 readVector(const PackedTrack& track, u32 frame, f32 t) const;
    Quat readRotation(const PackedTrack& track, u32 frame, f32 t) const;
    void locate(f32 time, u32& frame, f32& t) const;

    u32 m_joints = 0, m_morphs = 0, m_frames = 0;
    u32 m_frameBits = 0;
    f32 m_error = 0.0f;
    Array<PackedTrack> m_tracks; // translation, rotation and scale per joint, then the morphs
    Array<u8> m_data;
};

// --- Root motion ------------------------------------------------------------------------------------------

// Which of the root joint's movement becomes movement of the character. The rest stays in the pose.
struct RootMotionSettings {
    u32 joint = 0;
    bool horizontal = true;
    bool vertical = false;
    bool turning = true; // about +y
};

// How the character moves from running time `from` to `to`, relative to where it stood and faced at
// `from`: character = character * rootMotion(...). Loops continue where the last pass ended.
Transform rootMotion(const Clip& clip, const Skeleton& skeleton, f32 from, f32 to, const RootMotionSettings& settings = {});
// Takes the same movement out of a pose sampled at `time` (in the clip).
void removeRootMotion(const Clip& clip, const Skeleton& skeleton, f32 time, Pose& pose, const RootMotionSettings& settings = {});

} // namespace nt::animation
