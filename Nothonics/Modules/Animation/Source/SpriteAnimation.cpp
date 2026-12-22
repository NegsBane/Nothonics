#include <Nothonics/Animation/SpriteAnimation.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

SpriteSheet SpriteSheet::grid(Vec2 textureSize, Vec2 cellSize, u32 count, Vec2 margin, Vec2 spacing) {
    SpriteSheet sheet;
    if (cellSize.x <= 0.0f || cellSize.y <= 0.0f) return sheet;
    const Vec2 room = textureSize - margin * 2.0f + spacing, step = cellSize + spacing;
    const u32 columns = static_cast<u32>(max(floor(room.x / step.x + 1e-4f), 0.0f)), rows = static_cast<u32>(max(floor(room.y / step.y + 1e-4f), 0.0f));
    const u32 total = count == 0 ? columns * rows : min(count, columns * rows);
    for (u32 i = 0; i < total; ++i) {
        const Vec2 at = margin + step * Vec2{static_cast<f32>(i % columns), static_cast<f32>(i / columns)};
        sheet.add(Name{}, textureSize, at, cellSize);
    }
    return sheet;
}

u32 SpriteSheet::add(Name name, Vec2 textureSize, Vec2 position, Vec2 size, Vec2 origin) {
    const Vec2 low = position / textureSize, high = (position + size) / textureSize;
    frames.push(SpriteFrame{Vec4{low.x, low.y, high.x, high.y}, size, origin});
    names.push(name);
    return frames.size() - 1;
}

u32 SpriteSheet::find(Name name) const {
    for (u32 i = 0; i < names.size(); ++i) {
        if (names[i] == name) return i;
    }
    return 0xFFFFFFFFu;
}

SpriteAnimation SpriteAnimation::fromRange(StringView name, u32 first, u32 count, f32 framesPerSecond, Mode mode) {
    Array<u32> list;
    for (u32 i = 0; i < count; ++i) list.push(first + i);
    return fromList(name, list.span(), framesPerSecond, mode);
}
SpriteAnimation SpriteAnimation::fromList(StringView name, Span<const u32> frames, f32 framesPerSecond, Mode mode) {
    SpriteAnimation a;
    a.name = Name(name);
    a.mode = mode;
    for (const u32 f : frames) a.frames.push(Frame{f, 1.0f / framesPerSecond, {}});
    return a;
}

f32 SpriteAnimation::duration() const {
    f32 sum = 0.0f;
    for (u32 i = 0; i < frames.size(); ++i) {
        // On the way back the ends are not shown twice.
        const bool twice = mode == Mode::PingPong && i > 0 && i + 1 < frames.size();
        sum += frames[i].duration * (twice ? 2.0f : 1.0f);
    }
    return sum;
}

void SpriteAnimator::play(const SpriteAnimation& animation, bool restart) {
    m_next = nullptr;
    if (m_animation == &animation && !restart) return;
    m_animation = &animation;
    m_index = 0;
    m_time = 0.0f;
    m_backwards = m_finished = m_entered = false;
}

// To the next frame. m_index stays when a Once animation is over.
void SpriteAnimator::advance() {
    const u32 count = m_animation->frames.size();
    bool passOver = false;
    if (m_animation->mode == SpriteAnimation::Mode::PingPong && count > 1) {
        if (!m_backwards && m_index + 1 == count) m_backwards = true;
        if (m_backwards) {
            --m_index;
            if (m_index == 0) {
                m_backwards = false;
                passOver = true;
            }
        } else {
            ++m_index;
        }
    } else if (m_index + 1 < count) {
        ++m_index;
    } else {
        passOver = true;
        if (m_animation->mode == SpriteAnimation::Mode::Once) m_finished = true;
        else m_index = 0;
    }
    if (passOver && m_next) {
        const SpriteAnimation& next = *m_next;
        const f32 left = m_time;
        play(next, true);
        m_time = left;
    }
    m_entered = false;
}

void SpriteAnimator::update(f32 dt) {
    update(dt, [](Name) {});
}
void SpriteAnimator::update(f32 dt, FunctionRef<void(Name)> onEvent) {
    if (!m_animation || m_animation->frames.empty()) return;
    m_time += dt * max(speed, 0.0f);
    // The bound only matters for animations whose frames take no time.
    for (u32 guard = 0; guard < 10000; ++guard) {
        const SpriteAnimation::Frame& f = m_animation->frames[m_index];
        if (!m_entered && !m_finished) {
            m_entered = true;
            if (!f.event.isEmpty()) onEvent(f.event);
        }
        if (m_time < f.duration || m_finished) return;
        m_time -= f.duration;
        advance();
        if (m_finished) return;
    }
}

} // namespace nt::animation
