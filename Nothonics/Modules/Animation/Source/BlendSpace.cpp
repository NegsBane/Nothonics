#include <Nothonics/Animation/BlendSpace.h>
#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

namespace {

f32 cross2(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }

// Proper crossing: touching ends do not count.
bool cross(Vec2 a, Vec2 b, Vec2 c, Vec2 d, f32 eps) {
    const f32 s = cross2(b - a, c - a), t = cross2(b - a, d - a), u = cross2(d - c, a - c), v = cross2(d - c, b - c);
    return ((s > eps && t < -eps) || (s < -eps && t > eps)) && ((u > eps && v < -eps) || (u < -eps && v > eps));
}

} // namespace

void BlendSpace::add(const Clip& clip, Vec2 position) {
    NT_ASSERT(m_samples.size() < 64, "Too many samples in a blend space");
    m_samples.push(Sample{&clip, position});
}

void BlendSpace::finish() {
    m_triangles.clear();
    m_edges.clear();
    const u32 n = m_samples.size();
    Vec2 low{kMaxF32}, high{-kMaxF32};
    for (const Sample& s : m_samples) {
        low = min(low, s.position);
        high = max(high, s.position);
    }
    const f32 size = n > 0 ? max(max(high.x - low.x, high.y - low.y), 1e-6f) : 1.0f, eps = 1e-6f * size * size;
    // Few points: a triangle belongs when no other point is inside its circumcircle. When four or more
    // points share a circle several triangulations fit; the first triangles found decide.
    for (u32 i = 0; i < n; ++i) {
        for (u32 j = i + 1; j < n; ++j) {
            for (u32 k = j + 1; k < n; ++k) {
                const Vec2 a = m_samples[i].position, b = m_samples[j].position - a, c = m_samples[k].position - a;
                const f32 d = 2.0f * cross2(b, c);
                if (abs(d) <= 2.0f * eps) continue;
                const Vec2 center = Vec2{c.y * lengthSquared(b) - b.y * lengthSquared(c), b.x * lengthSquared(c) - c.x * lengthSquared(b)} / d;
                const f32 radius = length(center);
                bool good = true;
                for (u32 p = 0; p < n && good; ++p) {
                    if (p != i && p != j && p != k) good = length(m_samples[p].position - a - center) >= radius * (1.0f - 1e-4f);
                }
                const u32 corners[3] = {i, j, k};
                for (u32 e = 0; e < m_edges.size() && good; e += 2) {
                    for (u32 s = 0; s < 3 && good; ++s) {
                        good = !cross(m_samples[corners[s]].position, m_samples[corners[(s + 1) % 3]].position, m_samples[m_edges[e]].position, m_samples[m_edges[e + 1]].position, eps);
                    }
                }
                if (!good) continue;
                m_triangles.pushAll(i, j, k);
                m_edges.pushAll(i, j, j, k, i, k);
            }
        }
    }
    if (!m_triangles.empty() || n < 2) return;
    // All on a line.
    Array<u32> order;
    for (u32 i = 0; i < n; ++i) order.push(i);
    const Vec2 direction = high - low;
    const bool falling = [&] {
        for (const Sample& s : m_samples) {
            if (distanceSquared(s.position, low) <= eps) return false;
        }
        return true;
    }();
    const Vec2 axis{direction.x, falling ? -direction.y : direction.y};
    sort(order.span(), [&](u32 a, u32 b) {
        const f32 x = dot(m_samples[a].position, axis), y = dot(m_samples[b].position, axis);
        return x < y || (x == y && a < b);
    });
    for (u32 i = 0; i + 1 < n; ++i) m_edges.pushAll(order[i], order[i + 1]);
}

BlendSpace::Mix BlendSpace::mixAt(Vec2 p) const {
    Mix mix;
    auto put = [&](u32 sample, f32 weight) {
        if (weight <= 1e-5f) return;
        mix.samples[mix.count] = sample;
        mix.weights[mix.count++] = weight;
    };
    for (u32 t = 0; t < m_triangles.size(); t += 3) {
        const Vec2 a = m_samples[m_triangles[t]].position, b = m_samples[m_triangles[t + 1]].position - a, c = m_samples[m_triangles[t + 2]].position - a;
        const f32 area = cross2(b, c), v = cross2(p - a, c) / area, w = cross2(b, p - a) / area;
        if (v < 0.0f || w < 0.0f || v + w > 1.0f) continue;
        put(m_triangles[t], 1.0f - v - w);
        put(m_triangles[t + 1], v);
        put(m_triangles[t + 2], w);
        return mix;
    }
    f32 best = kMaxF32, along = 0.0f;
    u32 edge = 0;
    for (u32 e = 0; e < m_edges.size(); e += 2) {
        const Vec2 a = m_samples[m_edges[e]].position, d = m_samples[m_edges[e + 1]].position - a;
        const f32 l2 = lengthSquared(d), t = l2 > 0.0f ? clamp(dot(p - a, d) / l2, 0.0f, 1.0f) : 0.0f;
        const f32 far = lengthSquared(a + d * t - p);
        if (far >= best) continue;
        best = far;
        along = t;
        edge = e;
    }
    if (!m_edges.empty()) {
        put(m_edges[edge], 1.0f - along);
        put(m_edges[edge + 1], along);
    } else if (!m_samples.empty()) {
        put(0, 1.0f);
    }
    return mix;
}

f32 BlendSpace::duration(const Mix& mix) const {
    f32 sum = 0.0f;
    for (u32 i = 0; i < mix.count; ++i) sum += m_samples[mix.samples[i]].clip->duration * mix.weights[i];
    return sum;
}

void BlendSpace::sample(const Mix& mix, f32 phase, const Skeleton& skeleton, Pose& out) const {
    if (mix.count == 0) return;
    Pose poses[kMaxActive];
    const Pose* list[kMaxActive];
    for (u32 i = 0; i < mix.count; ++i) {
        const Clip& clip = *m_samples[mix.samples[i]].clip;
        poses[i].morphs.resize(out.morphs.size());
        clip.sample(clip.wrap(phase * clip.duration), skeleton, poses[i]);
        list[i] = &poses[i];
    }
    blend(Span<const Pose* const>(list, mix.count), Span<const f32>(mix.weights, mix.count), out);
}

Transform BlendSpace::rootMotion(const Mix& mix, f32 from, f32 to, const Skeleton& skeleton, const RootMotionSettings& settings) const {
    Transform sum{{}, Quat{0, 0, 0, 0}, {1, 1, 1}};
    for (u32 i = 0; i < mix.count; ++i) {
        const Clip& clip = *m_samples[mix.samples[i]].clip;
        const Transform t = animation::rootMotion(clip, skeleton, from * clip.duration, to * clip.duration, settings);
        sum.translation += t.translation * mix.weights[i];
        sum.rotation = sum.rotation + (t.rotation.w < 0.0f ? -t.rotation : t.rotation) * mix.weights[i];
    }
    sum.rotation = normalize(sum.rotation);
    return sum;
}

} // namespace nt::animation
