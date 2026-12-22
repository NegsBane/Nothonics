#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/Name.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/Vector.h>

// Frame-by-frame animation from sprite sheets. The animator says which frame to show; draw it with
// render::SpriteBatch:
//
//   SpriteSheet sheet = SpriteSheet::grid({256, 128}, {32, 32});
//   SpriteAnimation run = SpriteAnimation::fromRange("run", 8, 6, 12.0f);
//   SpriteAnimator animator;
//   animator.play(run);
//   animator.update(dt);
//   sprite.uv = sheet.frames[animator.frame()].uv;
namespace nt::animation {

struct SpriteFrame {
    Vec4 uv{0, 0, 1, 1};     // u0, v0, u1, v1 (v down)
    Vec2 size{};             // pixels
    Vec2 origin{0.5f, 0.5f}; // the pivot within the frame (0..1)
};

struct SpriteSheet {
    Array<SpriteFrame> frames;
    Array<Name> names; // of frames added by name

    // Cells of equal size, row by row from the top left. count 0: all that fit.
    static SpriteSheet grid(Vec2 textureSize, Vec2 cellSize, u32 count = 0, Vec2 margin = {}, Vec2 spacing = {});
    // Any rectangle of an atlas, in pixels.
    u32 add(Name name, Vec2 textureSize, Vec2 position, Vec2 size, Vec2 origin = {0.5f, 0.5f});
    u32 find(Name name) const; // 0xFFFFFFFF if there is none
};

struct SpriteAnimation {
    enum class Mode : u8 { Once, Loop, PingPong };
    struct Frame {
        u32 frame;       // in the sheet
        f32 duration;    // seconds
        Name event;      // reported when the frame is reached; empty: none
    };
    Name name;
    Array<Frame> frames;
    Mode mode = Mode::Loop;

    static SpriteAnimation fromRange(StringView name, u32 first, u32 count, f32 framesPerSecond, Mode mode = Mode::Loop);
    static SpriteAnimation fromList(StringView name, Span<const u32> frames, f32 framesPerSecond, Mode mode = Mode::Loop);
    f32 duration() const; // of one pass; there and back for PingPong
};

class SpriteAnimator {
public:
    f32 speed = 1.0f; // >= 0

    // Does nothing if it is playing already, unless `restart`. The animation must outlive its playing.
    void play(const SpriteAnimation& animation, bool restart = false);
    // Plays `animation` once the current one has finished (Once), or its pass is over.
    void queue(const SpriteAnimation& animation) { m_next = &animation; }
    void update(f32 dt, FunctionRef<void(Name)> onEvent);
    void update(f32 dt);

    u32 frame() const { return m_animation && !m_animation->frames.empty() ? m_animation->frames[m_index].frame : 0; }
    bool finished() const { return m_finished; } // Once: the last frame has had its time
    const SpriteAnimation* animation() const { return m_animation; }

private:
    void advance();

    const SpriteAnimation* m_animation = nullptr;
    const SpriteAnimation* m_next = nullptr;
    u32 m_index = 0;
    f32 m_time = 0.0f; // in the frame
    bool m_backwards = false, m_finished = false, m_entered = false;
};

} // namespace nt::animation
