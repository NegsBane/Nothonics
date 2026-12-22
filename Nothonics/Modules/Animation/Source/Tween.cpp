#include <Nothonics/Animation/Tween.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

template <typename T>
void Spring<T>::update(const T& target, f32 frequency, f32 dampingRatio, f32 dt) {
    // Implicit Euler: never overshoots because of a long step.
    const f32 omega = kTwoPi * frequency, f = 1.0f + 2.0f * dt * dampingRatio * omega, k = dt * omega * omega;
    const f32 scale = 1.0f / (f + dt * k);
    const T next = (value * f + velocity * dt + target * (dt * k)) * scale;
    velocity = (velocity + (target - value) * k) * scale;
    value = next;
}
template struct Spring<f32>;
template struct Spring<Vec2>;
template struct Spring<Vec3>;

// --- Tweens -----------------------------------------------------------------------------------------------

Tweens::Builder& Tweens::Builder::after(TweenId other) {
    if (m_owner.active(other)) tween().after = other;
    return *this;
}

Tweens::Builder Tweens::add(void* target, Kind kind, Vec4 end, f32 duration) {
    u32 index;
    if (!m_free.empty()) {
        index = m_free.back();
        m_free.pop();
    } else {
        index = m_tweens.size();
        m_tweens.push(Tween{});
    }
    const u32 generation = m_tweens[index].generation + 1;
    Tween t;
    t.target = target;
    t.kind = kind;
    t.to = end;
    t.duration = duration;
    t.generation = generation;
    t.alive = true;
    m_tweens[index] = move(t);
    ++m_count;
    return Builder(*this, TweenId{index, generation});
}

void Tweens::write(const Tween& t, f32 p) const {
    if (t.kind == Kind::Quat) {
        const Quat q = slerp(Quat{t.from.x, t.from.y, t.from.z, t.from.w}, Quat{t.to.x, t.to.y, t.to.z, t.to.w}, p);
        __builtin_memcpy(t.target, &q, sizeof(Quat));
        return;
    }
    if (t.kind == Kind::None) return;
    const Vec4 v = p == 1.0f ? t.to : t.from + (t.to - t.from) * p;
    const f32 values[4] = {v.x, v.y, v.z, v.w};
    __builtin_memcpy(t.target, values, (static_cast<u32>(t.kind) + 1) * sizeof(f32));
}

void Tweens::release(u32 index) {
    m_tweens[index].alive = false;
    m_tweens[index].onUpdate = Callback{};
    m_tweens[index].onComplete = Callback{};
    m_free.push(index);
    --m_count;
}

void Tweens::update(f32 dt) {
    const u32 count = m_tweens.size(); // callbacks may add more
    // Those that are here now; a slot freed and used again by a callback has another generation.
    Array<u32> generations;
    for (const Tween& t : m_tweens) generations.push(t.alive ? t.generation : 0u);
    // Finished tweens let others start in the same update, with the time that is left.
    Array<f32> left;
    left.resize(count);
    bool again = true;
    Array<u8> done;
    done.resize(count);
    while (again) {
        again = false;
        for (u32 i = 0; i < count; ++i) {
            Tween& t = m_tweens[i];
            if (done[i] || !t.alive || t.generation != generations[i]) continue;
            f32 step = dt;
            if (t.after.index != 0xFFFFFFFFu) {
                if (active(t.after)) continue; // perhaps it finishes in this update
                step = t.after.index < count && done[t.after.index] ? left[t.after.index] : dt;
                t.after = {};
            }
            done[i] = 1;
            again = true;
            t.time += step;
            if (t.time < 0.0f) continue;
            if (!t.started) {
                t.started = true;
                if (t.kind != Kind::None) {
                    f32 values[4] = {};
                    __builtin_memcpy(values, t.target, (t.kind == Kind::Quat ? 4u : static_cast<u32>(t.kind) + 1) * sizeof(f32));
                    t.from = Vec4{values[0], values[1], values[2], values[3]};
                }
            }
            const f32 passes = t.duration > 0.0f ? t.time / t.duration : kMaxF32;
            const bool over = t.repeats != kForever && passes >= static_cast<f32>(t.repeats) + 1.0f;
            const f32 pass = over ? static_cast<f32>(t.repeats) : floor(min(passes, 1e9f));
            f32 p = over ? 1.0f : min(passes - pass, 1.0f);
            if (t.yoyo && pass - 2.0f * floor(pass * 0.5f) == 1.0f) p = 1.0f - p;
            write(t, t.bezier ? easeBezier(t.p1, t.p2, p) : animation::ease(t.ease, p));
            if (t.onUpdate) {
                const Callback callback = move(t.onUpdate); // the array may move while it runs
                callback();
                Tween& now = m_tweens[i];
                if (now.alive && now.generation == generations[i] && !now.onUpdate) now.onUpdate = move(const_cast<Callback&>(callback));
            }
            Tween& now = m_tweens[i];
            if (!over || !now.alive || now.generation != generations[i]) continue;
            left[i] = now.time - now.duration * (static_cast<f32>(now.repeats) + 1.0f);
            const Callback complete = move(now.onComplete);
            release(i);
            if (complete) complete();
        }
    }
}

bool Tweens::active(TweenId id) const { return id.index < m_tweens.size() && m_tweens[id.index].alive && m_tweens[id.index].generation == id.generation; }

void Tweens::cancel(TweenId id) {
    if (active(id)) release(id.index);
}
void Tweens::finish(TweenId id) {
    if (!active(id)) return;
    Tween& t = m_tweens[id.index];
    const bool back = t.yoyo && t.repeats != kForever && t.repeats % 2 == 1;
    if (!back) write(t, 1.0f);
    else if (t.started) write(t, 0.0f);
    const Callback complete = move(t.onComplete);
    release(id.index);
    if (complete) complete();
}
void Tweens::cancelAll(const void* value) {
    for (u32 i = 0; i < m_tweens.size(); ++i) {
        if (m_tweens[i].alive && m_tweens[i].target == value) release(i);
    }
}
void Tweens::clear() {
    for (u32 i = 0; i < m_tweens.size(); ++i) {
        if (m_tweens[i].alive) release(i);
    }
}

// --- Properties -------------------------------------------------------------------------------------------

const TypeInfo* findProperty(const TypeInfo& type, StringView path, u32& offset) {
    offset = 0;
    const TypeInfo* current = &type;
    u32 start = 0;
    for (u32 i = 0; i <= path.size(); ++i) {
        if (i < path.size() && path[i] != '.') continue;
        const FieldInfo* field = current->findField(StringView(path.data() + start, i - start));
        if (!field) return nullptr;
        offset += field->offset;
        current = field->type;
        start = i + 1;
    }
    return current;
}

u32 PropertyClip::apply(f32 time, void* object, const TypeInfo& type) const {
    u32 found = 0;
    auto write = [&](const auto& entry, const TypeInfo& wanted) {
        if (entry.track.empty()) return;
        u32 offset;
        const TypeInfo* field = findProperty(type, entry.path.view(), offset);
        if (!field || field->id != wanted.id) return;
        const auto value = entry.track.sample(time);
        __builtin_memcpy(static_cast<u8*>(object) + offset, &value, sizeof(value));
        ++found;
    };
    for (const Entry<Vec3>& e : m_vectors) write(e, typeOf<Vec3>());
    for (const Entry<Quat>& e : m_rotations) write(e, typeOf<Quat>());
    for (const Entry<f32>& e : m_floats) write(e, typeOf<f32>()); // last: single components win
    return found;
}

} // namespace nt::animation
