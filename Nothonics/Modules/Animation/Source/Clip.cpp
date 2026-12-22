#include <Nothonics/Animation/Blend.h>
#include <Nothonics/Animation/Clip.h>
#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Curves.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

namespace {

f32 between(f32 a, f32 b, f32 t) { return lerp(a, b, t); }
Vec3 between(Vec3 a, Vec3 b, f32 t) { return lerp(a, b, t); }
Quat between(Quat a, Quat b, f32 t) { return slerp(a, b, t); }
f32 finished(f32 v) { return v; }
Vec3 finished(Vec3 v) { return v; }
Quat finished(Quat q) { return normalize(q); }

} // namespace

template <typename T>
T Track<T>::sample(f32 time) const {
    const u32 count = times.size();
    const bool cubic = interpolation == Interpolation::Cubic;
    const auto value = [&](u32 k) { return values[cubic ? k * 3 + 1 : k]; };
    if (time <= times[0] || count == 1) return value(0);
    if (time >= times[count - 1]) return value(count - 1);
    // The last key at or before `time`.
    u32 low = 0, high = count - 1;
    while (low + 1 < high) {
        const u32 middle = (low + high) / 2;
        (times[middle] <= time ? low : high) = middle;
    }
    if (interpolation == Interpolation::Step) return value(low);
    const f32 span = times[low + 1] - times[low];
    const f32 t = span > 0.0f ? (time - times[low]) / span : 1.0f;
    if (!cubic) return between(value(low), value(low + 1), t);
    return finished(hermite(value(low), values[low * 3 + 2] * span, value(low + 1), values[low * 3 + 3] * span, t));
}
template struct Track<f32>;
template struct Track<Vec3>;
template struct Track<Quat>;

// --- Clip -------------------------------------------------------------------------------------------------

f32 Clip::wrap(f32 time) const {
    if (duration <= 0.0f) return 0.0f;
    if (!loops) return clamp(time, 0.0f, duration);
    const f32 t = time - floor(time / duration) * duration;
    return t < duration ? max(t, 0.0f) : 0.0f;
}

void Clip::eventsBetween(f32 from, f32 to, FunctionRef<void(const ClipEvent&)> visit) const {
    if (events.empty() || duration <= 0.0f || from == to) return;
    const bool forward = to > from;
    if (!loops) {
        const u32 count = events.size();
        for (u32 k = 0; k < count; ++k) {
            const ClipEvent& e = events[forward ? k : count - 1 - k];
            // A clip that starts at 0 reports events at 0 as well.
            const bool inside = forward ? (e.time > from || (from <= 0.0f && e.time == 0.0f && to > 0.0f)) && e.time <= to : e.time < from && e.time >= to;
            if (inside) visit(e);
        }
        return;
    }
    if (abs(to - from) > duration) from = forward ? to - duration : to + duration;
    const f32 firstLoop = floor(min(from, to) / duration), lastLoop = floor(max(from, to) / duration);
    const u32 loopCount = static_cast<u32>(lastLoop - firstLoop) + 1, count = events.size();
    for (u32 l = 0; l < loopCount; ++l) {
        const f32 start = (forward ? firstLoop + static_cast<f32>(l) : lastLoop - static_cast<f32>(l)) * duration;
        for (u32 k = 0; k < count; ++k) {
            const ClipEvent& e = events[forward ? k : count - 1 - k];
            const f32 at = start + e.time;
            const bool inside = forward ? (at > from || (from == 0.0f && at == 0.0f)) && at <= to : at < from && at >= to;
            if (inside) visit(e);
        }
    }
}

void KeyframeClip::updateDuration() {
    duration = 0.0f;
    for (const JointTracks& j : joints) {
        if (!j.translation.empty()) duration = max(duration, j.translation.times.back());
        if (!j.rotation.empty()) duration = max(duration, j.rotation.times.back());
        if (!j.scale.empty()) duration = max(duration, j.scale.times.back());
    }
    for (const Track<f32>& m : morphs) {
        if (!m.empty()) duration = max(duration, m.times.back());
    }
}

Transform KeyframeClip::sampleJoint(u32 joint, f32 time, const Skeleton& skeleton) const {
    Transform t = skeleton.rest[joint];
    if (joint >= joints.size()) return t;
    const JointTracks& tracks = joints[joint];
    if (!tracks.translation.empty()) t.translation = tracks.translation.sample(time);
    if (!tracks.rotation.empty()) t.rotation = tracks.rotation.sample(time);
    if (!tracks.scale.empty()) t.scale = tracks.scale.sample(time);
    return t;
}

void KeyframeClip::sample(f32 time, const Skeleton& skeleton, Pose& out) const {
    out.joints.resize(skeleton.jointCount());
    for (u32 i = 0; i < skeleton.jointCount(); ++i) out.joints[i] = sampleJoint(i, time, skeleton);
    if (out.morphs.size() < morphs.size()) out.morphs.resize(morphs.size());
    for (u32 i = 0; i < out.morphs.size(); ++i) out.morphs[i] = i < morphs.size() && !morphs[i].empty() ? morphs[i].sample(time) : 0.0f;
}

u64 KeyframeClip::sizeInBytes() const {
    u64 bytes = 0;
    for (const JointTracks& j : joints) {
        bytes += (j.translation.times.size() + j.rotation.times.size() + j.scale.times.size()) * sizeof(f32);
        bytes += (j.translation.values.size() + j.scale.values.size()) * sizeof(Vec3) + j.rotation.values.size() * sizeof(Quat);
    }
    for (const Track<f32>& m : morphs) bytes += (m.times.size() + m.values.size()) * sizeof(f32);
    return bytes;
}

// --- Compression ------------------------------------------------------------------------------------------

void CompressedClip::writeBits(u64 bit, u32 count, u64 value) {
    for (u32 i = 0; i < count; ++i) {
        const u64 at = bit + i;
        if ((value >> i) & 1) m_data[static_cast<u32>(at >> 3)] = static_cast<u8>(m_data[static_cast<u32>(at >> 3)] | (1u << (at & 7)));
    }
}
u64 CompressedClip::readBits(u64 bit, u32 count) const { // up to 57 bits
    u64 word;
    __builtin_memcpy(&word, m_data.data() + (bit >> 3), 8);
    return (word >> (bit & 7)) & ((static_cast<u64>(1) << count) - 1);
}

void CompressedClip::pack(PackedTrack& track, Span<const Vec3> samples, u8 bits, u32 offset) {
    track.kind = Kind::Animated;
    track.bits = bits;
    track.offset = offset;
    const f32 steps = static_cast<f32>((1u << (bits == kRaw ? 1 : bits)) - 1);
    for (u32 f = 0; f < samples.size(); ++f) {
        u64 at = static_cast<u64>(f) * m_frameBits + offset;
        for (u32 c = 0; c < track.components; ++c, at += bits) {
            const f32 v = samples[f][c];
            u32 q;
            if (bits == kRaw) __builtin_memcpy(&q, &v, 4);
            else q = track.range[c] > 0.0f ? static_cast<u32>(clamp((v - track.low[c]) / track.range[c], 0.0f, 1.0f) * steps + 0.5f) : 0u;
            writeBits(at, bits, q);
        }
    }
}

Vec3 CompressedClip::read(const PackedTrack& track, u32 frame) const {
    if (track.kind == Kind::Constant) return track.low;
    const u64 at = static_cast<u64>(frame) * m_frameBits + track.offset;
    const u32 bits = track.bits;
    Vec3 v{};
    if (bits == kRaw) {
        for (u32 c = 0; c < track.components; ++c) {
            const u32 q = static_cast<u32>(readBits(at + c * 32, 32));
            __builtin_memcpy(&v[c], &q, 4);
        }
        return v;
    }
    const u64 word = readBits(at, bits * track.components), mask = (static_cast<u64>(1) << bits) - 1;
    const f32 scale = 1.0f / static_cast<f32>(mask);
    for (u32 c = 0; c < track.components; ++c) v[c] = track.low[c] + track.range[c] * (static_cast<f32>((word >> (c * bits)) & mask) * scale);
    return v;
}

Vec3 CompressedClip::readVector(const PackedTrack& track, u32 frame, f32 t) const {
    const Vec3 a = read(track, frame);
    return track.kind == Kind::Constant || t <= 0.0f ? a : lerp(a, read(track, frame + 1), t);
}
Quat CompressedClip::readRotation(const PackedTrack& track, u32 frame, f32 t) const {
    // w is left out: it is positive, and the length is 1.
    auto expand = [](Vec3 v) { return Quat{v.x, v.y, v.z, sqrt(max(1.0f - lengthSquared(v), 0.0f))}; };
    const Quat a = expand(read(track, frame));
    return track.kind == Kind::Constant || t <= 0.0f ? normalize(a) : nlerp(a, expand(read(track, frame + 1)), t);
}

void CompressedClip::locate(f32 time, u32& frame, f32& t) const {
    const f32 position = duration > 0.0f ? clamp(time / duration, 0.0f, 1.0f) * static_cast<f32>(m_frames - 1) : 0.0f;
    frame = min(static_cast<u32>(position), m_frames - 1);
    t = frame + 1 < m_frames ? position - static_cast<f32>(frame) : 0.0f;
}

Transform CompressedClip::sampleJoint(u32 joint, f32 time, const Skeleton& skeleton) const {
    Transform out = skeleton.rest[joint];
    if (joint >= m_joints) return out;
    u32 frame;
    f32 t;
    locate(time, frame, t);
    const PackedTrack* tracks = m_tracks.data() + joint * 3;
    if (tracks[0].kind != Kind::Rest) out.translation = readVector(tracks[0], frame, t);
    if (tracks[1].kind != Kind::Rest) out.rotation = readRotation(tracks[1], frame, t);
    if (tracks[2].kind != Kind::Rest) out.scale = readVector(tracks[2], frame, t);
    return out;
}

void CompressedClip::sample(f32 time, const Skeleton& skeleton, Pose& out) const {
    out.joints.resize(skeleton.jointCount());
    for (u32 i = 0; i < skeleton.jointCount(); ++i) out.joints[i] = sampleJoint(i, time, skeleton);
    if (out.morphs.size() < m_morphs) out.morphs.resize(m_morphs);
    u32 frame = 0;
    f32 t = 0.0f;
    if (m_morphs > 0) locate(time, frame, t);
    for (u32 i = 0; i < out.morphs.size(); ++i) {
        const bool stored = i < m_morphs && m_tracks[m_joints * 3 + i].kind != Kind::Rest;
        out.morphs[i] = stored ? readVector(m_tracks[m_joints * 3 + i], frame, t).x : 0.0f;
    }
}

void CompressedClip::compress(const Clip& source, const Skeleton& skeleton, const CompressionSettings& settings, u32 morphCount) {
    name = source.name;
    duration = source.duration;
    loops = source.loops;
    events = source.events;
    m_joints = skeleton.jointCount();
    m_morphs = morphCount;
    m_frames = duration > 0.0f ? max(static_cast<u32>(ceil(duration * settings.sampleRate - 1e-3f)), 1u) + 1 : 1;
    const u32 trackCount = m_joints * 3 + m_morphs;
    // The source, frame by frame.
    Array<Array<Vec3>> samples;
    samples.resize(trackCount);
    Pose pose;
    pose.morphs.resize(morphCount);
    for (u32 f = 0; f < m_frames; ++f) {
        source.sample(m_frames > 1 ? duration * static_cast<f32>(f) / static_cast<f32>(m_frames - 1) : 0.0f, skeleton, pose);
        for (u32 j = 0; j < m_joints; ++j) {
            Quat q = normalize(pose.joints[j].rotation);
            if (q.w < 0.0f) q = -q;
            samples[j * 3].push(pose.joints[j].translation);
            samples[j * 3 + 1].push(q.vector());
            samples[j * 3 + 2].push(pose.joints[j].scale);
        }
        for (u32 m = 0; m < morphCount; ++m) samples[m_joints * 3 + m].push(Vec3{pose.morphs[m], 0, 0});
    }
    // How far each joint's rotation reaches: to its skin, and to the joints below it.
    Array<Transform> model;
    model.resize(m_joints);
    localToModel(skeleton, skeleton.rest.span(), model.span());
    Array<f32> reach;
    reach.resize(m_joints);
    for (u32 j = 0; j < m_joints; ++j) {
        reach[j] = settings.skinDistance;
        for (u32 k = j + 1; k < m_joints; ++k) {
            if (skeleton.isBelow(k, j)) reach[j] = max(reach[j], distance(model[j].translation, model[k].translation) + settings.skinDistance);
        }
    }
    auto expand = [](Vec3 v) { return Quat{v.x, v.y, v.z, sqrt(max(1.0f - lengthSquared(v), 0.0f))}; };
    // The error of one track when it reads `b` instead of `a`.
    auto trackError = [&](u32 track, Vec3 a, Vec3 b) {
        if (track >= m_joints * 3) return abs(a.x - b.x) * settings.tolerance * 500.0f; // weights: 0.002 is the limit
        const f32 far = reach[track / 3];
        if (track % 3 == 0) return length(a - b);
        if (track % 3 == 2) return length(a - b) * far;
        // The chord of the angle between them, without the noise of acos near 1.
        const Quat p = normalize(expand(a)), q = normalize(expand(b));
        const f32 same = min(lengthSquared(p.vector() - q.vector()) + square(p.w - q.w), lengthSquared(p.vector() + q.vector()) + square(p.w + q.w));
        return 2.0f * sqrt(same) * far;
    };
    f32 local = settings.tolerance * 0.5f; // for one track; errors add up along the hierarchy
    for (u32 attempt = 0; attempt < 8; ++attempt, local *= 0.5f) {
        m_tracks.clear();
        m_tracks.resize(trackCount);
        m_frameBits = 0;
        Array<u8> bits;
        bits.resize(trackCount);
        for (u32 k = 0; k < trackCount; ++k) {
            PackedTrack& track = m_tracks[k];
            track.components = k >= m_joints * 3 ? 1 : 3;
            const Array<Vec3>& s = samples[k];
            Vec3 low = s[0], high = s[0];
            for (const Vec3& v : s) {
                low = min(low, v);
                high = max(high, v);
            }
            const Vec3 middle = (low + high) * 0.5f;
            Vec3 rest{};
            if (k < m_joints * 3) {
                const Transform& r = skeleton.rest[k / 3];
                const Quat q = r.rotation.w < 0.0f ? -r.rotation : r.rotation;
                rest = k % 3 == 0 ? r.translation : k % 3 == 1 ? q.vector() : r.scale;
            }
            auto worst = [&](Vec3 constant) {
                f32 e = 0.0f;
                for (const Vec3& v : s) e = max(e, trackError(k, v, constant));
                return e;
            };
            if (worst(rest) <= local * 0.1f) continue; // Kind::Rest
            if (worst(middle) <= local) {
                track.kind = Kind::Constant;
                track.low = middle;
                continue;
            }
            track.low = low;
            track.range = high - low;
            u8 chosen = kRaw;
            for (u8 b = 3; b <= 19; ++b) {
                const f32 steps = static_cast<f32>((1u << b) - 1);
                f32 e = 0.0f;
                for (u32 f = 0; f < s.size() && e <= local; ++f) {
                    Vec3 back{};
                    for (u32 c = 0; c < 3; ++c) {
                        const f32 q = track.range[c] > 0.0f ? floor((s[f][c] - low[c]) / track.range[c] * steps + 0.5f) : 0.0f;
                        back[c] = low[c] + track.range[c] * (q / steps);
                    }
                    e = max(e, trackError(k, s[f], back));
                }
                if (e > local) continue;
                chosen = b;
                break;
            }
            bits[k] = chosen;
            track.offset = m_frameBits;
            m_frameBits += static_cast<u32>(chosen) * track.components;
        }
        m_data.clear();
        m_data.resize(static_cast<u32>((static_cast<u64>(m_frameBits) * m_frames + 7) / 8) + 8); // readBits() reads whole words
        for (u32 k = 0; k < trackCount; ++k) {
            if (bits[k] != 0) pack(m_tracks[k], samples[k].span(), bits[k], m_tracks[k].offset);
        }
        // Compare the whole character, also between the frames.
        m_error = 0.0f;
        f32 packing = 0.0f; // at the frames: what more bits can improve
        Pose original, packed;
        original.morphs.resize(morphCount);
        packed.morphs.resize(morphCount);
        Array<Transform> modelA, modelB;
        modelA.resize(m_joints);
        modelB.resize(m_joints);
        for (u32 f = 0; f < m_frames * 2 - 1; ++f) {
            const f32 time = m_frames > 1 ? duration * static_cast<f32>(f) / static_cast<f32>(m_frames * 2 - 2) : 0.0f;
            source.sample(time, skeleton, original);
            sample(time, skeleton, packed);
            localToModel(skeleton, original.joints.span(), modelA.span());
            localToModel(skeleton, packed.joints.span(), modelB.span());
            for (u32 j = 0; j < m_joints; ++j) {
                for (u32 c = 0; c < 3; ++c) {
                    Vec3 skin{};
                    skin[c] = settings.skinDistance;
                    const f32 e = distance(modelA[j].transformPoint(skin), modelB[j].transformPoint(skin));
                    m_error = max(m_error, e);
                    if (f % 2 == 0) packing = max(packing, e);
                }
            }
        }
        if (packing <= settings.tolerance) return;
    }
}

// --- Root motion ------------------------------------------------------------------------------------------

namespace {

// The part of the root's transform that moves the character.
Transform moving(const Transform& root, const Transform& start, const RootMotionSettings& s) {
    Transform out;
    const Vec3 offset = root.translation - start.translation;
    if (s.turning) {
        const Quat turn = root.rotation * conjugate(start.rotation);
        const f32 l = sqrt(turn.y * turn.y + turn.w * turn.w); // its twist about y
        if (l > 1e-6f) out.rotation = Quat{0, turn.y / l, 0, turn.w / l};
    }
    // About the root's starting place, not the origin.
    const Vec3 pivot{start.translation.x, 0.0f, start.translation.z};
    const Vec3 turned = pivot - out.rotation.rotate(pivot);
    if (s.horizontal) out.translation = Vec3{offset.x, 0.0f, offset.z} + turned;
    if (s.vertical) out.translation.y = offset.y;
    return out;
}

} // namespace

Transform rootMotion(const Clip& clip, const Skeleton& skeleton, f32 from, f32 to, const RootMotionSettings& settings) {
    if (clip.duration <= 0.0f) return {};
    const Transform start = clip.sampleJoint(settings.joint, 0.0f, skeleton);
    auto at = [&](f32 time) {
        const Transform m = moving(clip.sampleJoint(settings.joint, clip.wrap(time), skeleton), start, settings);
        if (!clip.loops) return m;
        const f32 loops = floor(time / clip.duration);
        if (loops == 0.0f) return m;
        const Transform whole = moving(clip.sampleJoint(settings.joint, clip.duration, skeleton), start, settings);
        const Transform once = loops > 0.0f ? whole : inverse(whole);
        Transform total;
        for (u32 i = 0; i < static_cast<u32>(abs(loops)); ++i) total = total * once;
        return total * m;
    };
    // Only the distance between the two matters: keep the loop count small.
    const f32 shift = clip.loops ? floor(min(from, to) / clip.duration) * clip.duration : 0.0f;
    Transform delta = inverse(at(from - shift)) * at(to - shift);
    delta.rotation = normalize(delta.rotation);
    return delta;
}

void removeRootMotion(const Clip& clip, const Skeleton& skeleton, f32 time, Pose& pose, const RootMotionSettings& settings) {
    const Transform start = clip.sampleJoint(settings.joint, 0.0f, skeleton);
    const Transform m = moving(clip.sampleJoint(settings.joint, time, skeleton), start, settings);
    pose.joints[settings.joint] = inverse(m) * pose.joints[settings.joint];
}

} // namespace nt::animation
