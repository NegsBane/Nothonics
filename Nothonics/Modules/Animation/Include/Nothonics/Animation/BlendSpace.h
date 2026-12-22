#pragma once

#include <Nothonics/Animation/Blend.h>
#include <Nothonics/Math/Vector.h>

namespace nt::animation {

// Clips placed on a line (speed: idle, walk, run) or a plane (forward and sideways speed), mixed by a
// point among them. The clips' cycles are kept in step: all are sampled at the same phase (0..1), so
// their footfalls should be at the same phases too.
class BlendSpace {
public:
    struct Sample {
        const Clip* clip;
        Vec2 position;
    };
    static constexpr u32 kMaxActive = 3;
    struct Mix {
        u32 samples[kMaxActive];
        f32 weights[kMaxActive]; // add up to 1
        u32 count = 0;
    };

    void add(const Clip& clip, f32 position) { add(clip, Vec2{position, 0.0f}); }
    void add(const Clip& clip, Vec2 position); // up to 64
    // After the last add().
    void finish();

    // Points outside take the nearest point on the edge.
    Mix mixAt(Vec2 point) const;
    // Time of a full cycle: long and short clips meet in between.
    f32 duration(const Mix& mix) const;
    void sample(const Mix& mix, f32 phase, const Skeleton& skeleton, Pose& out) const;
    Transform rootMotion(const Mix& mix, f32 fromPhase, f32 toPhase, const Skeleton& skeleton, const RootMotionSettings& settings) const;

    Span<const Sample> samples() const { return m_samples.span(); }
    u32 triangleCount() const { return m_triangles.size() / 3; }

private:
    Array<Sample> m_samples;
    Array<u32> m_triangles; // Delaunay
    Array<u32> m_edges;     // of the triangles, or between neighbors when all samples are on a line
};

} // namespace nt::animation
