#pragma once

#include <Nothonics/Animation/Clip.h>
#include <Nothonics/Core/Reflection.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Ease.h>

// Tweening: moving values smoothly from here to there.
//
//   Tweens tweens;
//   tweens.to(&door.angle, 1.5f, 0.6f).ease(Ease::BackOut);
//   const TweenId fade = tweens.to(&panel.alpha, 0.0f, 0.3f).delay(1.0f).onComplete([&] { panel.close(); });
//   tweens.update(dt);
namespace nt::animation {

using nt::Ease;
using nt::ease;
using nt::easeBezier;

// Follows a moving target like a damped spring, stable at any time step. dampingRatio 1: no overshoot.
template <typename T>
struct Spring {
    T value{};
    T velocity{};

    void update(const T& target, f32 frequency, f32 dampingRatio, f32 dt);
};
extern template struct Spring<f32>;
extern template struct Spring<Vec2>;
extern template struct Spring<Vec3>;

struct TweenId {
    u32 index = 0xFFFFFFFFu;
    u32 generation = 0;
};

class Tweens {
public:
    using Callback = Delegate<void()>;
    enum class Kind : u8 { Float, Vec2, Vec3, Vec4, Quat, None };

private:
    struct Tween {
        void* target = nullptr;
        Kind kind = Kind::None;
        Ease ease = Ease::QuadOut;
        bool alive = false, started = false, yoyo = false, bezier = false;
        Vec4 from{}, to{};
        Vec2 p1{}, p2{};
        f32 duration = 0.0f;
        f32 time = 0.0f; // negative: waiting
        u32 repeats = 0;
        u32 generation = 0;
        TweenId after;
        Callback onUpdate, onComplete;
    };

public:
    class Builder {
    public:
        Builder& ease(Ease kind) { return tween().ease = kind, *this; }
        Builder& bezier(Vec2 p1, Vec2 p2) { return tween().bezier = true, tween().p1 = p1, tween().p2 = p2, *this; }
        Builder& delay(f32 seconds) { return tween().time -= seconds, *this; }
        Builder& repeat(u32 times) { return tween().repeats = times, *this; } // more passes after the first; kForever
        Builder& yoyo() { return tween().yoyo = true, *this; } // every other pass runs backwards
        // Start here instead of at the current value.
        Builder& from(f32 v) { return from(Vec4{v, 0, 0, 0}); }
        Builder& from(Vec2 v) { return from(Vec4{v.x, v.y, 0, 0}); }
        Builder& from(Vec3 v) { return from(Vec4{v, 0}); }
        Builder& from(Quat q) { return from(Vec4{q.x, q.y, q.z, q.w}); }
        Builder& from(Vec4 v) { return tween().from = v, tween().started = true, *this; }
        Builder& after(TweenId other); // waits for another tween to finish
        Builder& onUpdate(Callback f) { return tween().onUpdate = move(f), *this; }
        Builder& onComplete(Callback f) { return tween().onComplete = move(f), *this; }
        operator TweenId() const { return m_id; }

    private:
        friend class Tweens;
        Builder(Tweens& owner, TweenId id) : m_owner(owner), m_id(id) {}
        Tween& tween() { return m_owner.m_tweens[m_id.index]; }
        Tweens& m_owner;
        TweenId m_id;
    };
    static constexpr u32 kForever = 0xFFFFFFFFu;

    // Moves *value from what it is when the tween starts to `end`. The value must stay where it is in
    // memory until the tween has finished or was cancelled.
    Builder to(f32* value, f32 end, f32 duration) { return add(value, Kind::Float, Vec4{end, 0, 0, 0}, duration); }
    Builder to(Vec2* value, Vec2 end, f32 duration) { return add(value, Kind::Vec2, Vec4{end.x, end.y, 0, 0}, duration); }
    Builder to(Vec3* value, Vec3 end, f32 duration) { return add(value, Kind::Vec3, Vec4{end, 0}, duration); }
    Builder to(Vec4* value, Vec4 end, f32 duration) { return add(value, Kind::Vec4, end, duration); }
    Builder to(LinearColor* value, LinearColor end, f32 duration) { return add(value, Kind::Vec4, Vec4{end.r, end.g, end.b, end.a}, duration); }
    Builder to(Quat* value, Quat end, f32 duration) { return add(value, Kind::Quat, Vec4{end.x, end.y, end.z, end.w}, duration); }
    // Only waits: for sequences.
    Builder wait(f32 duration) { return add(nullptr, Kind::None, {}, duration); }

    // Tweens made in callbacks start with the next update.
    void update(f32 dt);
    bool active(TweenId id) const;
    void cancel(TweenId id);      // the value stays where it is
    void finish(TweenId id);      // the value goes to its end at once, and onComplete is called
    void cancelAll(const void* value); // that move this value
    void clear();
    u32 count() const { return m_count; }

private:
    Builder add(void* target, Kind kind, Vec4 end, f32 duration);
    void write(const Tween& tween, f32 progress) const;
    void release(u32 index);

    Array<Tween> m_tweens;
    Array<u32> m_free;
    u32 m_count = 0;
};

// --- Property animation -----------------------------------------------------------------------------------

// Finds a field by path, like "transform.translation.x", in a reflected type. nullptr if there is none.
const TypeInfo* findProperty(const TypeInfo& type, StringView path, u32& offset);

// Keyframe tracks for the fields of any reflected object: lights, cameras, user interface.
class PropertyClip {
public:
    f32 duration = 0.0f;

    void add(StringView path, const Track<f32>& track) { m_floats.push(Entry<f32>{String(path), track}), grow(track.times); }
    void add(StringView path, const Track<Vec3>& track) { m_vectors.push(Entry<Vec3>{String(path), track}), grow(track.times); }
    void add(StringView path, const Track<Quat>& track) { m_rotations.push(Entry<Quat>{String(path), track}), grow(track.times); }

    // Writes the values at `time` into the object. Returns the number of tracks that found a field of
    // their type (f32, Vec3, Quat).
    u32 apply(f32 time, void* object, const TypeInfo& type) const;
    template <typename T>
    u32 apply(f32 time, T& object) const {
        return apply(time, &object, typeOf<T>());
    }

private:
    template <typename T>
    struct Entry {
        String path;
        Track<T> track;
    };
    void grow(const Array<f32>& times) {
        if (!times.empty() && times.back() > duration) duration = times.back();
    }
    Array<Entry<f32>> m_floats;
    Array<Entry<Vec3>> m_vectors;
    Array<Entry<Quat>> m_rotations;
};

} // namespace nt::animation
